// Kaskade – Wellenspeicher. Alle Werkswellen sind hier berechnet, nichts stammt aus dem Original-EPROM.
#include "Common.hpp"
#include <complex>
#include <cstdio>
#include <functional>
#include <cstdlib>
#ifndef _WIN32
#include <sys/stat.h>
#endif

static const double TAU = 6.283185307179586;

void WaveBank::build() {
    step.assign(size_t(count) * 256, 0.f);
    integ.assign(size_t(count) * 257, 0.f);
    mip.assign(size_t(count) * kLevels * (kTab + 1), 0.f);
    std::vector<float> c(kTab), s(kTab);
    for (int i = 0; i < kTab; ++i) { c[i] = float(std::cos(TAU * i / kTab)); s[i] = float(std::sin(TAU * i / kTab)); }

    for (int w = 0; w < count; ++w) {
        double mean = 0;
        for (int i = 0; i < 256; ++i) mean += raw[w * 256 + i];
        mean /= 256;
        float* st = &step[w * 256]; float* in = &integ[w * 257];
        double acc = 0;
        for (int i = 0; i < 256; ++i) {
            st[i] = float((raw[w * 256 + i] - mean) / 127.0);
            in[i] = float(acc); acc += st[i];
        }
        in[256] = 0.f;
        float a[128], b[128];
        for (int h = 1; h < 128; ++h) {
            float re = 0, im = 0;
            for (int i = 0; i < 256; ++i) { const int k = (h * i * 4) & (kTab - 1); re += st[i] * c[k]; im += st[i] * s[k]; }
            a[h] = re / 128.f; b[h] = im / 128.f;
        }
        // Stufe L enthält 127 >> L Harmonische; von oben nach unten aufsummiert
        float* prev = nullptr; int done = 0;
        for (int L = kLevels - 1; L >= 0; --L) {
            float* t = &mip[size_t(w * kLevels + L) * (kTab + 1)];
            if (prev) std::memcpy(t, prev, sizeof(float) * kTab);
            const int top = std::max(1, 127 >> L);
            for (int h = done + 1; h <= top; ++h)
                for (int i = 0; i < kTab; ++i) { const int k = (h * i) & (kTab - 1); t[i] += a[h] * c[k] + b[h] * s[k]; }
            done = std::max(done, top);
            t[kTab] = t[0]; prev = t;
        }
    }
}

// ---------------------------------------------------------------------------------------------
using Fn = std::function<double(double)>;

static void addWave(WaveBank& b, const std::string& name, const Fn& f) {
    double v[256], mean = 0, pk = 1e-9;
    for (int i = 0; i < 256; ++i) { v[i] = 0; for (int o = 0; o < 8; ++o) v[i] += f((i + (o + .5) / 8) / 256.0) / 8; mean += v[i] / 256; }
    for (double& x : v) { x -= mean; pk = std::max(pk, std::fabs(x)); }
    for (double x : v) b.raw.push_back(int8_t(std::lround(x / pk * 127)));
    b.names.push_back(name); ++b.count;
}
static std::string num(const char* s, int n) { return std::string(s) + " " + std::to_string(n); }
static double saw(double p) { p -= std::floor(p); return 1 - 2 * p; }
static double sq(double p) { p -= std::floor(p); return p < .5 ? 1 : -1; }

