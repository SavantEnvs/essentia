// Shared helpers for the essentia fuzz harnesses.
//
// The algorithm harnesses go through essentia's public API: AlgorithmFactory::create(name),
// configure() with parameters derived from the input (validated by essentia's own parameter
// ranges), every input fed from the fuzz data, every output bound, compute(). EssentiaException is
// essentia's documented error channel for bad parameters and inputs, so it is caught; anything
// else (ASan/UBSan reports, other exceptions, hangs) is a finding.
//
// State kept across inputs: essentia::init() (the factory registry, read-only after init) and the
// log switches turned off once in init. Algorithms are created and deleted per input.
#pragma once
#include <essentia/algorithmfactory.h>
#include <essentia/essentiamath.h>
#include <essentia/pool.h>
#include <essentia/debugging.h>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <unistd.h>
#include <vector>

using namespace essentia;
using namespace essentia::standard;

static inline void fuzzInit() {
  static bool done = false;
  if (done) return;
  essentia::init();
  essentia::infoLevelActive = false;
  essentia::warningLevelActive = false;
  essentia::errorLevelActive = false;
  done = true;
}

// Byte reader: header values from the front, payload is what is left.
struct Bytes {
  const uint8_t* d;
  size_t n;
  uint8_t u8() { if (!n) return 0; uint8_t v = *d; d++; n--; return v; }
  uint16_t u16() { return (uint16_t)(u8() | (u8() << 8)); }
  float f32() {
    if (n < 4) { n = 0; return 0.f; }
    float v; memcpy(&v, d, 4); d += 4; n -= 4; return v;
  }
  // Remaining bytes as 16-bit PCM in [-1, 1).
  std::vector<Real> pcm(size_t maxSamples = 1 << 17) {
    std::vector<Real> v;
    while (n >= 2 && v.size() < maxSamples) v.push_back((int16_t)u16() / 32768.f);
    return v;
  }
  // Remaining bytes as raw floats (NaN/inf included).
  std::vector<Real> floats(size_t maxValues = 1 << 16) {
    std::vector<Real> v;
    while (n >= 4 && v.size() < maxValues) v.push_back(f32());
    return v;
  }
};

// Writes the data to a fresh scratch file under $TMPDIR (default /tmp) with the given suffix.
struct TempFile {
  std::string path;
  TempFile(const uint8_t* d, size_t n, const std::string& suffix = "") {
    const char* t = getenv("TMPDIR");
    std::string tmpl = std::string(t && *t ? t : "/tmp") + "/essfuzzXXXXXX" + suffix;
    std::vector<char> buf(tmpl.begin(), tmpl.end());
    buf.push_back(0);
    int fd = mkstemps(buf.data(), (int)suffix.size());
    if (fd < 0) return;
    size_t off = 0;
    while (off < n) {
      ssize_t w = write(fd, d + off, n - off);
      if (w <= 0) break;
      off += (size_t)w;
    }
    close(fd);
    path = buf.data();
  }
  ~TempFile() { if (!path.empty()) unlink(path.c_str()); }
};

// Owns the storage bound to an algorithm's outputs.
struct Outputs {
  std::vector<std::shared_ptr<void>> keep;
  template <typename T> void bind(OutputBase* o) {
    auto p = std::make_shared<T>();
    o->set(*p);
    keep.push_back(p);
  }
  void bindAll(Algorithm* a) {
    const Algorithm::OutputMap& outs = a->outputs();
    for (int i = 0; i < outs.size(); i++) {
      OutputBase* o = outs[i].second;
      const std::type_info& t = o->typeInfo();
#define ESS_BIND(T) if (t == typeid(T)) { bind<T>(o); continue; }
      ESS_BIND(Real) ESS_BIND(int) ESS_BIND(bool) ESS_BIND(std::string)
      ESS_BIND(std::vector<Real>) ESS_BIND(std::vector<int>) ESS_BIND(std::vector<std::string>)
      ESS_BIND(std::vector<std::vector<Real>>) ESS_BIND(std::vector<std::complex<Real>>)
      ESS_BIND(std::vector<std::vector<std::complex<Real>>>) ESS_BIND(std::vector<StereoSample>)
      ESS_BIND(TNT::Array2D<Real>) ESS_BIND(std::vector<TNT::Array2D<Real>>) ESS_BIND(Pool)
      ESS_BIND(StereoSample) ESS_BIND(std::vector<std::vector<int>>)
      ESS_BIND(std::vector<std::vector<std::string>>)
#undef ESS_BIND
    }
  }
};

