// Audio problem detectors (clicks, gaps, discontinuities, hum, saturation, SNR, true peak) on fuzzed PCM.
// Input: [algorithm selector][matrix cols][input split][parameter bytes...] then the payload
// (16-bit PCM samples). See common.h.
#include "common.h"

static const char* const kAlgorithms[] = {
    "ClickDetector",
    "DiscontinuityDetector",
    "GapsDetector",
    "HumDetector",
    "SaturationDetector",
    "SNR",
    "TruePeakDetector",
    "StartStopCut",
    "NoiseBurstDetector",
    "FalseStereoDetector",
    "StartStopSilence",
    "SilenceRate",
};

ESS_FAMILY_HARNESS(kAlgorithms, false)