static BankPtr makeFactory() {
    auto b = std::make_shared<WaveBank>();
    addWave(*b, "Sägezahn", saw);
    addWave(*b, "Rechteck", sq);
    addWave(*b, "Puls 25 %", [](double p) { return p < .25 ? 1. : -1.; });
    addWave(*b, "Puls 12 %", [](double p) { return p < .125 ? 1. : -1.; });
    addWave(*b, "Puls 6 %", [](double p) { return p < .0625 ? 1. : -1.; });
    addWave(*b, "Sinus", [](double p) { return std::sin(TAU * p); });
    for (int h = 2; h <= 4; ++h) addWave(*b, std::to_string(h) + ". Harmonische", [h](double p) { return std::sin(TAU * p * h); });
    addWave(*b, "Dreieck", [](double p) { return 1 - 4 * std::fabs(p - .5); });
    addWave(*b, "Säge + Rechteck", [](double p) { return saw(p) + sq(p); });
    addWave(*b, "Säge + Oktave", [](double p) { return saw(p) + .8 * saw(2 * p); });
    for (int i = 0; i < 6; ++i) { double r = 1.35 + i * .62; addWave(*b, num("Sync Säge", i + 1), [r](double p) { return saw(p * r); }); }
    for (int i = 0; i < 4; ++i) { double r = 1.4 + i * .85; addWave(*b, num("Sync Rechteck", i + 1), [r](double p) { return sq(p * r); }); }
    for (int i = 0; i < 8; ++i) { int lo = 2 + i * 2 + (i > 4 ? (i - 4) * 4 : 0);
        addWave(*b, num("Hochpass", i + 1), [lo](double p) { double s = 0; for (int h = 1; h < 100; ++h) { double g = 1 / (1 + std::pow(double(lo) / h, 4)); s += g * std::sin(TAU * p * h) / h; } return s; }); }
    static const double dr[8][9] = {{8,8,8,0,0,0,0,0,0},{8,0,8,0,0,0,0,0,8},{8,8,8,8,8,8,8,8,8},{0,8,8,6,0,4,0,0,2},
                                    {8,0,0,8,0,0,0,8,0},{6,8,4,2,0,0,3,0,5},{0,8,0,0,8,0,0,0,0},{8,4,0,4,8,4,0,4,8}};
    static const int hm[9] = {1, 3, 2, 4, 6, 8, 10, 12, 16};
    for (int i = 0; i < 8; ++i) addWave(*b, num("Orgel", i + 1), [i](double p) { double s = 0; for (int k = 0; k < 9; ++k) s += dr[i][k] * std::sin(TAU * p * hm[k]); return s; });
    static const int bell[8][3] = {{1,7,11},{1,5,14},{2,9,13},{1,11,17},{3,7,19},{1,9,23},{2,11,27},{1,13,31}};
    for (int i = 0; i < 8; ++i) addWave(*b, num("Glocke", i + 1), [i](double p) { return std::sin(TAU * p * bell[i][0]) + .6 * std::sin(TAU * p * bell[i][1] + 1) + .45 * std::sin(TAU * p * bell[i][2] + 2); });
    static const double fm[12][3] = {{1,1,1.5},{1,1,3},{1,2,1.5},{1,2,3.5},{1,3,2},{1,3,4},{2,1,2.5},{2,1,5},{3,1,4},{1,5,2.5},{1,7,2},{4,1,7}};
    for (int i = 0; i < 12; ++i) addWave(*b, num("FM", i + 1), [i](double p) { return std::sin(TAU * p * fm[i][0] + fm[i][2] * std::sin(TAU * p * fm[i][1])); });
    static const int rm[8][2] = {{1,2},{2,3},{2,5},{3,5},{3,7},{4,9},{5,8},{5,13}};
    for (int i = 0; i < 8; ++i) addWave(*b, num("Ringmod", i + 1), [i](double p) { return sq(p * rm[i][0]) * (i & 1 ? saw(p * rm[i][1]) : std::sin(TAU * p * rm[i][1])); });
    static const char* vn[8] = {"Vokal A", "Vokal E", "Vokal I", "Vokal O", "Vokal U", "Vokal Ä", "Vokal Ö", "Vokal Ü"};
    static const double fo[8][3] = {{7,11,25},{4,20,25},{2.7,23,30},{4.5,8,25},{3,7,23},{6,17,25},{4.5,15,23},{2.7,17,22}};
    for (int i = 0; i < 8; ++i) addWave(*b, vn[i], [i](double p) { double s = 0; for (int h = 1; h < 60; ++h) { double g = .05; for (int k = 0; k < 3; ++k) { double d = (h - fo[i][k]) / (1.0 + .06 * fo[i][k]); g += std::exp(-d * d * .5) / (1 + .7 * k); } s += g * std::sin(TAU * p * h + h * h * .05) / std::sqrt(h); } return s; });
    for (int i = 0; i < 8; ++i) { double r = 2.5 + i * i * .32 + i; addWave(*b, num("Resonanz", i + 1), [r](double p) { return (1 - p) * std::cos(TAU * p * r) + .35 * saw(p); }); }
    for (int i = 0; i < 6; ++i) { double w = .04 + i * .035; addWave(*b, num("Clav", i + 1), [w](double p) { double s = 0; for (int h = 1; h < 70; ++h) s += std::sin(M_PI * h * w * 2) * std::cos(TAU * h * p) / std::pow(h, .75); return s; }); }
    for (int i = 0; i < 6; ++i) { int n = 6 + i * 5; uint32_t sd = 77 + i * 991; std::vector<double> st(n); for (double& x : st) { sd = sd * 1664525u + 1013904223u; x = double(sd >> 8) / 8388608. - 1; }
        addWave(*b, num("Digital", i + 1), [st, n](double p) { return st[int(p * n) % n]; }); }
    for (int i = 0; i < 6; ++i) { uint32_t sd = 4242 + i * 7; std::vector<double> ph(127); for (double& x : ph) { sd = sd * 1664525u + 1013904223u; x = double(sd >> 8) / 16777216. * TAU; }
        double t = 1.0 - i * .22; addWave(*b, num("Rausch", i + 1), [ph, t](double p) { double s = 0; for (int h = 1; h < 127; ++h) s += std::sin(TAU * p * h + ph[h]) * std::pow(h, -t); return s; }); }
    addWave(*b, "Stille", [](double) { return 0.; });
    // Reihenfolge nach den Gruppen der Wellenliste in der Anleitung, damit Originalsounds passende Ersatzwellen finden
    static const char* order[100] = {
        "Sägezahn","Rechteck","Puls 25 %","Puls 12 %","2. Harmonische","3. Harmonische","4. Harmonische","Dreieck","Säge + Rechteck","Sync Rechteck 1","Sync Säge 1","Hochpass 1",
        "Säge + Oktave","Sync Säge 2","Sync Säge 3","Sync Säge 4","Sync Säge 5","Sync Säge 6","Orgel 1","Orgel 2","Orgel 3","Orgel 4","FM 1","FM 2","FM 3","FM 4","FM 5","FM 6","FM 7","Glocke 1","Glocke 2",
        "FM 8","FM 9","FM 10","FM 11","FM 12","Ringmod 1","Ringmod 2","Ringmod 3","Ringmod 4","Ringmod 5","Ringmod 6","Ringmod 7","Ringmod 8","Vokal A","Vokal E","Vokal I","Vokal O","Vokal U","Vokal Ä","Vokal Ö","Vokal Ü","Clav 1","Clav 2","Clav 3","Clav 4",
        "Orgel 5","Orgel 6","Orgel 7","Orgel 8","Glocke 3","Glocke 4","Resonanz 1","Resonanz 2","Hochpass 2","Hochpass 3","Hochpass 4","Hochpass 5","Hochpass 6",
        "Resonanz 3","Resonanz 4","Resonanz 5","Resonanz 6","Resonanz 7","Resonanz 8","Glocke 5","Glocke 6","Glocke 7","Glocke 8","Sync Rechteck 2","Sync Rechteck 3","Sync Rechteck 4","Digital 1","Digital 2","Digital 3","Digital 4","Digital 5","Digital 6",
        "Rausch 1","Rausch 2","Rausch 3","Rausch 4","Rausch 5","Rausch 6","Clav 5","Clav 6","Hochpass 7","Hochpass 8","Sinus","Stille"};
    auto o = std::make_shared<WaveBank>(); o->count = 100;
    for (const char* n : order) { const size_t i = size_t(std::find(b->names.begin(), b->names.end(), n) - b->names.begin());
        if (i < b->names.size()) { o->names.push_back(n); o->raw.insert(o->raw.end(), b->raw.begin() + i * 256, b->raw.begin() + (i + 1) * 256); } }
    o->build();
    return o;
}
BankPtr factoryBank() { static const BankPtr b = makeFactory(); return b; }