// Sets a random subset of the algorithm's parameters from the header bytes. Numeric values stay
// near the default (scaled or small integers); string parameters pick from the {a,b,...} set the
// algorithm declares. Out-of-range values are rejected by essentia's own range check.
static inline ParameterMap fuzzParams(Algorithm* a, Bytes& b) {
  ParameterMap pm;
  const ParameterMap& defs = a->defaultParameters();
  for (ParameterMap::const_iterator it = defs.begin(); it != defs.end(); ++it) {
    uint8_t sel = b.u8();
    if ((sel & 3) != 0) continue;  // keep the default 3 times in 4
    const Parameter& p = it->second;
    if (!p.isConfigured()) continue;
    uint8_t v = b.u8();
    switch (p.type()) {
      case Parameter::REAL: {
        static const float f[16] = {0.f, 0.001f, 0.1f, 0.25f, 0.5f, 0.9f, 1.f, 1.1f,
                                    2.f, 4.f, 10.f, 100.f, -1.f, -0.5f, 3.f, 0.75f};
        pm.add(it->first, Parameter((Real)(p.toReal() * f[v & 15] + ((v >> 4) == 15 ? 1.f : 0.f))));
        break;
      }
      case Parameter::INT: {
        int base = p.toInt();
        int choice[8] = {0, 1, 2, base / 2, base * 2, base + 1, (int)(v >> 3) + 3, 1 << (v % 16)};
        pm.add(it->first, Parameter(choice[v & 7]));
        break;
      }
      case Parameter::BOOL:
        pm.add(it->first, Parameter((bool)(v & 1)));
        break;
      case Parameter::STRING: {
        std::string range;
        try { range = a->parameterRange[it->first]; } catch (...) {}
        if (range.size() > 2 && range[0] == '{') {
          std::vector<std::string> opts;
          std::string cur;
          for (size_t i = 1; i < range.size(); i++) {
            char c = range[i];
            if (c == ',' || c == '}') { if (!cur.empty()) opts.push_back(cur); cur.clear(); }
            else cur += c;
          }
          if (!opts.empty()) pm.add(it->first, Parameter(opts[v % opts.size()]));
        }
        break;
      }
      default:
        break;
    }
  }
  return pm;
}

