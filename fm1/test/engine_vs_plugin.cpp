// Vergleicht die FM-1-Engine mit dem Plugin: Pegel je Terzband für viele Einstellungen.
#include "../../src/Engine.hpp"
#include "../kaskade/engine.h"
#include <complex>
#include <chrono>
#include <cstdio>
static std::vector<double> bands(const std::vector<float>& x, int a) { const int N = 8192; static std::vector<std::complex<double>> f(N); for (int i = 0; i < N; ++i) f[i] = x[a + i] * (.5 - .5 * std::cos(2 * M_PI * i / N));
    for (int i = 1, j = 0; i < N; ++i) { int b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(f[i], f[j]); } for (int l = 2; l <= N; l <<= 1) for (int i = 0; i < N; i += l) for (int k = 0; k < l / 2; ++k) { auto w = std::polar(1., -2 * M_PI * k / l), u = f[i + k], v = f[i + k + l / 2] * w; f[i + k] = u + v; f[i + k + l / 2] = u - v; }
    std::vector<double> o; for (double c = 60; c < 16000; c *= 1.26) { double s = 1e-9; for (int k = int(c / 1.12 * N / 44100); k < int(c * 1.12 * N / 44100) + 1; ++k) s += std::norm(f[k]); o.push_back(10 * std::log10(s)); } return o; }
int main() {
    double tot = 0, worst = 0; int n = 0; static kas_t k; uint32_t r = 7; auto R = [&](int m) { r = r * 1664525u + 1013904223u; return int((r >> 8) % m); };
    for (int t = 0; t < 300; ++t) {
        Engine e; e.setBank(factoryBank()); e.setRate(44100); kas_init(&k, 0); int v[7] = {R(99), 40 + R(210), R(250), R(256), 150 + R(90), R(256), 100 + R(140)}, note = 35 + R(50), mode = R(4) == 0;
        const int id[7] = {pWave, pCutoff, pReso, pEnvMod, pDecay, pDist, pAmpTime}, ik[7] = {P_WAVE, P_CUT, P_RES, P_ENV, P_DEC, P_DIST, P_REL}; for (int i = 0; i < 7; ++i) { e.p[id[i]] = v[i]; k.p[ik[i]] = v[i]; } e.p[pAmpMode] = mode; k.p[P_MODE] = mode;
        e.p[pKeyfollow] = k.p[P_KEYF] = R(2); e.reset(); uint8_t m[3] = {0x90, uint8_t(note), 100}; e.midi(m, 3); kas_note(&k, note, 100);
        std::vector<float> a(11025), b(11025); std::vector<int32_t> o(22050, 0); e.process(nullptr, a.data(), 11025); for (int i = 0; i < 11025; i += 256) kas_render(&k, &o[2 * i], std::min(256, 11025 - i)); for (int i = 0; i < 11025; ++i) b[i] = o[2 * i] / 32767.f;
        auto x = bands(a, 1500), y = bands(b, 1500); double mx = -99, s = 0; int c = 0; for (double q : x) mx = std::max(mx, q); if (mx < -20) continue; for (size_t i = 0; i < x.size(); ++i) if (x[i] > mx - 45) { s += (x[i] - y[i]) * (x[i] - y[i]); ++c; } s = std::sqrt(s / c); tot += s; ++n; if (s > worst) { worst = s; printf("  bisher schlechteste %.2f dB: Welle %d Cut %d Res %d Env %d Dec %d Dist %d Rel %d Note %d\n", s, v[0], v[1], v[2], v[3], v[4], v[5], v[6], note); } }
    printf("%d Einstellungen, mittlere Abweichung %.2f dB\n", n, tot / n);
    kas_init(&k, 0); kas_note(&k, 40, 100); std::vector<int32_t> o(512); auto t = std::chrono::steady_clock::now(); for (int i = 0; i < 6000; ++i) kas_render(&k, o.data(), 256); printf("PC: %.1f ns je Abtastwert, RAM %zu Byte\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count() / (6000 * 256) * 1e9, sizeof(kas_t));
}