// ---------------------------------------------------------------------------------------------
BankPtr bankFromRaw(const int8_t* d, int waves) {
    if (waves < 1) return nullptr;
    waves = std::min(waves, 200);
    auto b = std::make_shared<WaveBank>();
    b->custom = true; b->count = waves;
    b->raw.assign(d, d + size_t(waves) * 256);
    for (int i = 0; i < waves; ++i) b->names.push_back(num("ROM", i));
    b->build();
    return b;
}
std::string bankToHex(const WaveBank& b) {
    static const char* H = "0123456789abcdef";
    std::string s; s.reserve(b.raw.size() * 2);
    for (int8_t v : b.raw) { s += H[(uint8_t(v) >> 4)]; s += H[uint8_t(v) & 15]; }
    return s;
}
BankPtr bankFromHex(const char* h) {
    if (!h) return nullptr;
    const size_t n = std::strlen(h) / 2;
    if (n < 256 || n > 200 * 256 || n % 256) return nullptr;
    auto nib = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
    std::vector<int8_t> r(n);
    for (size_t i = 0; i < n; ++i) { int a = nib(h[2 * i]), b = nib(h[2 * i + 1]); if (a < 0 || b < 0) return nullptr; r[i] = int8_t(uint8_t(a << 4 | b)); }
    return bankFromRaw(r.data(), int(n / 256));
}

