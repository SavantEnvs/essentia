// Pitch and melody algorithms (Melodia, Yin variants, Klapuri, contours, vibrato) on fuzzed PCM.
// Input: [algorithm selector][matrix cols][input split][parameter bytes...] then the payload
// (16-bit PCM samples). See common.h.
#include "common.h"

static const char* const kAlgorithms[] = {
    "PredominantPitchMelodia",
    "PitchMelodia",
    "MultiPitchMelodia",
    "MultiPitchKlapuri",
    "PitchYin",
    "PitchYinFFT",
    "PitchYinProbabilistic",
    "PitchYinProbabilities",
    "PitchSalienceFunction",
    "PitchSalienceFunctionPeaks",
    "PitchFilter",
    "Vibrato",
    "PitchContourSegmentation",
    "Audio2Pitch",
    "Pitch2Midi",
};

ESS_FAMILY_HARNESS(kAlgorithms, false)
