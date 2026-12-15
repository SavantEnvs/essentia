// Spectral modeling synthesis (sine/harmonic/HPS/HPR/SPR/SPS/stochastic models) on fuzzed PCM or spectra.
// Input: [algorithm selector][matrix cols][input split][parameter bytes...] then the payload
// (16-bit PCM samples). See common.h.
#include "common.h"

static const char* const kAlgorithms[] = {
    "SineModelAnal",
    "SineModelSynth",
    "HarmonicModelAnal",
    "HpsModelAnal",
    "HprModelAnal",
    "SprModelAnal",
    "SprModelSynth",
    "SpsModelAnal",
    "SpsModelSynth",
    "StochasticModelAnal",
    "StochasticModelSynth",
    "SineSubtraction",
    "HarmonicMask",
    "ResampleFFT",
    "FFT",
    "IFFT",
    "FFTC",
    "IFFTC",
};

ESS_FAMILY_HARNESS(kAlgorithms, false)
