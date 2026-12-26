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
// Ab hier: gemessen an einem echten Gerät (Aufnahmen der Dateien aus tools/).
inline float lerpTab(const float* x, const float* y, int n, float v) {
    if (v <= x[0]) return y[0];
    for (int i = 1; i < n; ++i) if (v <= x[i]) return y[i - 1] + (y[i] - y[i - 1]) * (v - x[i - 1]) / (x[i] - x[i - 1]);
    return y[n - 1];
}
inline float cutoffHz(float c) {                                 // Frequenz der Eigenschwingung alle 8 Stufen
    static const float t[33] = {41, 41.2f, 43.2f, 48.7f, 58.5f, 72.1f, 88.3f, 109.3f, 136.4f, 170.8f, 214.5f, 269.1f, 339.1f, 426.6f, 537.4f, 675.3f, 852.5f,
        1070, 1341.5f, 1678, 2101, 2614, 3250, 4029, 4989, 6139, 7523, 9157, 11100, 13328, 15896, 18771, 21900};
    const float x = std::min(255.9f, std::max(0.f, c)) / 8.f; const int i = std::min(31, int(x));
    return 1.02f * t[i] * std::pow(t[i + 1] / t[i], x - float(i));      // 2 %: das Modell schwingt etwas unter seiner Eckfrequenz
}
inline float resoK(float c) {                                    // Rückkopplung; ab rund 206 schwingt das Filter selbst
    static const float x[] = {14, 48, 64, 96, 128, 160, 192, 206, 224, 254}, y[] = {0, .05f, .5f, 1.1f, 1.8f, 2.5f, 3.4f, 4.f, 4.2f, 4.4f};
    return lerpTab(x, y, 10, c);
}
inline float cutoffShift(float code, float reso) {                    // bei wenig Resonanz schließt das Filter zusätzlich
    static const float x[] = {14, 32, 48, 64, 96, 128, 160}, y[] = {-32, -28, -18, -14, -5, -2.5f, 0};
    return lerpTab(x, y, 7, reso) * std::min(1.15f, std::max(0.f, code) / 115.f);
}
inline float resoDrive(float c) {                                // Pegel in den Verzerrer, gleicht den Bassverlust teilweise aus
    static const float x[] = {14, 48, 64, 96, 128, 160, 192, 224, 254}, y[] = {1, .8f, .82f, .92f, 1.12f, 1.37f, 1.7f, 2.f, 2.1f};
    return lerpTab(x, y, 9, c);
}
// Env Mod verschiebt auch den Ruhepunkt: bei positiver Tiefe liegt er tiefer als der Cutoff-Regler
static constexpr float kEnvRest = .685f, kEnvPeak = .84f;
inline float envCode(float mod, float env) { return std::max(-116.f, mod - 128.f) * ((kEnvPeak + kEnvRest) * env - kEnvRest); }
// Entladestrom je Steuerwert der Firmware: unter 9 fließt fast nur noch Leckstrom
inline float current(float dac) { return 4.f * std::log1p(std::exp((dac - 9.f) / 4.f)); }
inline float decayT(float c) { return 2.76f / current(244.f - c); }          // bis null bei gleichbleibendem Tempo
inline float ampT(float c) { return 7.5f / current(247.f - c); }
static constexpr float kEnvKnee = .42f;                                       // darunter klingt die Filterhüllkurve exponentiell aus
inline float ampCurve(float u) {                                              // Lautstärke über der Restladung
    static const float x[] = {0, .1f, .183f, .283f, .38f, .53f, .667f, .777f, .86f, .903f, 1}, y[] = {0, .005f, .02f, .05f, .1f, .25f, .5f, .75f, .9f, .95f, 1};
    return lerpTab(x, y, 11, u);
}
// Verstärkung vor der tanh-Sättigung und Pegel dahinter
inline float distGain(float d) {
    static const float x[] = {0, 32, 64, 96, 128, 160, 192, 224, 255}, y[] = {1.96f, 2.1f, 2.5f, 2.9f, 3.35f, 3.75f, 4.25f, 4.8f, 5.25f};
    return lerpTab(x, y, 9, d);
}
inline float distLevel(float d) {
    static const float x[] = {0, 32, 64, 96, 128, 160, 192, 224, 255}, y[] = {1, 1.12f, 1.32f, 1.46f, 1.55f, 1.6f, 1.66f, 1.68f, 1.7f};
    return lerpTab(x, y, 9, d);
}
inline float volGain(float v) {
    static const float x[] = {0, 16, 32, 64, 96, 128, 160, 192, 224, 254}, y[] = {0, .008f, .0615f, .197f, .34f, .48f, .618f, .753f, .883f, 1};
    return lerpTab(x, y, 10, v);
}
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
