#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

# Upstream's audio fixtures live in the test/audio git submodule (MTG/essentia-audio). mayhem.yml
# checks out with `submodules: recursive`, so the image has it; a checkout without it skips only
# the tests that read it (listed below), everything else still runs.
AUDIO=0; [ -f "$SRC/test/audio/recorded/cat_purrrr.wav" ] && AUDIO=1

# 1) Essentia's C++ unit suite (gtest `basetest`, test/src/basetest), built by build.sh with normal
#    flags. Excluded: the Network/Scheduler/TreeTraversal cases below fail on pristine upstream (they
#    assert on algorithm graph orderings the current scheduler no longer produces); AudioLoader.*
#    only when test/audio is absent.
BIN="$SRC/build/test/basetest"
[ -x "$BIN" ] || { echo "missing $BIN — mayhem/build.sh did not build the test suite" >&2; emit_ctrf essentia-tests 0 1; exit 1; }
EXCLUDE="Network.SimpleVisibleNetwork:Network.ExecutionNetworkWithComposite:Scheduler.SourceProxyFork:TreeTraversal.DepthFirstMap:TreeTraversal.DepthFirstSearch"
[ "$AUDIO" = 1 ] || EXCLUDE="AudioLoader.*:$EXCLUDE"
LOG="$(mktemp)"
( cd "$SRC" && "$BIN" --gtest_filter="-$EXCLUDE" ) 2>&1 | tee "$LOG"; rc=${PIPESTATUS[0]}
ran=$(sed -n 's/^\[==========\] \([0-9]*\) tests\{0,1\} from .* ran\..*/\1/p' "$LOG" | tail -1)
g_passed=$(sed -n 's/^\[  PASSED  \] \([0-9]*\) tests\{0,1\}\..*/\1/p' "$LOG" | tail -1)
g_failed=$(sed -n 's/^\[  FAILED  \] \([0-9]*\) tests\{0,1\}, listed below:.*/\1/p' "$LOG" | tail -1)
ran=${ran:-0}; g_passed=${g_passed:-0}; g_failed=${g_failed:-0}
# A crash, a non-zero exit or a summary that does not add up counts as a failure.
if [ "$rc" -ne 0 ] || [ "$ran" -eq 0 ] || [ $(( g_passed + g_failed )) -ne "$ran" ]; then
  [ "$g_failed" -gt 0 ] || g_failed=1
fi

# 2) Upstream's Python unittest suite (test/src/unittests/all_tests.py, what `waf run_python_tests`
#    runs), against the bindings build.sh put in build/test/python. all_tests.py runs every test
#    twice: normally, then with compute/reset/compute. Excluded test modules (`-<name>`):
#      onnxpredict, tensorflowpredict*, tempocnn, pitchcrepe: need libonnxruntime/libtensorflow and
#        test/models; this build does not link either, so those algorithms are not compiled in;
#    plus, only when test/audio is absent, every module that reads test/audio.
PYPKG="$SRC/build/test/python"
[ -f "$PYPKG/essentia/__init__.py" ] && ls "$PYPKG"/essentia/_essentia*.so >/dev/null 2>&1 || {
  echo "missing $PYPKG/essentia — mayhem/build.sh did not build the Python bindings" >&2
  emit_ctrf essentia-tests "$g_passed" $(( g_failed + 1 )); exit 1; }
UT="$SRC/test/src/unittests"
PYEXCL=""
for f in "$UT"/*/test_*.py; do
  n=$(basename "$f" .py); n=${n#test_}
  case "$n" in onnxpredict|tensorflowpredict*|tempocnn|pitchcrepe) PYEXCL="$PYEXCL -$n"; continue ;; esac
  [ "$AUDIO" = 1 ] || ! grep -q 'audio_dir\|testdata\.audio' "$f" || PYEXCL="$PYEXCL -$n"
done
PLOG="$(mktemp)"
# shellcheck disable=SC2086
( cd "$SRC" && PYTHONPATH="$PYPKG" python3 "$UT/all_tests.py" $PYEXCL ) 2>&1 | tee "$PLOG"; prc=${PIPESTATUS[0]}
# unittest prints, per run: "Ran N tests in ..." then "OK [(...)]" or "FAILED (failures=a, errors=b, ...)",
# and one "FAIL: name (unittests.<id>)" / "ERROR: ..." header per failing test. A failure listed in
# mayhem/python-known-failures.txt (fails on pristine upstream here; reasons in that file) counts as
# skipped; any other failure counts as failed.
KNOWN="$SRC/mayhem/python-known-failures.txt"
[ -f "$KNOWN" ] || { echo "missing $KNOWN" >&2; emit_ctrf essentia-tests "$g_passed" $(( g_failed + 1 )); exit 1; }
read -r p_ran p_fail p_skip p_runs p_hdrs p_known < <(awk '
  NR == FNR { if ($0 !~ /^#/ && NF) known[$1] = 1; next }
  /^Ran [0-9]+ tests? in / { ran += $2; runs++ }
  /^(FAIL|ERROR): [^ ]+ \(unittests\.[^ ]+\)$/ {
    hdrs++; id = $3; gsub(/^\(unittests\.|\)$/, "", id); if (id in known) kn++
  }
  /^(OK|FAILED)( \(|$)/ {
    while (match($0, /(failures|errors|skipped|unexpected successes)=[0-9]+/)) {
      kv = substr($0, RSTART, RLENGTH); split(kv, a, "="); $0 = substr($0, RSTART + RLENGTH)
      if (a[1] == "skipped") skip += a[2]; else if (a[1] == "unexpected successes") unexp += a[2]; else fail += a[2]
    }
  }
  END { printf "%d %d %d %d %d %d\n", ran, fail + unexp, skip, runs, hdrs, kn }' "$KNOWN" "$PLOG")
p_fail=$(( p_fail - p_known )); p_skip=$(( p_skip + p_known ))
p_passed=$(( p_ran - p_fail - p_skip ))
# Both runs must report, every failure must have its header, and nothing may be lost to a crash.
if [ "$p_runs" -ne 2 ] || [ "$p_ran" -eq 0 ] || [ "$p_hdrs" -ne $(( p_fail + p_known )) ]; then
  [ "$p_fail" -gt 0 ] || p_fail=1
fi
[ "$prc" -eq 0 ] || [ $(( p_fail + p_known )) -gt 0 ] || p_fail=1
echo "basetest: passed=$g_passed failed=$g_failed; python unittests (2 runs): ran=$p_ran passed=$p_passed failed=$p_fail skipped=$p_skip"
emit_ctrf essentia-tests $(( g_passed + p_passed )) $(( g_failed + p_fail )) "$p_skip"
