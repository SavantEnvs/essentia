// Spectral algorithms (bands, cepstra, peaks, chroma, contrast, CQT) on a fuzzed frame/spectrum.
// Input: [algorithm selector][matrix cols][input split][parameter bytes...] then the payload
// (raw 32-bit floats). See common.h.
#include "common.h"

static const char* const kAlgorithms[] = {
    "Spectrum",
    "Windowing",
    "MFCC",
    "GFCC",
    "BFCC",
    "MelBands",
    "BarkBands",
    "ERBBands",
    "TriangularBands",
    "SpectralPeaks",
    "HPCP",
    "Key",
    "ChordsDetection",
    "ChordsDescriptors",
    "SpectralContrast",
    "SpectralWhitening",
    "SpectralComplexity",
    "LogSpectrum",
    "FrequencyBands",
    "Flux",
    "RollOff",
    "HFC",
    "FlatnessDB",
    "StrongPeak",
    "EnergyBandRatio",
    "SpectrumToCent",
    "ConstantQ",
    "SpectrumCQ",
    "Chromagram",
    "PowerSpectrum",
    "Welch",
    "DCT",
    "IDCT",
    "Dissonance",
    "HarmonicPeaks",
    "Inharmonicity",
    "Tristimulus",
    "TuningFrequency",
    "HighResolutionFeatures",
    "PeakDetection",
};

ESS_FAMILY_HARNESS(kAlgorithms, true)
