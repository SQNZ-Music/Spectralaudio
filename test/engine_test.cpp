#include "../src/Engine.hpp"
#include <cstdio>
#include <chrono>
using V = std::vector<float>;
static V render(Engine& e, int note, double sec, double hold = 1e9, int vel = 100) {
    const int N = int(sec * 48000); V o(N); uint8_t on[3] = {0x90, uint8_t(note), uint8_t(vel)}, off[3] = {0x80, uint8_t(note), 0}; e.midi(on, 3);
    bool done = false;
    for (int i = 0; i < N; i += 64) { if (!done && i >= hold * 48000) { e.midi(off, 3); done = true; } e.process(nullptr, &o[i], std::min(64, N - i)); }
    return o;
}
static double mag(const V& v, double f, int a, int n) { double r = 0, m = 0, c = 0; for (int i = 0; i < n; ++i) { double w = .5 - .5 * std::cos(2 * M_PI * i / n), t = 2 * M_PI * f * (a + i) / 48000; r += w * v[a + i] * std::cos(t); m += w * v[a + i] * std::sin(t); c += w; } return 2 * std::hypot(r, m) / c; }
static double db(double x) { return 20 * std::log10(x + 1e-12); }
static double freq(const V& v, int a, int b) { double first = -1, last = -1; int n = 0; for (int i = a + 1; i < b; ++i) if (v[i - 1] < 0 && v[i] >= 0) { double t = i - v[i] / (v[i] - v[i - 1]); if (first < 0) first = t; last = t; ++n; } return n > 1 ? (n - 1) * 48000. / (last - first) : 0; }
static double rms(const V& v, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += v[i] * v[i]; return std::sqrt(s / (b - a)); }
static double peak(const V& v) { double m = 0; for (float x : v) m = std::max(m, double(std::fabs(x))); return m; }
static void plain(Engine& e, float cut, float res = 0) { e.setBank(factoryBank()); e.p[pCutoff] = cut; e.p[pReso] = res; e.p[pEnvMod] = 128; e.p[pDist] = 0; e.p[pKeyfollow] = 0; }
int main(int c, char** a) {
    { Engine e; plain(e, 255); e.p[pWave] = 98; for (int m : {0, 1}) { e.p[pOscMode] = m; e.reset(); V o = render(e, 69, 1); printf("A4 %s: %.2f Hz\n", m ? "Clean" : "Original", freq(o, 9600, 48000)); } }
    puts("Eigenschwingung:"); for (float r : {200.f, 220.f, 232.f, 240.f, 254.f}) { Engine e; std::vector<int8_t> z(256, 0); plain(e, 127.5f, r); e.setBank(bankFromRaw(z.data(), 1)); e.reset(); V o = render(e, 60, 4); printf("  Reso %.0f: %.1f dB, %.1f Hz (Regler %.1f)\n", r, db(rms(o, 144000, 192000)), freq(o, 144000, 192000), cutoffHz(127)); }
    puts("Aliasing Säge Note 96:"); for (int m : {0, 1}) { Engine e; plain(e, 255); e.p[pOscMode] = m; e.reset(); V o = render(e, 96, 2); double f0 = freq(o, 24000, 90000), ref = mag(o, f0, 24000, 32768), w = 0; for (double f = 100; f < 20000; f += 37) { double r = f / f0; if (std::fabs(r - std::round(r)) * f0 < 40) continue; w = std::max(w, mag(o, f, 24000, 32768)); } printf("  %s %.1f dB\n", m ? "Clean" : "Original", db(w / ref)); }
    auto show = [](const Preset& q) { Engine e; e.setBank(factoryBank()); for (int k = 0; k < 9; ++k) if (q.v[k] >= 0) e.p[k] = q.v[k]; e.p[pKeyfollow] = q.key; e.p[pRetrigger] = q.retr; e.p[pVelTarget] = q.vel; e.p[pOscMode] = q.osc; e.reset(); V o = render(e, 40, 1, .4); double pk = peak(o), r = db(rms(o, 0, 19200)); printf("  %-16s Peak %.2f RMS %.1f dB%s\n", q.name.c_str(), pk, r, pk < .03 ? "  LEISE" : ""); };
    for (const Preset& q : ownPresets()) show(q);
    Sounds s; for (int i = 1; i < c; ++i) { std::string m; bool ok = loadSounds(s, a[i], m); printf("%d %s -> %d Sounds, Setup %d\n", ok, m.c_str(), s.count(), s.haveSetup); }
    for (int i = 0; i < 99; ++i) if (s.have[i]) show(s.preset(i));
    { uint32_t q = 1; double pk = 0; bool bad = false; auto R = [&] { q = q * 1664525u + 1013904223u; return (q >> 8) / 16777216.f; }; for (double sr : {44100., 96000., 192000.}) { Engine e; e.setRate(sr); e.playing = true; float o[128], x[128]; for (int i = 0; i < 8000; ++i) { for (int k = 0; k < 3; ++k) { int j = int(R() * kParamCount); e.p[j] = fromNorm(j, R()); } uint8_t m[3] = {uint8_t(R() < .5 ? 0x90 : R() < .7 ? 0x80 : 0xB0), uint8_t(R() * 127), uint8_t(R() * 127)}; e.midi(m, 3); for (float& z : x) z = R() * 2 - 1; e.ppq = i * .01; e.process(x, o, 128); for (float z : o) { if (!(std::fabs(z) < 10)) bad = true; pk = std::max(pk, double(std::fabs(z))); } } } printf("Belastung Peak %.2f %s\n", pk, bad ? "FEHLER" : "stabil"); }
}
