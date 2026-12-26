// Kaskade – Klangerzeugung (ohne Abhängigkeit vom Plugin-Rahmen, offline testbar)
// Modus "Original" rechnet Tonhöhe, LFO, Bender und Regler so grob wie die Firmware 1.14 des Syntrack.
// Welle -> 4-Pol-Kaskade -> Verzerrer -> VCA -> Volume, vierfach überabgetastet
#pragma once
#include "Common.hpp"

class Engine {
public:
    static constexpr int OS = 4, TAPS = 96;
    float p[kParamCount];
    double bpm = 120; bool playing = false; double ppq = 0;

    Engine() {
        for (int i = 0; i < kParamCount; ++i) p[i] = kParams[i].def;
        bank = defaultBank();
        double sum = 0;                                   // Dezimations-FIR (Blackman-Sinc)
        for (int i = 0; i < TAPS; ++i) {
            const double x = i - (TAPS - 1) / 2., t = 2 * M_PI * i / (TAPS - 1), fc = .44 / OS;
            const double w = .42 - .5 * std::cos(t) + .08 * std::cos(2 * t);
            fir[i] = float(std::sin(2 * M_PI * fc * x) / (M_PI * x) * w); sum += fir[i];
        }
        for (float& f : fir) f /= float(sum);
        setRate(48000);
    }
    void setRate(double r) { sr = r; reset(); }
    void setBank(const BankPtr& b) { bank = b; }
    void swapBank(BankPtr& b) { std::swap(bank, b); }      // gibt nichts im Audio-Thread frei
    void reset() {
        std::memset(s, 0, sizeof s); std::memset(hist, 0, sizeof hist); hp = 0;
        env1 = env2 = 0; att1 = att2 = false; gate = false; nHeld = 0; sustain = false;
        phase = 0; lfoF = 0; dcX = dcY = 0; bend14 = 8192; mod = touch = 0;
        pitch = tgtPitch = 60; note = 60; vel = 100;
        tickT = 0; mux = 0; lfoCnt = 0; lfoUp = true; lfoPos = false; lastEighth = -1; for (int i = 0; i < 7; ++i) hw[i] = target(i);
        smCut = hw[0]; smRes = hw[1]; smEnv = hw[2]; smVol = hw[4] / 255; smDist = distGain(hw[5]); semis = pitchNow();
        smExt = p[pExtIn]; idle = true;
    }

    // ---- MIDI -------------------------------------------------------------------------------
    // Gibt den Parameterindex zurück, falls ein Controller einen Regler bewegt hat, sonst -1.
    int midi(const uint8_t* d, int n) {
        if (n < 2) return -1;
        const uint8_t st = d[0] & 0xF0, a = d[1] & 127, b = n > 2 ? d[2] & 127 : 0;
        if (st == 0x90 && b) noteOn(a, b);
        else if (st == 0x80 || st == 0x90) noteOff(a);
        else if (st == 0xE0) bend14 = b << 7 | a;
        else if (st == 0xD0) touch = a;
        else if (st == 0xB0) return cc(a, b);
        return -1;
    }

