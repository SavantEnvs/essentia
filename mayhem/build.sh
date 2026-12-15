#!/usr/bin/env bash
#
# mayhem/build.sh — build this repo's fuzz harness(es). EDIT per repo.
#
# Runs inside the commit image (mayhem/Dockerfile) as `mayhem` in /mayhem. The base image
# (ghcr.io/savantenvs/base) already exports the build contract — use these, don't redefine:
#   CC, CXX             stock clang / clang++
#   LIB_FUZZING_ENGINE  -fsanitize=fuzzer   (link into each harness that has a LLVMFuzzer entry)
#   SANITIZER_FLAGS     -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
#                       (ASan + UBSan, both set to HALT — so Mayhem catches memory AND UB defects)
#   DEBUG_FLAGS         -g -gdwarf-3   (DWARF debug info — always on for fuzz/standalone builds,
#                       independent of the sanitizer off-switch; DWARF version must be < 4)
#   RUST_DEBUG_FLAGS    -C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3
#                       (thread through RUSTFLAGS on every cargo-fuzz build)
#   GO_DEBUG_FLAGS      -gcflags=all=-N -l
#                       (thread through go build / go-fuzz-build so the linked ELF keeps symbols)
#   SRC                 /mayhem (the repo source)
#
# Contract: build EVERYTHING here — one runnable binary per fuzz harness, AND the project's test
# suite (so mayhem/test.sh only has to RUN it, never compile). Keep it ADDITIVE (build upstream as
# upstream documents; don't edit upstream files). IMPORTANT: build the PROJECT ITSELF with
# $SANITIZER_FLAGS and $DEBUG_FLAGS (not just the harness) so the fuzzed code is instrumented
# AND carries DWARF < 4 symbols — otherwise ASan/UBSan only see the harness, not the library
# you're trying to find bugs in, and backtraces won't resolve project source lines. Build the TEST
# suite with the project's NORMAL flags (a clean, independent build) so test.sh stays an honest
# functional oracle and won't false-fail on benign UB. Leave the test binary/runner where test.sh
# expects it.
set -euo pipefail

# clang rejects SOURCE_DATE_EPOCH='' (empty) — it must be unset or a valid integer.
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

# Build knobs come from the ENVIRONMENT (overridable), with sane defaults — no if-statements,
# just parameter-expansion fallbacks. Default sanitizers are the base's ASan+UBSan (halting); override
# per build via the Dockerfile's `--build-arg SANITIZER_FLAGS="..."`.
# NB: SANITIZER_FLAGS uses `=` (no colon) on purpose — `=` only fills when the var is UNSET, so an
# explicit EMPTY value (`--build-arg SANITIZER_FLAGS=`) is honored and builds with NO sanitizers
# (useful when you want the program's natural crash / full backtrace, not an ASan report). The other
# knobs use `:=` (default on empty too). MAYHEM_JOBS sets build parallelism (falls back to nproc).
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
# DEBUG_FLAGS carries DWARF debug info INDEPENDENTLY of the sanitizer off-switch (so an empty
# SANITIZER_FLAGS still yields DWARF symbols). DWARF MUST be < 4 (Mayhem triage can't read >=4); clang-19's
# plain `-g` emits DWARF-5, so `-gdwarf-3` is explicit. Apply $DEBUG_FLAGS to the fuzz/harness/standalone
# builds (NOT the test/oracle build). Rust/Go carry the same intent via their language flags below.
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${RUST_DEBUG_FLAGS:=-C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3}"
: "${GO_DEBUG_FLAGS:=-gcflags=all=-N -l}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
# COVERAGE_FLAGS: empty by default → no effect on the normal oracle build. Set it via the Dockerfile's
# `--build-arg COVERAGE_FLAGS="-fprofile-instr-generate -fcoverage-mapping"` to instrument the TEST
# build for source-coverage measurement (how much of the project the test suite actually exercises —
# a quality signal for the oracle; complements the anti-reward-hack sabotage check). APPEND it to the
# test build's compile+link flags in step 3 (NOT the fuzz build); after `test.sh` runs, merge with
# `llvm-profdata` and report with `llvm-cov`. Empty value is honored (`=`, not `:=`).
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS RUST_DEBUG_FLAGS GO_DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

