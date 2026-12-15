// Rhythm algorithms (onset detection, tempo/beat tracking, BPM estimation) on fuzzed PCM or feature curves.
// Input: [algorithm selector][matrix cols][input split][parameter bytes...] then the payload
// (16-bit PCM samples). See common.h.
#include "common.h"

static const char* const kAlgorithms[] = {
    "RhythmExtractor2013",
    "RhythmExtractor",
    "BeatTrackerDegara",
    "BeatTrackerMultiFeature",
    "OnsetRate",
    "PercivalBpmEstimator",
    "LoopBpmEstimator",
    "LoopBpmConfidence",
    "Danceability",
    "SuperFluxExtractor",
    "NoveltyCurve",
    "NoveltyCurveFixedBpmEstimator",
    "BpmHistogram",
    "BpmHistogramDescriptors",
    "TempoTapDegara",
    "TempoTapMaxAgreement",
    "TempoScaleBands",
    "OnsetDetectionGlobal",
    "Onsets",
    "BeatsLoudness",
    "BpmRubato",
};

ESS_FAMILY_HARNESS(kAlgorithms, false)