    // ---- Audio ------------------------------------------------------------------------------
    void process(const float* ext, float* out, int frames) {
        const double fos = sr * OS;
        const bool clean = p[pOscMode] > .5f, decayMode = p[pAmpMode] > .5f;
        const float sm = 1.f - std::exp(-1.f / float(sr * (clean ? .004 : .0008)));
        const float atk = 1.f - std::exp(-1.f / float(sr * .0004));
        const float dOff = 1.f / float(sr * .02);
        const float gl = p[pGlide] < .001f ? 1.f : 1.f - std::exp(-3.f / float(sr * p[pGlide]));
        const int w = std::min(int(p[pWave]), bank->count - 1);
        const float* st = &bank->step[size_t(w) * 256]; const float* in = &bank->integ[size_t(w) * 257];
        const double beat = bpm / 60. / sr; double pos = ppq;
        if (idle || clean) for (int i = 0; i < 7; ++i) hw[i] = target(i);
        float d1 = 0, d2 = 0, tCut = 0, tRes = 0, tEnv = 0, tVol = 0, tDist = 0; double hzBase = 0;
        const auto fetch = [&] {
            d1 = 1.f / float(sr * decayT(hw[3])); d2 = 1.f / float(sr * ampT(hw[6]));
            tCut = hw[0]; tRes = hw[1]; tEnv = hw[2]; tVol = hw[4] / 255; tDist = distGain(hw[5]);
            hzBase = noteHz(semis) * std::exp2(p[pTune] / 1200.);
        };
        fetch();

        for (int n = 0; n < frames; ++n) {
            const float x = ext ? ext[n] : 0.f;
            if (idle) { out[n] = 0; continue; }
            pitch += gl * (tgtPitch - pitch);
            if (playing && p[pLfoSync] > .5f) {              // Sync setzt den LFO nur auf jeder Achtel zurück, die Rate bleibt am Regler
                const int64_t e8 = int64_t(std::floor(pos * 2 + 1e-6)); if (e8 != lastEighth) { lastEighth = e8; lfoCnt = 0; lfoUp = true; lfoPos = false; lfoF = 0; } pos += beat;
            }
            // Hauptschleife des Prozessors: alle 0,62 ms neue Tonhöhe und reihum einer von sieben Reglern
            tickT += 1. / sr;
            if (tickT >= kLoop) { tickT -= kLoop; lfoStep(); semis = pitchNow(); if (!clean) { hw[mux] = target(mux); mux = (mux + 1) % 7; } fetch(); }
            smCut += sm * (tCut - smCut); smRes += sm * (tRes - smRes); smDist += sm * (tDist - smDist);
            smVol += sm * (tVol - smVol); smEnv += sm * (tEnv - smEnv); smExt += sm * (p[pExtIn] - smExt);

            // ENV 1: Filter. ENV 2: Lautstärke, wahlweise Release (mit Sustain) oder Decay.
            if (att1) { env1 += atk * (1.02f - env1); if (env1 >= 1) { env1 = 1; att1 = false; } } else env1 = std::max(0.f, env1 - d1);
            if (att2) { env2 += atk * (1.02f - env2); if (env2 >= 1) { env2 = 1; att2 = false; } }
            else if (decayMode) env2 = std::max(0.f, env2 - (gate ? d2 * slow(env2) : std::max(d2, dOff)));
            else if (!gate) env2 = std::max(0.f, env2 - d2 * slow(env2));
            if (!gate && !att2 && env2 < 1e-5f) { idle = true; env1 = env2 = 0; std::memset(s, 0, sizeof s); std::memset(hist, 0, sizeof hist); dcX = dcY = 0; out[n] = 0; continue; }

            const double hz = hzBase, inc = std::min(.4, hz / fos);
            float oct = smCut + envCode(smEnv, env1); oct += cutoffShift(oct, smRes);
            const float fc = std::min(float(.42 * sr * OS / 2), cutoffHz(oct));
            const float g = std::tan(float(M_PI) * fc / float(fos));
            const float k = resoK(smRes);
            const float inG = .5f;
            const float drive = smDist * resoDrive(smRes) / .5f, bias = std::tanh(.056f);
            const float vca = env2 * env2 * smVol * smVol;       // lineare Entladung, quadratischer VCA

            int lvl = 0; if (clean) { const double maxH = std::min(20000., sr * .45) / hz; while (lvl < WaveBank::kLevels - 1 && (127 >> lvl) > maxH) ++lvl; }
            const float* tb = clean ? bank->tab(w, lvl) : nullptr;

            for (int o = 0; o < OS; ++o) {
                float osc;
                if (clean) {
                    const float q = float(phase * WaveBank::kTab); const int i = std::min(int(q), WaveBank::kTab - 1);
                    osc = tb[i] + (q - i) * (tb[i + 1] - tb[i]);
                    phase += inc; if (phase >= 1) phase -= 1;
                } else {
                    // Treppensignal des 8-Bit-Speichers, exakt über das Abtastintervall gemittelt
                    const double q0 = phase * 256; phase += inc; const double q1 = phase * 256;
                    if (phase >= 1) phase -= 1;
                    const int i0 = std::min(255, int(q0)), j1 = int(q1), i1 = j1 & 255;
                    if (i0 == j1) osc = st[i0];
                    else osc = float((in[i1] + (q1 - j1) * st[i1] - in[i0] - (q0 - i0) * st[i0]) / (q1 - q0));
                }
                rng = rng * 1664525u + 1013904223u;
                const float noise = float(int32_t(rng)) * 2.3e-14f;
                const float y = ladder((osc * (1.f - smExt * .5f) + x * smExt) * inG + noise, g, k);
                hist[hp] = (std::tanh(y * drive + .056f) - bias) * vca;
                hp = (hp + 1) % TAPS;
            }
            float acc = 0; for (int i = 0, h = hp; i < TAPS; ++i) { acc += fir[i] * hist[h]; if (++h == TAPS) h = 0; }
            const float y = acc - dcX + dcR() * dcY; dcX = acc; dcY = y;
            out[n] = y * .9f;
        }
    }
    float gateLevel() const { return idle ? 0.f : env2; }
    double dbgHz() const { return noteHz(pitchNow()); }
    float dbgHw(int i) const { return target(i); }
    void dbgStep() { lfoStep(); }

private:
    BankPtr bank;
    double sr = 48000;
    float s[4], zi = 0, env1, env2;
    bool att1, att2, gate, sustain, idle = true;
    int held[32], nHeld = 0, note; float vel;
    double phase; float pitch, tgtPitch, semis = 60; int bend14 = 8192, mod = 0, touch = 0;
    // Zustand der Firmware
    double tickT = 0; int mux = 0, lfoCnt = 0; bool lfoUp = true, lfoPos = false; double lfoF = 0; int64_t lastEighth = -1; float hw[7];
    float smCut, smRes, smDist, smVol, smEnv, smExt, dcX, dcY;
    float fir[TAPS], hist[TAPS]; int hp = 0; uint32_t rng = 12345;

