// Erzeugt kaskade/tables.h aus den gemessenen Kennlinien (../src/Common.hpp) und den berechneten Werkswellen.
//   g++ -std=gnu++17 gen_tables.cpp ../src/Waves.cpp -o /tmp/gen && /tmp/gen > kaskade/tables.h
#include "../src/Common.hpp"
#include <cstdio>
#include <functional>
static void tab(const char* n, int c, std::function<double(int)> f) { printf("static const float %s[%d] = {", n, c); for (int i = 0; i < c; ++i) printf("%s%#.7gf", i ? (i % 10 ? "," : ",\n") : "", [](double v) { return v; }(f(i)) + 0.0); puts("};"); }
int main() {
    const double FOS = 44100. * 2;
    puts("/* SPDX-License-Identifier: GPL-3.0-only */\n/* Erzeugt von gen_tables.cpp, nicht von Hand ändern. */");
    // Filterkoeffizient tan(pi fc / fos) je Viertelstufe des Cutoff-Werts
    tab("T_G", 1025, [&](int i) { return std::tan(M_PI * std::min(.46 * FOS / 2 * 1.08, double(cutoffHz(i / 4.f))) / FOS) + 1e-9; });
    tab("T_K", 256, [](int i) { return resoK(float(i)); });
    tab("T_SHIFT", 256, [](int i) { return cutoffShift(115.f, float(i)); });
    tab("T_DRIVE", 256, [](int i) { return resoDrive(float(i)) / .5 + 1e-9; });
    tab("T_DIST", 256, [](int i) { return distGain(float(i)); });
    tab("T_LEVEL", 256, [](int i) { return distLevel(float(i)); });
    tab("T_VOL", 256, [](int i) { return volGain(float(i)); });
    tab("T_DEC1", 256, [](int i) { return 1. / (44100. * decayT(float(i))); });
    tab("T_DEC2", 256, [](int i) { return 1. / (44100. * ampT(float(i))); });
    tab("T_AMP", 257, [](int i) { return ampCurve(i / 256.f); });
    tab("T_TANH", 513, [](int i) { return std::tanh(i / 64.); });
    tab("T_EXP2", 65, [](int i) { return std::exp2(i / 64.); });
    { double h[24], s = 0; for (int i = 0; i < 24; ++i) { double x = i - 11.5, t = 2 * M_PI * i / 23, w = .42 - .5 * std::cos(t) + .08 * std::cos(2 * t); h[i] = std::sin(2 * M_PI * .235 * x) / (M_PI * x) * (w + 1e-6); s += h[i]; } tab("T_FIR", 24, [&](int i) { return h[i] / s; }); }
    auto b = factoryBank(); printf("static const signed char T_WAVES[25600] = {"); for (size_t i = 0; i < b->raw.size(); ++i) printf("%s%d", i ? (i % 32 ? "," : ",\n") : "", b->raw[i]); puts("};");
    puts("typedef struct { const char *name; unsigned char v[7], mode, vel, keyf, retr, depth; } own_t;"); auto& o = ownPresets(); printf("#define N_OWN %zu\nstatic const own_t OWN[N_OWN] = {\n", o.size());
    for (auto& p : o) { std::string n; for (size_t i = 0; i < p.name.size(); ++i) { unsigned char c = p.name[i]; if (c == 0xC3) { c = p.name[++i]; n += c == 0xA4 || c == 0x84 ? "AE" : c == 0xB6 || c == 0x96 ? "OE" : c == 0xBC || c == 0x9C ? "UE" : "SS"; } else n += char(std::toupper(c)); }
        printf("    {\"%s\", {%d,%d,%d,%d,%d,%d,%d}, %d, %d, %d, %d, %d},\n", n.c_str(), int(p.v[pWave]), int(p.v[pCutoff]), int(p.v[pReso]), int(p.v[pEnvMod]), int(p.v[pDecay]), int(p.v[pDist]), int(p.v[pAmpTime]), int(p.v[pAmpMode]), int(p.vel), int(p.key), int(p.retr), int(p.lfoDepth)); }
    puts("};");
}