static uint32_t le(const uint8_t* p, int n) { uint32_t v = 0; for (int i = 0; i < n; ++i) v |= uint32_t(p[i]) << (8 * i); return v; }

#ifdef _WIN32
#include <windows.h>
static FILE* openFile(const char* p) {
    wchar_t w[4096];
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, p, -1, w, 4096) > 0) if (FILE* f = _wfopen(w, L"rb")) return f;
    return std::fopen(p, "rb");
}
#else
static FILE* openFile(const char* p) { return std::fopen(p, "rb"); }
#endif

BankPtr loadBankFile(const char* path, std::string& err) {
    FILE* f = openFile(path);
    if (!f) { err = "Datei lässt sich nicht öffnen"; return nullptr; }
    std::vector<uint8_t> d(4 * 1024 * 1024 + 1);
    d.resize(std::fread(d.data(), 1, d.size(), f)); std::fclose(f);
    if (d.size() > 4 * 1024 * 1024) { err = "Datei ist zu groß für einen Wellenspeicher"; return nullptr; }
    std::vector<int8_t> r;

    if (d.size() > 44 && !std::memcmp(&d[0], "RIFF", 4) && !std::memcmp(&d[8], "WAVE", 4)) {
        int fmt = 0, ch = 0, bits = 0;
        for (size_t p = 12; p + 8 <= d.size();) {
            const uint32_t n = le(&d[p + 4], 4); const size_t q = p + 8;
            if (!std::memcmp(&d[p], "fmt ", 4) && n >= 16 && q + n <= d.size()) {
                fmt = le(&d[q], 2); ch = le(&d[q + 2], 2); bits = le(&d[q + 14], 2);
                if (fmt == 0xFFFE && n >= 26) fmt = le(&d[q + 24], 2);
            } else if (!std::memcmp(&d[p], "data", 4) && ch > 0 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) {
                const size_t by = bits / 8, avail = std::min<size_t>(n, d.size() - q), fr = avail / (by * ch);
                if (fr < 256 || fr % 256) { err = "WAV-Länge muss ein Vielfaches von 256 Samples sein"; return nullptr; }
                std::vector<float> v(fr);
                for (size_t i = 0; i < fr; ++i) { const uint8_t* s = &d[q + i * by * ch]; const uint32_t u = le(s, int(by));
                    if (bits == 8) v[i] = (float(u) - 128) / 128;
                    else if (fmt == 3 && bits == 32) { std::memcpy(&v[i], &u, 4); if (!std::isfinite(v[i])) v[i] = 0; }
                    else v[i] = float(int32_t(u << (32 - bits))) / 2147483648.f; }
                for (size_t w = 0; w < fr; w += 256) { float pk = 1e-6f; for (int i = 0; i < 256; ++i) pk = std::max(pk, std::fabs(v[w + i]));
                    for (int i = 0; i < 256; ++i) r.push_back(int8_t(std::lround(v[w + i] / pk * 127))); }
                break;
            }
            p = q + size_t(n) + (n & 1);
        }
        if (r.empty()) { err = "WAV-Format wird nicht unterstützt"; return nullptr; }
    } else {
        // EPROM-Abbild: 256 Byte je Welle ab Adresse 0, 27C256 = 32 KB (100 Wellen belegt)
        size_t waves = d.size() / 256;
        if (d.size() % 256 || !waves) { err = "Abbild muss ein Vielfaches von 256 Byte groß sein"; return nullptr; }
        if (d.size() == 65536) { // zwei 27C256 hintereinander: je 100 Wellen
            std::vector<uint8_t> t(d.begin(), d.begin() + 25600); t.insert(t.end(), d.begin() + 32768, d.begin() + 32768 + 25600); d = t; waves = 200;
        } else if (d.size() == 32768) waves = 100;
        waves = std::min<size_t>(waves, 200);
        // Vorzeichenlos oder Zweierkomplement? Die richtige Lesart hat weniger Sprünge.
        double tu = 0, ts = 0;
        for (size_t i = 0; i + 1 < waves * 256; ++i) if ((i & 255) != 255) { tu += std::abs(int(d[i]) - int(d[i + 1])); ts += std::abs(int(int8_t(d[i])) - int(int8_t(d[i + 1]))); }
        for (size_t i = 0; i < waves * 256; ++i) r.push_back(tu <= ts ? int8_t(int(d[i]) - 128) : int8_t(d[i]));
    }
    return bankFromRaw(r.data(), int(r.size() / 256));
}

