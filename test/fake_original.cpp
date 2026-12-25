// Spielt die Messfahrt mit der eigenen Engine ab, um wellen_auslesen.py gegen bekannte Wellen zu prüfen.
#include "../src/Engine.hpp"
#include <cstdio>
int main() { Engine e; e.setBank(factoryBank()); e.p[pCutoff] = 255; e.p[pReso] = 0; e.p[pEnvMod] = 128; e.p[pDist] = 0; e.p[pAmpTime] = 0; std::vector<float> o(48000 * 153); e.reset();
  size_t pos = 48000 * 2 + 137; for (int w = 0; w < 100; ++w) { uint8_t c[3] = {0xB0, 22, uint8_t(w)}, a[3] = {0x90, 51, 100}, b[3] = {0x80, 51, 0}; e.midi(c, 3); e.midi(a, 3); e.process(nullptr, &o[pos], 57600); e.midi(b, 3); e.process(nullptr, &o[pos + 57600], 14400); pos += 72000; }
  fwrite(o.data(), 4, o.size(), stdout); fwrite(factoryBank()->raw.data(), 1, 25600, stderr); }
