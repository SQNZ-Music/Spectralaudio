// Spielt eine Messdatei mit der Engine ab: Wellen.bin, Distortion fest (-1 = aus der Datei), Datei.mid, Sekunden; und schreibt float32, 44,1 kHz.
#include "../src/Engine.hpp"
#include <cstdio>
#include <cstdlib>
int main(int, char** a) { std::string er; Engine e; e.setBank(loadBankFile(a[1], er)); e.setRate(44100); const float dist = float(std::atof(a[2])); std::vector<float> o(size_t(44100 * std::atof(a[4])));
  FILE* f = std::fopen(a[3], "rb"); std::vector<uint8_t> d(20000); d.resize(std::fread(d.data(), 1, d.size(), f)); std::fclose(f);
  size_t i = 22, pos = 0; double t = 0; e.p[pRetrigger] = 0;
  while (i < d.size()) { uint32_t v = 0; do v = v << 7 | (d[i] & 127); while (d[i++] & 128); t += v / 960.; const size_t to = std::min(o.size(), size_t(std::max(0., t - 1.0) * 44100));
    if (to > pos) { if (dist >= 0) e.p[pDist] = dist; e.process(nullptr, &o[pos], int(to - pos)); pos = to; } if (d[i] == 255) { i += 3 + d[i + 2]; continue; } e.midi(&d[i], 3); i += 3; }
  if (pos < o.size()) e.process(nullptr, &o[pos], int(o.size() - pos)); std::fwrite(o.data(), 4, o.size(), stdout); }