// ---------------------------------------------------------------------------------------------
const std::vector<Preset>& ownPresets() {
    //                    Wave Cut Res Env Dec Amp Mode Dist Vol   vel key retr rate depth engine
    static const std::vector<Preset> p = {
        {"Startklang", {0, 141, 98, 185, 237, 222, 0, 38, 191}, 0, 0, 0, 70, 0, 0, true},
        {"Säure 1", {0, 95, 220, 194, 233, 197, 0, 115, 178}, 0, 0, 0, 70, 0, 0, true},
        {"Säure Rechteck", {1, 87, 230, 199, 236, 197, 0, 158, 166}, 0, 0, 0, 70, 0, 0, true},
        {"Tiefbass", {7, 92, 62, 156, 230, 227, 0, 76, 217}, 0, 0, 1, 70, 0, 0, true},
        {"Knackbass", {8, 81, 122, 207, 216, 236, 1, 89, 204}, 0, 0, 1, 70, 0, 0, true},
        {"Kick", {98, 31, 254, 207, 202, 240, 1, 64, 230}, 0, 0, 1, 70, 0, 1, true},
        {"Zerrhammer", {15, 103, 158, 192, 234, 217, 0, 255, 153}, 0, 0, 1, 70, 0, 0, true},
        {"Sync Lead", {14, 180, 74, 153, 241, 235, 0, 64, 166}, 0, 1, 0, 70, 0, 0, true},
        {"FM Metall", {31, 131, 146, 189, 228, 232, 1, 102, 178}, 0, 0, 1, 70, 0, 0, true},
        {"Vokal Bass", {40, 157, 86, 151, 236, 217, 0, 76, 178}, 0, 0, 1, 70, 0, 0, true},
        {"Orgelstich", {20, 166, 50, 166, 232, 238, 1, 26, 178}, 1, 0, 1, 70, 0, 1, true},
        {"Glockenton", {60, 211, 38, 103, 240, 245, 1, 0, 166}, 1, 1, 1, 70, 0, 1, true},
        {"Rückwärtsfilter", {0, 197, 182, 58, 238, 232, 0, 89, 166}, 0, 0, 1, 70, 0, 0, true},
        {"Clavinetz", {54, 148, 110, 179, 226, 237, 1, 51, 191}, 2, 1, 1, 70, 0, 0, true},
        {"Digitalschmutz", {84, 119, 194, 192, 232, 222, 0, 178, 153}, 0, 0, 1, 70, 0, 0, true},
        {"Sirene", {1, 185, 134, 128, 239, 240, 0, 76, 153}, 0, 0, 0, 70, 5, 0, true},
        {"Pfeiffilter", {98, 136, 254, 128, 239, 242, 0, 26, 128}, 0, 1, 0, 70, 0, 1, true},
        {"Rauschschlag", {91, 141, 134, 198, 208, 222, 1, 76, 178}, 1, 0, 1, 70, 0, 0, true},
    };
    return p;
}

