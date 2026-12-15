// HarmonicBpm (bpm/threshold/tolerance params, tolerance=0 reachable) on a fuzzed BPM list.
// Input: [algorithm selector][matrix cols][input split][parameter bytes...] then the payload
// (raw 32-bit floats). See common.h.
#include "common.h"

static const char* const kAlgorithms[] = {
    "HarmonicBpm",
};

ESS_FAMILY_HARNESS(kAlgorithms, true)
