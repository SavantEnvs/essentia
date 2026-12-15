// AudioLoader (FFmpeg demux/decode loop, resampling to float, MD5) on a fuzzed audio file, then
// MonoLoader (AudioLoader + MonoMixer + Resample) at a sample rate picked by the first byte.
#include "common.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  fuzzInit();
  if (size < 1) return -1;
  static const Real rates[4] = {44100.f, 16000.f, 22050.f, 8000.f};
  Real rate = rates[data[0] & 3];
  static const char* const mixes[3] = {"mix", "left", "right"};
  std::string mix = mixes[(data[0] >> 2) % 3];
  TempFile in(data + 1, size - 1);
  if (in.path.empty()) return 0;
  {
    Algorithm* a = AlgorithmFactory::create("AudioLoader");
    std::vector<StereoSample> audio;
    Real sr; int ch, br; std::string md5, codec;
    try {
      a->configure("filename", in.path, "computeMD5", true);
      a->output("audio").set(audio);
      a->output("sampleRate").set(sr);
      a->output("numberChannels").set(ch);
      a->output("md5").set(md5);
      a->output("bit_rate").set(br);
      a->output("codec").set(codec);
      a->compute();
    } catch (const EssentiaException&) {
      delete a;
      return 0;
    }
    delete a;
  }
  Algorithm* m = AlgorithmFactory::create("MonoLoader");
  std::vector<Real> mono;
  try {
    m->configure("filename", in.path, "sampleRate", rate, "downmix", mix);
    m->output("audio").set(mono);
    m->compute();
  } catch (const EssentiaException&) {
  }
  delete m;
  return 0;
}
