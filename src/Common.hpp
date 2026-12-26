// Kaskade – gemeinsame Definitionen für DSP und UI
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <memory>
#include <algorithm>

enum ParamId {
    pWave, pCutoff, pReso, pEnvMod, pDecay, pAmpTime, pAmpMode, pDist, pVolume,
    pVelTarget, pKeyfollow, pRetrigger, pBend, pLfoRate, pLfoDepth, pLfoSync,
    pOscMode, pTune, pGlide, pExtIn, kParamCount
};
enum { fInt = 2, fBool = 4 };

struct ParamDef {
    const char* name; const char* symbol; const char* unit;
    float min, max, def; int flags;
    const char* names[6];
};

// Die sieben Klangregler laufen wie im Gerät von 0 bis 255.
static const ParamDef kParams[kParamCount] = {
    {"Wave",         "wave",      "",    0, 199, 0,      fInt, {}},
    {"Cutoff",       "cutoff",    "",    0, 255, 140,    0, {}},
    {"Resonance",    "resonance", "",    0, 255, 98,     0, {}},
    {"Env Mod",      "envmod",    "",    0, 255, 180,    0, {}},
    {"Decay",        "decay",     "",    0, 255, 230,    0, {}},
    {"Release/Decay","amptime",   "",    0, 255, 215,    0, {}},
    {"Env 2 Mode",   "ampmode",   "",    0, 1, 0,        fInt, {"Release", "Decay"}},
    {"Distortion",   "distortion","",    0, 255, 40,     0, {}},
    {"Volume",       "volume",    "",    0, 255, 191,    0, {}},
    {"Velocity Target","veltarget","",   0, 3, 0,        fInt, {"Off", "Volume", "Cutoff", "Distortion"}},
    {"Keyfollow",    "keyfollow", "",    0, 1, 0,        fInt|fBool, {"Off", "On"}},
    {"Retrigger",    "retrigger", "",    0, 1, 0,        fInt|fBool, {"Off", "On"}},
    {"Bend Range",   "bend",      "st",  0, 5, 1,        fInt, {"1", "2", "3", "4", "6", "12"}},
    {"LFO Rate",     "lforate",   "",    1, 98, 70,      fInt, {}},
    {"LFO Depth",    "lfodepth",  "st",  0, 5, 0,        fInt, {"1", "2", "3", "4", "6", "12"}},
    {"LFO Sync",     "lfosync",   "",    0, 1, 0,        fInt|fBool, {"Off", "On"}},
    {"Engine",       "oscmode",   "",    0, 1, 0,        fInt, {"Original", "Clean"}},
    {"Tune",         "tune",      "ct", -100, 100, 0,    0, {}},
    {"Glide",        "glide",     "s",   0, 1, 0,        0, {}},
    {"Ext In",       "extin",     "",    0, 1, 0,        0, {}},
};

inline float clampParam(int i, float v) {
    const ParamDef& p = kParams[i];
    if (!(v == v)) v = p.def;
    v = std::min(p.max, std::max(p.min, v));
    return (p.flags & fInt) ? std::round(v) : v;
}
inline float toNorm(int i, float v) { const ParamDef& p = kParams[i]; return (v - p.min) / (p.max - p.min); }
inline float fromNorm(int i, float n) { const ParamDef& p = kParams[i]; return clampParam(i, p.min + std::min(1.f, std::max(0.f, n)) * (p.max - p.min)); }