Preset Sounds::preset(int i) const {
    const uint8_t* q = prog[i]; Preset p{};
    char b[32]; std::snprintf(b, 32, "Syntrack %02d", i + 1); p.name = b;
    p.v[pWave] = float((q[0] & 127) + (q[0] & 128 ? 100 : 0)); p.v[pCutoff] = q[1]; p.v[pReso] = float(q[2] & 254); p.v[pEnvMod] = q[3]; p.v[pDecay] = q[4];
    p.v[pAmpTime] = q[6]; p.v[pAmpMode] = float(q[2] & 1); p.v[pDist] = q[5]; p.v[pVolume] = -1;      // Volume gehört nicht zum Programm
    p.setup = haveSetup;
    p.sync = float(setup[7] & 1); p.vel = setup[5] & 3; p.lfoRate = float(std::min(98, std::max(1, (207 - setup[4]) / 2))); p.key = float(setup[7] >> 1 & 1); p.retr = float(setup[7] >> 2 & 1);
    int d = 0; while (d < 5 && kSemis[d] * std::max<int>(1, setup[6]) < 12) ++d; p.lfoDepth = float(d);
    return p;
}

static std::string dataFile(const char* name) {
#ifdef _WIN32
    const wchar_t* a = _wgetenv(L"APPDATA"); if (!a) return {};
    char u[2048]; if (!WideCharToMultiByte(CP_UTF8, 0, a, -1, u, 2048, nullptr, nullptr)) return {};
    std::string d = std::string(u) + "\\Kaskade"; wchar_t w[2048]; MultiByteToWideChar(CP_UTF8, 0, d.c_str(), -1, w, 2048); CreateDirectoryW(w, nullptr);
    return d + "\\" + name;
#else
    const char* h = std::getenv("HOME"); if (!h) return {};
#ifdef __APPLE__
    const std::string d = std::string(h) + "/Library/Application Support/Kaskade";
#else
    mkdir((std::string(h) + "/.config").c_str(), 0755);
    const std::string d = std::string(h) + "/.config/Kaskade";
#endif
    mkdir(d.c_str(), 0755); return d + "/" + name;
#endif
}
static void writeFile(const std::string& p, const void* d, size_t n) {
    if (p.empty()) return;
#ifdef _WIN32
    wchar_t w[4096]; MultiByteToWideChar(CP_UTF8, 0, p.c_str(), -1, w, 4096); FILE* f = _wfopen(w, L"wb");
#else
    FILE* f = std::fopen(p.c_str(), "wb");
#endif
    if (f) { std::fwrite(d, 1, n, f); std::fclose(f); }
}
static std::vector<uint8_t> readFile(const char* p, size_t max) {
    std::vector<uint8_t> d; if (FILE* f = openFile(p)) { d.resize(max); d.resize(std::fread(d.data(), 1, max, f)); std::fclose(f); } return d;
}
void storeSounds(const Sounds& s) { writeFile(dataFile("sounds.bin"), &s, sizeof s); }
Sounds storedSounds() { Sounds s; const auto d = readFile(dataFile("sounds.bin").c_str(), sizeof s + 1); if (d.size() == sizeof s) { std::memcpy(s.prog, d.data(), sizeof s.prog); const uint8_t* q = d.data() + sizeof s.prog;
    for (int i = 0; i < 99; ++i) s.have[i] = q[i] != 0; std::memcpy(s.setup, q + 99, 8); s.haveSetup = q[107] != 0; } return s; }
