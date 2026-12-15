// RhythmTransform on a fuzzed mel-band matrix (empty and short inputs reachable).
// Input: [algorithm selector][matrix cols][input split][parameter bytes...] then the payload
// (raw 32-bit floats). See common.h.
#include "common.h"

static const char* const kAlgorithms[] = {
    "RhythmTransform",
};

ESS_FAMILY_HARNESS(kAlgorithms, true)
