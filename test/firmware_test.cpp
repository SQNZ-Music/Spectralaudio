// Gibt Tonhöhe und Cutoff-Wert der Engine aus, zum Vergleich mit der emulierten Firmware.
#include "../src/Engine.hpp"
#include <cstdio>
int main() { Engine e; e.p[pBend] = 1; float o[64];
  for (int kf = 0; kf < 2; ++kf) for (int c : {255, 100}) for (int n = 36; n <= 96; ++n) { e.p[pKeyfollow] = kf; e.p[pCutoff] = c; uint8_t m[3] = {0x90, uint8_t(n), 100}; e.midi(m, 3); printf("N %d %d %d %.3f %.0f\n", kf, c, n, e.dbgHz(), e.dbgHw(0)); m[0] = 0x80; e.midi(m, 3); }
  uint8_t m[3] = {0x90, 60, 100}; e.midi(m, 3); for (int v = 0; v < 128; v += 5) { uint8_t b[3] = {0xE0, 0, uint8_t(v)}; e.midi(b, 3); e.process(nullptr, o, 64); printf("B %d %.3f\n", v, e.dbgHz()); }
  uint8_t b[3] = {0xE0, 0, 64}, w[3] = {0xB0, 1, 127}; e.midi(b, 3); e.midi(w, 3);
  for (int dp : {0, 1, 5}) for (int d : {2, 30, 70, 90}) { e.p[pLfoDepth] = dp; e.p[pLfoRate] = d; e.reset(); m[0] = 0x90; e.midi(m, 3); e.midi(w, 3); for (int i = 0; i < 900; ++i) { e.dbgStep(); printf("L %d %d %.3f\n", dp, d, e.dbgHz()); } }
}
