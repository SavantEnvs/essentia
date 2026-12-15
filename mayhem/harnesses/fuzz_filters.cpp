// Filters, loudness and time-domain algorithms (IIR, EBU R128, ReplayGain, LPC, resampling, slicing) on fuzzed PCM.
// Input: [algorithm selector][matrix cols][input split][parameter bytes...] then the payload
// (16-bit PCM samples). See common.h.
#include "common.h"

static const char* const kAlgorithms[] = {
    "IIR",
    "BandPass",
    "BandReject",
    "HighPass",
    "LowPass",
    "AllPass",
    "DCRemoval",
    "EqualLoudness",
    "MovingAverage",
    "LoudnessEBUR128",
    "ReplayGain",
    "Loudness",
    "LoudnessVickers",
    "Larm",
    "Leq",
    "LPC",
    "Envelope",
    "Resample",
    "Trimmer",
    "Slicer",
    "DynamicComplexity",
    "Intensity",
    "FadeDetection",
    "ZeroCrossingRate",
    "EffectiveDuration",
    "AutoCorrelation",
    "WarpedAutoCorrelation",
    "CrossCorrelation",
    "Derivative",
    "MaxFilter",
    "FrameCutter",
    "OverlapAdd",
};

ESS_FAMILY_HARNESS(kAlgorithms, false)