// Owns the storage fed to an algorithm's inputs.
struct Inputs {
  std::vector<std::shared_ptr<void>> keep;
  template <typename T> void feed(InputBase* in, std::shared_ptr<T> p) {
    in->set(*p);
    keep.push_back(p);
  }
  // Algorithms whose inputs are independent signals (a query and a reference, two arrays to
  // correlate). Only these see a different length per input.
  static bool independentInputs(const std::string& name) {
    static const char* const kNames[] = {"CrossCorrelation", "ChromaCrossSimilarity",
                                         "CrossSimilarityMatrix"};
    for (const char* n : kNames)
      if (name == n) return true;
    return false;
  }
  // Every input gets data of its type, built from the signal: vectors get the signal (or a slice
  // of it), matrices get it reshaped to `cols` columns, scalars get one sample scaled. The other
  // algorithms take parallel arrays (peak frequencies/magnitudes/phases, per-contour bins/
  // saliences/start times) that a real caller always passes with one entry per item, so all their
  // vector inputs get the same length and all their matrix inputs the same row count; only the
  // slice start differs.
  void feedAll(Algorithm* a, const std::vector<Real>& sig, int cols, uint8_t split) {
    const Algorithm::InputMap& ins = a->inputs();
    const bool independent = independentInputs(a->name());
    size_t start = 0;
    for (int i = 0; i < ins.size(); i++) {
      InputBase* in = ins[i].second;
      const std::type_info& t = in->typeInfo();
      std::vector<Real> part = sig;
      if (ins.size() > 1 && !sig.empty()) {
        int bit = independent ? (i % 8) : 0;
        size_t len = sig.size() * ((split >> bit) & 1 ? 1 : 2) / 3;
        if (len == 0) len = 1;
        start = (start + len / 2) % sig.size();
        part.resize(len);
        for (size_t k = 0; k < len; k++) part[k] = sig[(start + k) % sig.size()];
      }
      if (t == typeid(std::vector<Real>)) { feed(in, std::make_shared<std::vector<Real>>(part)); continue; }
      if (t == typeid(Real)) {
        feed(in, std::make_shared<Real>(part.empty() ? 0.f : part[0] * 1000.f));
        continue;
      }
      if (t == typeid(int)) {
        feed(in, std::make_shared<int>(part.empty() ? 0 : (int)(part[0] * 100)));
        continue;
      }
      if (cols < 1) cols = 1;
      size_t rows = part.size() / cols;
      if (t == typeid(std::vector<std::vector<Real>>)) {
        auto m = std::make_shared<std::vector<std::vector<Real>>>(rows);
        for (size_t r = 0; r < rows; r++) (*m)[r].assign(part.begin() + r * cols, part.begin() + (r + 1) * cols);
        feed(in, m);
        continue;
      }
      if (t == typeid(TNT::Array2D<Real>)) {
        auto m = std::make_shared<TNT::Array2D<Real>>((int)rows, cols);
        for (size_t r = 0; r < rows; r++)
          for (int c = 0; c < cols; c++) (*m)[r][c] = part[r * cols + c];
        feed(in, m);
        continue;
      }
      if (t == typeid(std::vector<std::complex<Real>>)) {
        auto v = std::make_shared<std::vector<std::complex<Real>>>();
        for (size_t k = 0; k + 1 < part.size(); k += 2) v->push_back(std::complex<Real>(part[k], part[k + 1]));
        feed(in, v);
        continue;
      }
      if (t == typeid(std::vector<StereoSample>)) {
        auto v = std::make_shared<std::vector<StereoSample>>();
        for (size_t k = 0; k + 1 < part.size(); k += 2) {
          StereoSample s; s.first = part[k]; s.second = part[k + 1]; v->push_back(s);
        }
        feed(in, v);
        continue;
      }
      // Unknown input type: leave unbound; compute() then throws EssentiaException.
    }
  }
};

// One fuzz input for an algorithm family. Layout: [algo selector][cols][split][param bytes...]
// then the payload (16-bit PCM, or raw floats when `rawFloats`).
static inline int runAlgorithmFamily(const char* const* names, size_t count, const uint8_t* data,
                                     size_t size, bool rawFloats, size_t maxSamples = 1 << 16) {
  fuzzInit();
  if (size < 4 || count == 0) return -1;
  Bytes b{data, size};
  const char* name = names[b.u8() % count];
  int cols = 1 + b.u8() % 64;
  uint8_t split = b.u8();
  Algorithm* a = nullptr;
  try {
    a = AlgorithmFactory::create(name);
  } catch (const EssentiaException&) {
    return 0;
  }
  try {
    ParameterMap pm = fuzzParams(a, b);
    a->configure(pm);
    std::vector<Real> sig = rawFloats ? b.floats(maxSamples) : b.pcm(maxSamples);
    Inputs in;
    Outputs out;
    in.feedAll(a, sig, cols, split);
    out.bindAll(a);
    a->compute();
  } catch (const EssentiaException&) {
  }
  delete a;
  return 0;
}

#define ESS_FAMILY_HARNESS(NAMES, RAW)                                              \
  extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {         \
    return runAlgorithmFamily(NAMES, sizeof(NAMES) / sizeof(NAMES[0]), data, size, RAW); \
  }
