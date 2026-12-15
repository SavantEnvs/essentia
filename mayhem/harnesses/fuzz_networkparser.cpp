// essentia::scheduler::NetworkParser: the ASCII-art network description parser (AsciiCanvas,
// AsciiDAGParser box/arrow detection), then creation of the named algorithms and their connections.
// The input is split into lines; the first byte picks whether connections are created.
#include "common.h"
#include <essentia/scheduler/networkparser.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  fuzzInit();
  if (size < 1) return -1;
  bool connect = data[0] & 1;
  std::string text(reinterpret_cast<const char*>(data + 1), size - 1);
  std::vector<std::string> lines;
  size_t pos = 0;
  while (pos <= text.size() && lines.size() < 48) {
    size_t nl = text.find('\n', pos);
    if (nl == std::string::npos) nl = text.size();
    lines.push_back(text.substr(pos, nl - pos));
    pos = nl + 1;
  }
  // The parser takes a fixed-size const char*[] (it uses ARRAY_SIZE): pad with empty lines.
  const char* network[48];
  for (size_t i = 0; i < 48; i++) network[i] = i < lines.size() ? lines[i].c_str() : "";
  // NetworkParser::createNetwork asserts the network has a root node (networkparser.cpp:56): its
  // contract is a non-empty network. Reject descriptions in which the ASCII parser finds no box.
  try {
    AsciiDAGParser dag(network);
    if (dag.nodes().empty()) return -1;
  } catch (const EssentiaException&) {
    return 0;
  }
  try {
    scheduler::NetworkParser parser(network, connect);
  } catch (const EssentiaException&) {
  }
  return 0;
}
