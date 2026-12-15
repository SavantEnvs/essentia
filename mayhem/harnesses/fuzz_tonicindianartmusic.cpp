// TonicIndianArtMusic (salience peaks, tonic histogram) on fuzzed PCM.
// Input: [algorithm selector][matrix cols][input split][parameter bytes...] then the payload
// (16-bit PCM samples). See common.h.
#include "common.h"

static const char* const kAlgorithms[] = {
    "TonicIndianArtMusic",
};

ESS_FAMILY_HARNESS(kAlgorithms, false)