// ---- Umrechnung der Reglerwerte, abgelesen aus der Firmware 1.14 ----------------------------
static const int kSemis[6] = {1, 2, 3, 4, 6, 12};
static constexpr double kLoop = 623.66e-6;                      // ein Durchlauf der Hauptschleife
// Ab hier: gemessen an einem echten Gerät (Aufnahme der Dateien aus tools/).
inline float cutoffHz(float c) {                                 // Eigenschwingung je 16 Stufen; unter 48 aus dem Pegel geschätzt
    static const float t[17] = {62, 64, 76, 96, 126, 201, 340, 540, 864, 1361, 2138, 3304, 5093, 7711, 11368, 16288, 22000};
    const float x = std::min(255.f, std::max(0.f, c)) / 16.f; const int i = std::min(15, int(x));
    return t[i] * std::pow(t[i + 1] / t[i], x - float(i));
}
// Rückkopplung der Kaskade je Resonanzwert (Firmware zieht 14 ab), an gemessene Spektren angepasst
inline float lerpTab(const float* x, const float* y, int n, float v) {
    if (v <= x[0]) return y[0];
    for (int i = 1; i < n; ++i) if (v <= x[i]) return y[i - 1] + (y[i] - y[i - 1]) * (v - x[i - 1]) / (x[i] - x[i - 1]);
    return y[n - 1];
}
inline float resoK(float c) {
    static const float x[] = {14, 32, 64, 96, 128, 160, 192, 224, 254}, y[] = {.08f, .1f, .5f, .9f, 1.55f, 2.2f, 2.8f, 3.5f, 4.25f};
    return lerpTab(x, y, 9, c);
}
// Mit der Resonanz steigt der Pegel in den Verzerrer und gleicht den Bassverlust teilweise aus
inline float resoDrive(float c) {
    static const float x[] = {128, 160, 192, 224}, y[] = {1.05f, 1.3f, 1.6f, 2};
    return c < 128.f ? 1.f + .05f * c / 128.f : lerpTab(x, y, 4, c);
}
// Bei wenig Resonanz schließt das Filter zusätzlich. Gemessen bei Cutoff 128 und 180; ganz offen verschwindet der Effekt.
inline float cutoffShift(float code, float reso) {
    static const float x[] = {32, 64, 96, 128, 160}, y[] = {1, .46f, .17f, .05f, 0};
    const float d = code <= 180.f ? .275f * std::max(0.f, code) : 49.5f * std::max(0.f, 255.f - code) / 75.f;
    return -d * lerpTab(x, y, 5, reso);
}
// Env Mod verschiebt auch den Ruhepunkt: bei positiver Tiefe liegt er tiefer als der Cutoff-Regler
static constexpr float kEnvRest = .65f, kEnvPeak = .92f;
inline float envCode(float mod, float env) { return (mod - 128.f) * ((kEnvPeak + kEnvRest) * env - kEnvRest); }
// Entladezeit bis null für den Steuerwert der Firmware; schnell gemessen, zwischen 0 und 55 interpoliert
inline float dischargeT(float dac, float leak) {
    if (dac >= 55.f) return 4.24f / (dac - 26.7f);
    return leak * std::pow(.15f / leak, std::max(0.f, dac) / 55.f);
}
inline float decayT(float c) { return dischargeT(244.f - c, 6.2f); }
inline float ampT(float c) { return dischargeT(247.f - c, 13.7f); }
// Sättigung vor dem VCA: tanh(Verstärkung * x + Versatz). Gemessen bei Distortion 200, der Rest ist geschätzt.
inline float distGain(float d) { return .7f + 3.5f * d / 200.f; }
inline int lfoSpan(float d) { return int(207 - 2 * d); }        // Zählumfang; volle Schwingung = 4 Umfänge

// ---------------------------------------------------------------------------------------------
// Wellenspeicher: 100 oder 200 Wellen zu je 256 Werten mit 8 Bit, wie im EPROM des Originals.

static constexpr int kWaveLen = 256;

struct WaveBank {
    int count = 0;
    bool custom = false;
    std::vector<int8_t> raw;                 // count * 256
    std::vector<std::string> names;
    // Treppensignal: Werte und laufendes Integral (gleichanteilfrei)
    std::vector<float> step, integ;          // count * 256 / count * 257
    // Bandbegrenzt: 8 Oktavstufen zu je 1024 Punkten (+1 zur Interpolation)
    static constexpr int kLevels = 8, kTab = 1024;
    std::vector<float> mip;

    const float* tab(int w, int lvl) const { return &mip[size_t(w * kLevels + lvl) * (kTab + 1)]; }
    void build();
};
using BankPtr = std::shared_ptr<const WaveBank>;

BankPtr factoryBank();
// Liest .bin/.rom (EPROM-Abbild) oder .wav; bei Fehler nullptr und Meldung.
BankPtr loadBankFile(const char* path, std::string& error);
BankPtr bankFromRaw(const int8_t* data, int waves);
std::string bankToHex(const WaveBank&);
BankPtr bankFromHex(const char* hex);

// ---------------------------------------------------------------------------------------------
struct Preset { std::string name; float v[9]; float vel, key, retr, lfoRate, lfoDepth, osc; bool setup; float sync; };
const std::vector<Preset>& ownPresets();

// Originalsounds des Besitzers: 29 aus der Firmware (.hex), 70 aus dem SysEx-Dump. Werden nur geladen, nie mitgeliefert.
struct Sounds {
    uint8_t prog[99][7]; bool have[99]; uint8_t setup[8]; bool haveSetup;
    Sounds() { std::memset(this, 0, sizeof *this); }
    int count() const { int n = 0; for (bool h : have) n += h; return n; }
    Preset preset(int i) const;
};
bool loadSounds(Sounds& s, const char* path, std::string& info);   // false: Datei ist weder .hex noch .syx
void storeSounds(const Sounds&);
Sounds storedSounds();
void storeBank(const WaveBank*);                                    // nullptr löscht
BankPtr defaultBank();                                              // zuletzt geladene Wellen, sonst Werkswellen