void storeBank(const WaveBank* b) { writeFile(dataFile("waves.bin"), b ? b->raw.data() : nullptr, b ? b->raw.size() : 0); }
BankPtr defaultBank() { const auto d = readFile(dataFile("waves.bin").c_str(), 51201); if (d.size() >= 256 && d.size() % 256 == 0 && d.size() <= 51200) return bankFromRaw(reinterpret_cast<const int8_t*>(d.data()), int(d.size() / 256)); return factoryBank(); }

bool loadSounds(Sounds& s, const char* path, std::string& info) {
    const auto d = readFile(path, 1 << 20);
    if (d.size() > 11 && d[0] == ':') {                                  // Intel-HEX der Firmware
        std::vector<uint8_t> rom(65536, 0xFF); auto nib = [](uint8_t c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; };
        for (size_t p = 0; p < d.size(); ) {
            if (d[p] != ':') { ++p; continue; }
            ++p; std::vector<uint8_t> r; while (p + 1 < d.size() && nib(d[p]) >= 0 && nib(d[p + 1]) >= 0) { r.push_back(uint8_t(nib(d[p]) << 4 | nib(d[p + 1]))); p += 2; }
            uint8_t sum = 0; for (uint8_t x : r) sum += x;
            if (r.size() < 5 || size_t(r[0]) + 5 != r.size() || sum) { info = "HEX-Datei ist beschädigt"; return true; }
            if (r[3] == 0) for (int i = 0; i < r[0]; ++i) rom[(r[1] << 8 | r[2]) + i & 0xFFFF] = r[4 + i];
        }
        if (std::memcmp(&rom[0x86], "Syntrack", 8)) { info = "Keine Syntrack-Firmware"; return true; }
        for (int i = 0; i < 29; ++i) { std::memcpy(s.prog[i], &rom[0x1F00 + 7 * i], 7); s.have[i] = true; }
        info = "29 Werkssounds geladen"; return true;
    }
    if (d.size() > 8 && d[0] == 0xF0) {                                  // Speicherabbild: 512 Einzelnachrichten
        std::vector<int> ee(512, -1); int n = 0;
        for (size_t p = 0; p < d.size(); ) {
            if (d[p] != 0xF0) { ++p; continue; }
            size_t e = p + 1; while (e < d.size() && d[e] < 0x80) ++e;
            if (e < d.size() && d[e] == 0xF7 && e - p >= 7) {
                const bool id = (e - p == 7 && d[p + 1] == 0x70 && d[p + 2] == 1) || (e - p == 9 && d[p + 1] == 0 && d[p + 2] == 0x20 && d[p + 3] == 0x6A && d[p + 4] == 1);
                const uint8_t* v = &d[e - 4]; const int a = (v[0] << 7 | v[1]) - 1;
                if (id && a >= 0 && a < 512) { ee[size_t(a)] = (v[2] << 7 | v[3]) & 255; ++n; }
            }
            p = e;
        }
        if (!n) { info = "Kein Syntrack-SysEx"; return true; }
        int c = 0;
        for (int i = 29; i < 99; ++i) { const int a = i < 64 ? 9 + 7 * (i - 29) : 256 + 7 * (i - 64); bool ok = true; for (int k = 0; k < 7; ++k) ok &= ee[size_t(a + k)] >= 0;
            if (ok) { for (int k = 0; k < 7; ++k) s.prog[i][k] = uint8_t(ee[size_t(a + k)]); s.have[i] = true; ++c; } }
        bool su = true; for (int k = 0; k < 8; ++k) su &= ee[size_t(k)] >= 0;
        if (su) { for (int k = 0; k < 8; ++k) s.setup[k] = uint8_t(ee[size_t(k)]); s.haveSetup = true; }
        info = std::to_string(c) + " Sounds geladen"; return true;
    }
    return false;
}
