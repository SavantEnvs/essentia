// YamlInput (format=json) on a fuzzed file: JsonConvert (json -> yaml) then the yaml AST
// parser and Pool::merge; the resulting Pool is then written back with YamlOutput (yaml and json).
#include "common.h"
#include <essentia/utils/yamlast.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  fuzzInit();
  TempFile in(data, size);
  if (in.path.empty()) return 0;
  Pool pool;
  Algorithm* a = AlgorithmFactory::create("YamlInput");
  try {
    a->configure("filename", in.path, "format", std::string("json"));
    a->output("pool").set(pool);
    a->compute();
  } catch (const EssentiaException&) {
    delete a;
    return 0;
  } catch (const YamlException&) {  // the YAML parser's own error type (utils/yamlast.h)
    delete a;
    return 0;
  }
  delete a;
  // Round trip: serialise what was parsed.
  const char* formats[2] = {"yaml", "json"};
  for (const char* f : formats) {
    TempFile out(nullptr, 0);
    if (out.path.empty()) continue;
    Algorithm* w = AlgorithmFactory::create("YamlOutput");
    try {
      w->configure("filename", out.path, "format", std::string(f), "writeVersion", false);
      w->input("pool").set(pool);
      w->compute();
    } catch (const EssentiaException&) {
    } catch (const YamlException&) {
    }
    delete w;
  }
  return 0;
}