# Essentia builds with its bundled waf. Both build trees live under build/ (gitignored upstream),
# selected with waf's --out, so `git clean -ffdX` removes them.
DEPLIBS="$(pkg-config --libs libavcodec libavformat libavutil libswresample samplerate taglib yaml-0.1 fftw3f libchromaprint)"

# 1) The project's own test suites, with NORMAL flags: the C++ gtest `basetest` and the Python
#    bindings (`_essentia`) that upstream's Python unittests (test/src/unittests) run against.
#    (Its bundled gtest 1.6 predates C++11 tuple support: turn its tr1::tuple printers off. The
#    static libessentia is linked into the _essentia extension module, so it is built with -fPIC.)
env -u CFLAGS -u CXXFLAGS -u LDFLAGS -u LINKFLAGS \
  CFLAGS="-fPIC $COVERAGE_FLAGS" CXXFLAGS="-fPIC -DGTEST_HAS_TR1_TUPLE=0 $COVERAGE_FLAGS" LINKFLAGS="$COVERAGE_FLAGS" \
  python3 waf configure --out=build/test --build-static --mode=release --with-cpptests --with-python
python3 waf build -j"$MAYHEM_JOBS"
# Local Python package, laid out as upstream's `waf run_python_tests` does (under build/, gitignored).
rm -rf build/test/python && mkdir -p build/test/python
cp -r src/python/essentia build/test/python/
cp build/test/src/python/_essentia*.so build/test/python/essentia/

# 2) The library, instrumented (ASan+UBSan halting, DWARF 3, SanCov) for the fuzzers.
#    UBSan's `bool` check is relaxed: Parameter::operator= (src/essentia/parameter.cpp) copies the
#    never-initialised _boolean of every non-bool Parameter, so it fires in essentia::init() before
#    any input is read. Every other ASan/UBSan check stays on and halting.
SAN_RELAX="-fno-sanitize=bool"
CFLAGS="$SANITIZER_FLAGS $SAN_RELAX $DEBUG_FLAGS -fsanitize=fuzzer-no-link" \
CXXFLAGS="$SANITIZER_FLAGS $SAN_RELAX $DEBUG_FLAGS -fsanitize=fuzzer-no-link" \
LINKFLAGS="$SANITIZER_FLAGS" \
  python3 waf configure --out=build/fuzz --build-static --mode=release
python3 waf build -j"$MAYHEM_JOBS"
LIB="$SRC/build/fuzz/src/libessentia.a"

# 3) Harnesses: libFuzzer binary + standalone reproducer each, LSan off at link time.
H="$SRC/mayhem/harnesses"
OBJ="$SRC/build/fuzz/mayhem"
mkdir -p "$OBJ"
CXXF="-std=c++17 $SANITIZER_FLAGS $SAN_RELAX $DEBUG_FLAGS -Wno-undefined-var-template -I$SRC/src -I$SRC/src/essentia -I$SRC/build/fuzz/src -I/usr/include/eigen3"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$OBJ/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OBJ/standalone_main.o"
build_one() {
  local t="$1"
  $CXX $CXXF -fsanitize=fuzzer-no-link -c "$H/$t.cpp" -o "$OBJ/$t.o"
  $CXX $CXXF $LIB_FUZZING_ENGINE "$OBJ/$t.o" "$OBJ/lsan_off.o" "$LIB" $DEPLIBS -lpthread -o "$SRC/$t"
  $CXX $CXXF "$OBJ/$t.o" "$OBJ/standalone_main.o" "$OBJ/lsan_off.o" "$LIB" $DEPLIBS -lpthread \
    -o "$SRC/$t-standalone"
}
export -f build_one
export CXXF SAN_RELAX OBJ H LIB DEPLIBS
ls "$H"/*.cpp | xargs -n1 basename | sed 's/\.cpp$//' | xargs -P"$MAYHEM_JOBS" -I{} bash -c 'build_one {}'
