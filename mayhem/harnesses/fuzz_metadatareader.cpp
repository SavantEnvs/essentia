// MetadataReader (TagLib tag reading, tag pool building, cover art filtering) on a fuzzed file.
// TagLib picks the container from the file name, so the first byte picks the extension.
#include "common.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  fuzzInit();
  if (size < 1) return -1;
  static const char* const ext[8] = {".mp3", ".flac", ".ogg", ".m4a", ".wav", ".aiff", ".opus", ".ape"};
  bool filter = (data[0] >> 3) & 1;
  TempFile in(data + 1, size - 1, ext[data[0] & 7]);
  if (in.path.empty()) return 0;
  Algorithm* a = AlgorithmFactory::create("MetadataReader");
  Outputs out;
  try {
    a->configure("filename", in.path, "failOnError", true, "filterMetadata", filter);
    out.bindAll(a);
    a->compute();
  } catch (const EssentiaException&) {
  }
  delete a;
  return 0;
}
