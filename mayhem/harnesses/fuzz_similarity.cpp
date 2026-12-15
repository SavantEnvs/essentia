// Matrix-input similarity (chroma cross-similarity, cover song, SBic, PCA input, NNLS chroma) on fuzzed matrices.
// Input: [algorithm selector][matrix cols][input split][parameter bytes...] then the payload
// (raw 32-bit floats). See common.h.
#include "common.h"

static const char* const kAlgorithms[] = {
    "ChromaCrossSimilarity",
    "CrossSimilarityMatrix",
    "CoverSongSimilarity",
    "SBic",
    "NNLSChroma",
    "Viterbi",
    "PitchContours",
    "PitchContoursMelody",
    "PitchContoursMonoMelody",
    "PitchContoursMultiMelody",
};

ESS_FAMILY_HARNESS(kAlgorithms, true)