    float dcR() const { return 1.f - float(2 * M_PI * 2.2 / sr); }
    static float txx(float x) { const float a = x * x; return a > 40 ? 1.f / std::fabs(x) : ((a + 105) * a + 945) / ((15 * a + 420) * a + 945); }
    // Vier Tiefpassstufen mit Sättigung je Stufe, Rückkopplung ohne Verzögerung gelöst
    float ladder(float in, float f, float r) {
        const float ih = .5f * (in + zi); zi = in;
        const float t0 = txx(ih - r * s[3]), t1 = txx(s[0]), t2 = txx(s[1]), t3 = txx(s[2]), t4 = txx(s[3]);
        const float g0 = 1 / (1 + f * t1), g1 = 1 / (1 + f * t2), g2 = 1 / (1 + f * t3), g3 = 1 / (1 + f * t4);
        const float f3 = f * t3 * g3, f2 = f * t2 * g2 * f3, f1 = f * t1 * g1 * f2, f0 = f * t0 * g0 * f1;
        const float y3 = (g3 * s[3] + f3 * g2 * s[2] + f2 * g1 * s[1] + f1 * g0 * s[0] + f0 * in) / (1 + r * f0);
        const float xx = t0 * (in - r * y3);
        const float y0 = t1 * g0 * (s[0] + f * xx), y1 = t2 * g1 * (s[1] + f * y0), y2 = t3 * g2 * (s[2] + f * y1);
        const float yo = t4 * g3 * (s[3] + f * y2);
        s[0] += 2 * f * (xx - y0); s[1] += 2 * f * (y0 - y1); s[2] += 2 * f * (y1 - y2); s[3] += 2 * f * (y2 - yo);
        for (float& v : s) if (!(std::fabs(v) < 50.f)) v = 0;
        return y3;
    }
// Werte für die sieben Digital-Analog-Kanäle in der Reihenfolge der Firmware
    float target(int i) const {
        static const int id[7] = {pCutoff, pReso, pEnvMod, pDecay, pVolume, pDist, pAmpTime};
        const bool clean = p[pOscMode] > .5f; const int vt = int(p[pVelTarget]); float x = p[id[i]];
        if ((i == 4 && vt == 1) || (i == 5 && vt == 3) || (i == 0 && vt == 2)) x = vel * 2;
        if (!clean) x = std::floor(x);
        if (i == 0) {
            const int k = std::max(0, note - 35);
            if (p[pKeyfollow] > .5f) x += clean ? k * 2.25f : float(2 * k + k / 4);
            x = std::min(255.f, x);
            if (!clean && note < 51) x = std::min(x, 127.f + 8.f * k);   // tiefe Noten: Filter öffnet nicht ganz
        }
        return x;
    }
    void lfoStep() {
        const int R = lfoSpan(p[pLfoRate]);
        lfoF += 1. / (4. * R); lfoF -= std::floor(lfoF);
        if (lfoUp) { if (++lfoCnt >= R) { lfoCnt = R; lfoUp = false; } }
        else if (--lfoCnt <= 0) { lfoCnt = 0; lfoUp = true; lfoPos = !lfoPos; }
    }
    float pitchNow() const {
        const int amt = mod | touch, bs = kSemis[int(p[pBend])], ds = kSemis[int(p[pLfoDepth])];
        if (p[pOscMode] > .5f) {
            const float tri = float(lfoF < .5 ? 1 - std::fabs(4 * lfoF - 1) : std::fabs(4 * lfoF - 3) - 1);
            return pitch + (bend14 - 8192) / 8192.f * bs - tri * ds * amt / 127.f;
        }
        // Zehntel-Halbtöne, Ganzzahlen wie im Prozessor
        const int b = std::min(0xF8, std::max(8, (bend14 >> 7) * 2)), bd = 12 / bs, ld = 12 / ds;
        const int q = ((12 * lfoCnt >> 4) & 255) / std::max(1, lfoSpan(p[pLfoRate]) >> 4) * 10 & 255;
        const int l = (q / ld) * (amt >> 3) / 15;
        return float(int(std::lround(pitch * 10)) + b / bd - 128 / bd + (lfoPos ? l : -l)) / 10.f;
    }
    double noteHz(float m) const {
        if (p[pOscMode] > .5f) return 220. * std::exp2((m - 69) / 12.);     // Welle hat 256 Schritte: eine Oktave unter der Notennummer
        // Der Oszillator teilt einen festen Takt ganzzahlig; dazwischen wird in Zehnteln interpoliert
        const int t = int(std::lround(m * 10)), n = t >= 0 ? t / 10 : -1, f = t - n * 10, sc = n >= 67 ? 2 : 1;
        static const short D[78] = {3985,3761,3550,3351,3163,2985,2818,2659,2510,2369,2236,2111,1992,1880,1775,1675,1581,1492,1408,1329,1255,1184,1118,1055,996,940,887,837,790,746,704,664,627,592,558,527,996,940,887,837,790,746,704,664,627,592,558,527,497,469,443,418,394,372,351,332,313,295,279,263,248,234,221,208,197,186,175,165,156,147,139,131,124,117,110,104,98,92};
        const auto div = [&](int k) { return k >= 31 && k <= 108 ? double(D[k - 31]) : std::floor(195271. * (k >= 67 ? 2 : 1) / (440. * std::exp2((k - 69) / 12.))); };
        const double a = div(n), c = n == 66 ? a - 30 : div(n + 1);      // 66/67: Taktumschaltung
        return 97600. * sc / (a - std::floor((a - c) * f / 10));
    }
    // Bei sehr langen Zeiten fließt nur noch Leckstrom: die Entladung beginnt langsam und wird schneller
    float slow(float u) const { const float b = std::max(0.f, 1.f - (247.f - hw[6]) / 30.f); return 1.f + b * (2.2f * std::pow(1.f - u + 1e-4f, .545f) + .02f - 1.f); }
    void trigger() { att1 = true; att2 = true; }
    void noteOn(int n, int v) {
        removeHeld(n); if (nHeld == 32) { std::memmove(held, held + 1, 31 * sizeof(int)); --nHeld; }
        const bool legato = nHeld > 0 && gate; held[nHeld++] = n;
        note = n; vel = float(v); tgtPitch = float(n);
        if (idle || p[pGlide] < .001f) pitch = tgtPitch;
        gate = true; if (!legato || p[pRetrigger] > .5f) trigger();
        if (idle) {                                           // im Gerät läuft das Filter durch und schwingt bei voller Resonanz schon
            const float a = resoK(target(1)) > 4.f ? .35f : 2e-3f;
            s[0] = a; s[1] = a * .5f; s[2] = 0; s[3] = -a * .25f; zi = 0;
        }
        semis = pitchNow(); idle = false;
    }
    void noteOff(int n) {
        removeHeld(n);
        if (!nHeld && !sustain) gate = false;            // wie im Original kein Rücksprung auf eine noch gehaltene Note
    }
    void removeHeld(int n) { int j = 0; for (int i = 0; i < nHeld; ++i) if (held[i] != n) held[j++] = held[i]; nHeld = j; }
    int set(int i, float v) { p[i] = clampParam(i, v); return i; }
    int lsb(int i, int v) { return set(i, float((int(p[i]) & 254) | (v >> 6 & 1))); }
    // Zuordnung wie in der Firmware
    int cc(int c, int v) {
        switch (c) {
        case 1:  mod = v; return -1;
        case 2:  return set(pCutoff, float(v * 2 | (int(p[pCutoff]) & 1)));
        case 34: return lsb(pCutoff, v);
        case 7:  return set(pVolume, v * 2.f);
        case 16: return set(pLfoRate, (207 - (std::min(0xC4, (127 - v) * 2) + 9)) / 2.f);
        case 17: return set(pReso, v * 2.f);
        case 18: return set(pEnvMod, float(v * 2 | (int(p[pEnvMod]) & 1)));
        case 50: return lsb(pEnvMod, v);
        case 19: return set(pDecay, v * 2.f);
        case 20: return set(pDist, v * 2.f);
        case 21: return set(pAmpTime, v * 2.f);
        case 22: return set(pWave, float(std::min(v, 99)));
        case 23: return set(pWave, float(100 + std::min(v, 99)));
        case 64: sustain = v >= 64; if (!sustain && !nHeld) gate = false; return -1;
        case 68: return set(pAmpMode, v >= 64 ? 1.f : 0.f);
        case 120: gate = false; nHeld = 0; env2 = 0; att2 = false; return -1;
        case 121: mod = touch = 0; bend14 = 8192; sustain = false; if (!nHeld) gate = false; return -1;
        case 123: nHeld = 0; gate = false; return -1;
        }
        return -1;
    }
};
