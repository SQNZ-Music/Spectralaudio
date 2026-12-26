#include "DistrhoUI.hpp"
#include "Common.hpp"
#include "Fonts.hpp"
#include <cstdio>
START_NAMESPACE_DISTRHO

static const Color cPanel(208, 215, 212), cPanelLo(188, 197, 193), cInk(20, 32, 30), cSoft(66, 82, 78), cGlass(14, 29, 28),
                   cGrid(255, 255, 255, 0.063f), cMint(134, 240, 205), cHot(232, 74, 27), cWhite(240, 246, 243);

class KaskadeUI : public UI {
    struct Knob { int id; float x, y, r; };
    struct Seg { int id; float x, y, w; };
    static constexpr float W = 1040, H = 470;
    std::vector<Knob> knobs = {
        {pCutoff, 412, 292, 31}, {pReso, 500, 292, 25}, {pEnvMod, 584, 292, 25}, {pDecay, 668, 292, 25},
        {pDist, 780, 292, 31}, {pAmpTime, 876, 292, 25}, {pVolume, 966, 292, 25},
        {pTune, 50, 418, 14}, {pGlide, 104, 418, 14}, {pBend, 158, 418, 14}, {pExtIn, 212, 418, 14},
        {pLfoRate, 284, 418, 14}, {pLfoDepth, 338, 418, 14}};
    std::vector<Seg> segs = {{pOscMode, 24, 306, 132}, {pAmpMode, 811, 356, 130}, {pVelTarget, 480, 410, 268}, {pLfoSync, 384, 410, 64},
                             {pKeyfollow, 790, 410, 88}, {pRetrigger, 910, 410, 88}};
    float v[kParamCount]; BankPtr bank = defaultBank(); Sounds sounds = storedSounds(); std::vector<Preset> presets; int preset = 0; bool table = false, plist = false; int hoverP = -1; bool edited = false;
    int drag = -1, hover = -1, hoverCell = -1; double lastY = 0; float dragN = 0; std::string msg; int msgT = 0; FontId fR, fB; float S = 1;

public:
    KaskadeUI() : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT) {
        for (int i = 0; i < kParamCount; ++i) v[i] = kParams[i].def;
        listPresets();
        fR = createFontFromMemory("r", kFontRegular, sizeof kFontRegular, false);
        fB = createFontFromMemory("b", kFontSemiBold, sizeof kFontSemiBold, false);
        const double sf = getScaleFactor();
        if (sf > 1.01) setSize(uint(W * sf), uint(H * sf));
        setGeometryConstraints(uint(W * .7), uint(H * .7), true);
    }
protected:
    void parameterChanged(uint32_t i, float x) override { if (i < kParamCount) { v[i] = x; repaint(); } }
    void stateChanged(const char* k, const char* s) override {
        if (!std::strcmp(k, "rom")) { if (*s) { bank = bankFromHex(s); if (!bank) bank = factoryBank(); } }
        else { preset = std::min(int(presets.size()) - 1, std::max(0, std::atoi(s))); edited = true; }
        repaint();
    }
    void uiIdle() override { if (msgT > 0 && --msgT == 0) { msg.clear(); repaint(); } }

    // ---- Zeichnen ----------------------------------------------------------------------------
    void txt(float x, float y, const std::string& s, float size, const Color& c, int al = ALIGN_CENTER | ALIGN_MIDDLE, bool bold = false) {
        fontFaceId(bold ? fB : fR); fontSize(size); textAlign(al); fillColor(c); text(x, y, s.c_str(), nullptr);
    }
    void box(float x, float y, float w, float h, float r, const Color& c) { beginPath(); roundedRect(x, y, w, h, r); fillColor(c); fill(); }
    void glass(float x, float y, float w, float h) {
        box(x, y, w, h + 1, 5, Color(255, 255, 255, 0.471f)); box(x, y, w, h, 5, cGlass);
    }
    std::string val(int i) const {
        char b[32]; const float x = v[i]; const ParamDef& d = kParams[i];
        const float t = i == pDecay ? decayT(x) : ampT(x), hz = cutoffHz(x);
        if (i == pCutoff) hz < 1000 ? std::snprintf(b, 32, "%.0f Hz", hz) : std::snprintf(b, 32, "%.2f kHz", hz / 1000);
        else if (i == pDecay || i == pAmpTime) t < 1 ? std::snprintf(b, 32, "%.0f ms", t * 1000) : std::snprintf(b, 32, "%.1f s", t);
        else if (i == pBend || i == pLfoDepth) std::snprintf(b, 32, "%d HT", kSemis[int(x)]);
        else if (i == pGlide) x < .001f ? std::snprintf(b, 32, "aus") : std::snprintf(b, 32, "%.0f ms", x * 1000);
        else if (i == pLfoRate) std::snprintf(b, 32, "%.1f Hz", 1 / (4 * lfoSpan(x) * kLoop));
        else if (d.flags & fInt) std::snprintf(b, 32, "%.0f %s", x, d.unit);
        else if (i == pTune) std::snprintf(b, 32, "%+.0f ct", x);
        else if (i == pEnvMod) std::snprintf(b, 32, "%+.0f", x - 128);
        else if (i == pExtIn) std::snprintf(b, 32, "%.0f %%", x * 100);
        else std::snprintf(b, 32, "%.0f", x);
        return b;
    }
    void drawKnob(const Knob& k) {
        const float n = toNorm(k.id, v[k.id]), a0 = 2.356f, sw = 4.712f, a = a0 + sw * n;
        const bool bip = k.id == pEnvMod || k.id == pTune, small = k.r < 20, act = drag == k.id || hover == k.id;
        lineCap(BUTT); beginPath(); arc(k.x, k.y, k.r + 5, a0, a0 + sw, CW); strokeColor(cPanelLo); strokeWidth(3); stroke();
        const float b = bip ? a0 + sw * .5f : a0;
        if (std::fabs(a - b) > .01f) { beginPath(); arc(k.x, k.y, k.r + 5, std::min(a, b), std::max(a, b), CW); strokeColor(cHot); strokeWidth(3); stroke(); }
        beginPath(); circle(k.x, k.y + 2, k.r); fillColor(Color(20, 32, 30, 0.235f)); fill();
        beginPath(); circle(k.x, k.y, k.r); fillPaint(linearGradient(k.x, k.y - k.r, k.x, k.y + k.r, Color(52, 68, 65), Color(24, 37, 35))); fill();
        beginPath(); circle(k.x, k.y, k.r * .78f); fillColor(Color(33, 48, 45)); fill();
        beginPath(); moveTo(k.x + std::cos(a) * k.r * .38f, k.y + std::sin(a) * k.r * .38f); lineTo(k.x + std::cos(a) * k.r * .93f, k.y + std::sin(a) * k.r * .93f);
        lineCap(ROUND); strokeColor(cWhite); strokeWidth(small ? 2 : 3); stroke();
        const char* nm = k.id == pLfoRate ? "LFO Rate" : k.id == pLfoDepth ? "LFO Depth" : k.id == pBend ? "Bend" : k.id == pAmpTime ? (v[pAmpMode] > .5f ? "Decay" : "Release") : kParams[k.id].name;
        txt(k.x, small ? k.y + k.r + 16 : 343, act ? val(k.id) : nm, small ? 12.5f : 15, act ? cHot.withAlpha(1.f) : cInk, ALIGN_CENTER | ALIGN_MIDDLE, act || !small);
    }
    void drawSeg(const Seg& s) {
        const ParamDef& d = kParams[s.id]; int n = 0; while (n < 6 && d.names[n]) ++n;
        const float h = 24, w = s.w / n; box(s.x, s.y, s.w, h, 4, cPanelLo);
        for (int i = 0; i < n; ++i) { const bool on = int(v[s.id]) == i; if (on) box(s.x + i * w, s.y, w, h, 4, cInk); txt(s.x + (i + .5f) * w, s.y + 12.5f, d.names[i], 12.5f, on ? cWhite : cSoft, ALIGN_CENTER | ALIGN_MIDDLE, on); }
    }
    void arrow(float x, float y, bool right) { const float d = right ? 1.f : -1.f; beginPath(); moveTo(x - 3 * d, y - 6); lineTo(x + 3 * d, y); lineTo(x - 3 * d, y + 6); lineCap(ROUND); strokeColor(cInk); strokeWidth(2); stroke(); }
    void wavePath(int w, float x, float y, float ww, float hh, bool steps) {
        const float* s = &bank->step[size_t(w) * 256]; float pk = 1e-6f; for (int i = 0; i < 256; ++i) pk = std::max(pk, std::fabs(s[i]));
        const int inc = steps ? 1 : 4;
        beginPath();
        for (int i = 0; i < 256; i += inc) { const float X = x + ww * i / 256, Y = y + hh * .5f - s[i] / pk * hh * .5f; if (!i) moveTo(X, Y); else lineTo(X, Y); if (steps) lineTo(x + ww * (i + 1) / 256, Y); }
    }
    int wave() const { return std::min(int(v[pWave]), bank->count - 1); }
    std::string waveName(int w) const { char b[80]; std::snprintf(b, 80, "%02d  %s", w, bank->names[size_t(w)].c_str()); return b; }

    void onNanoDisplay() override {
        S = getWidth() / W; scale(S, S);
        beginPath(); rect(0, 0, W, getHeight() / S + 1); fillPaint(linearGradient(0, 0, 0, H, Color(219, 225, 222), cPanel)); fill();
        // Kopfzeile
        txt(24, 34, "Kaskade", 27, cInk, ALIGN_LEFT | ALIGN_MIDDLE, true);
        box(368, 18, 344, 32, 4, cPanelLo); arrow(386, 34, false); arrow(694, 34, true);
        txt(540, 35, presets[size_t(preset)].name + (edited ? " *" : ""), 16, cInk, ALIGN_CENTER | ALIGN_MIDDLE, true);
        if (!msg.empty()) txt(1016, 35, msg, 14, cHot, ALIGN_RIGHT | ALIGN_MIDDLE, true);
        // Anzeigen
        glass(24, 66, 320, 180); glass(368, 66, 344, 180); glass(736, 66, 280, 180);
        strokeWidth(1); strokeColor(cGrid);
        for (int i = 1; i < 4; ++i) { beginPath(); moveTo(24, 66 + i * 45.f); lineTo(344, 66 + i * 45.f); stroke(); }
        lineCap(BUTT); wavePath(wave(), 36, 82, 296, 148, v[pOscMode] < .5f); lineJoin(ROUND); strokeColor(cMint); strokeWidth(1.8f); stroke();
        drawFilter(); drawEnv();
        // Wellenwahl
        box(24, 260, 320, 32, 4, cPanelLo); arrow(42, 276, false); arrow(326, 276, true);
        txt(184, 277, waveName(wave()), 16, cInk, ALIGN_CENTER | ALIGN_MIDDLE, true);
        box(172, 306, bank->custom ? 128 : 172, 24, 4, cInk); txt(172 + (bank->custom ? 64 : 86), 318.5f, bank->custom ? "ROM geladen" : "Originaldaten laden", 12.5f, cWhite, ALIGN_CENTER | ALIGN_MIDDLE, true);
        if (bank->custom) { box(306, 306, 38, 24, 4, cPanelLo); txt(325, 318.5f, "×", 18, cInk, ALIGN_CENTER | ALIGN_MIDDLE, true); }
        beginPath(); rect(24, 390, 992, 1); fillColor(cPanelLo); fill();
        for (const Knob& k : knobs) drawKnob(k);
        for (const Seg& s : segs) drawSeg(s);
        txt(480, 446, "Velocity steuert", 12.5f, cInk, ALIGN_LEFT | ALIGN_MIDDLE); txt(416, 446, "LFO Sync 1/8", 12.5f, cInk);
        txt(834, 446, "Keyfollow", 12.5f, cInk); txt(954, 446, "Retrigger", 12.5f, cInk);
        if (table) drawTable();
        if (plist) drawPresets();
    }
    float effHz(float env) const { const float c = v[pCutoff] + envCode(v[pEnvMod], env); return cutoffHz(c + cutoffShift(c, v[pReso])); }
    void drawFilter() {
        const float x = 368, y = 66, w = 344, h = 180;
        for (float f : {100.f, 1000.f, 10000.f}) { const float X = x + w * std::log(f / 20) / std::log(1000.f); beginPath(); moveTo(X, y); lineTo(X, y + h); strokeColor(cGrid); strokeWidth(1); stroke(); }
        auto curve = [&](float fc, bool fillIt) {
            const float k = std::min(resoK(v[pReso]), 3.92f); beginPath();
            for (int i = 0; i <= 172; ++i) {
                const float f = 20 * std::pow(1000.f, i / 172.f), u = f / fc; const float re0 = 1 - u * u, im0 = 2 * u; const float re = re0 * re0 - im0 * im0 + k, im = 2 * re0 * im0;
                const float db = 20 * std::log10(1.f / std::sqrt(re * re + im * im) + 1e-9f);
                const float X = x + 2 * i, Y = std::min(y + h, std::max(y + 5, y + 78 - db * 2.1f)); if (!i) moveTo(X, Y); else lineTo(X, Y);
            }
            if (fillIt) { lineTo(x + w, y + h); lineTo(x, y + h); closePath(); fillPaint(linearGradient(x, y, x, y + h, Color(134, 240, 205, 0.235f), Color(134, 240, 205, 0.024f))); fill(); }
        };
        save(); scissor(x, y, w, h);
        if (std::fabs(v[pEnvMod] - 128) > 1) { curve(std::min(22000.f, std::max(12.f, effHz(1.f))), false); strokeColor(cHot); strokeWidth(1.4f); stroke(); }
        { const float rest = effHz(0.f); curve(rest, true); curve(rest, false); } strokeColor(cMint); strokeWidth(2); stroke(); restore();
        for (float f : {100.f, 1000.f, 10000.f}) txt(x + w * std::log(f / 20) / std::log(1000.f) + 5, y + h - 10, f < 1000 ? "100" : f < 10000 ? "1k" : "10k", 11, cWhite, ALIGN_LEFT | ALIGN_MIDDLE);
    }
    void drawEnv() {
        const float x = 748, y = 82, w = 256, h = 148;
        for (float t : {.1f, .5f, 1.f, 2.f}) { const float X = x + w * std::sqrt(t / 3); beginPath(); moveTo(X, 66); lineTo(X, 246); strokeColor(cGrid); strokeWidth(1); stroke(); char b[24]; std::snprintf(b, 24, "%g s", t); txt(X + 4, 236, b, 11, cWhite, ALIGN_LEFT | ALIGN_MIDDLE); }
        for (int e = 0; e < 2; ++e) {
            const float T = e ? ampT(v[pAmpTime]) : decayT(v[pDecay]); beginPath(); moveTo(x, y + h);
            for (int i = 0; i <= 128; ++i) { const float q = i / 128.f, t = 3 * q * q, u = std::max(0.f, 1 - t / T), k = 1 - kEnvKnee; lineTo(x + w * q, y + h - h * (e ? ampCurve(u) : t / T < k ? u : kEnvKnee * std::exp(-(t / T - k) / kEnvKnee))); }
            strokeColor(e ? cMint : cHot); strokeWidth(e ? 2 : 1.4f); stroke();
        }
        txt(1004, 82, "Lautstärke", 12, cMint, ALIGN_RIGHT | ALIGN_MIDDLE); txt(1004, 98, "Filter", 12, cHot, ALIGN_RIGHT | ALIGN_MIDDLE);
    }
    void cellRect(int i, float& x, float& y, float& w, float& h) const { const int cols = bank->count > 100 ? 20 : 10, rows = std::max(1, (bank->count + cols - 1) / cols); w = 992.f / cols; h = 354.f / std::max(rows, 5); x = 24 + (i % cols) * w; y = 66 + (i / cols) * h; }
    int cellAt(float mx, float my) const { for (int i = 0; i < bank->count; ++i) { float x, y, w, h; cellRect(i, x, y, w, h); if (mx >= x && mx < x + w && my >= y && my < y + h) return i; } return -1; }
    void drawTable() {
        box(12, 54, 1016, 408, 6, cGlass);
        for (int i = 0; i < bank->count; ++i) {
            float x, y, w, h; cellRect(i, x, y, w, h); const bool on = i == wave(), hv = i == hoverCell;
            box(x + 2, y + 2, w - 4, h - 4, 3, on ? cHot : hv ? Color(134, 240, 205, 0.196f) : Color(255, 255, 255, 0.047f));
            lineCap(BUTT); wavePath(i, x + 8, y + 8, w - 16, h - 16, false); strokeColor(on ? cWhite : cMint); strokeWidth(1.2f); stroke();
        }
        txt(520, 442, waveName(hoverCell >= 0 ? hoverCell : wave()), 16, cWhite, ALIGN_CENTER | ALIGN_MIDDLE, true);
    }

    int pCols() const { return presets.size() > 40 ? 8 : 4; }
    int presetAt(float mx, float my) const { const int c = pCols(); if (!in(mx, my, 24, 66, 992, 384)) return -1; const int i = int((my - 66) / 25.6f) * c + int((mx - 24) / (992.f / c)); return i < int(presets.size()) ? i : -1; }
    void drawPresets() {
        box(12, 54, 1016, 408, 6, cGlass); const int c = pCols(); const float w = 992.f / c;
        for (int i = 0; i < int(presets.size()); ++i) { const float x = 24 + (i % c) * w, y = 66 + (i / c) * 25.6f; const bool on = i == preset;
            if (on || i == hoverP) box(x + 1, y + 1, w - 2, 23, 3, on ? cHot : Color(134, 240, 205, 0.2f));
            txt(x + 9, y + 13, presets[size_t(i)].name, 13.5f, on ? cWhite : cMint, ALIGN_LEFT | ALIGN_MIDDLE, on); }
    }

    // ---- Bedienung ---------------------------------------------------------------------------
    static bool in(float x, float y, float a, float b, float w, float h) { return x >= a && x < a + w && y >= b && y < b + h; }
    void put(int i, float x) { x = clampParam(i, x); if (x == v[i]) return; v[i] = x; setParameterValue(uint32_t(i), x); edited = true; repaint(); }
    void click(int i, float x) { editParameter(uint32_t(i), true); put(i, x); editParameter(uint32_t(i), false); }
    int knobAt(float x, float y) const { for (const Knob& k : knobs) if (std::hypot(x - k.x, y - k.y) < k.r + 9) return k.id; return -1; }
    void listPresets() { presets = ownPresets(); for (int i = 0; i < 99; ++i) if (sounds.have[i]) presets.push_back(sounds.preset(i)); preset = std::min(preset, int(presets.size()) - 1); }
    void loadPreset(int n) {
        const int c = int(presets.size()); preset = (n + c) % c; const Preset& q = presets[size_t(preset)];
        for (int i = 0; i < 9; ++i) if (i != pVolume) click(i, q.v[i]);      // Volume bleibt, wie es eingestellt ist
        if (q.setup) { click(pVelTarget, q.vel); click(pKeyfollow, q.key); click(pRetrigger, q.retr); click(pLfoRate, q.lfoRate); click(pLfoDepth, q.lfoDepth); click(pLfoSync, q.sync); }
        click(pOscMode, q.osc);
        edited = false; char b[8]; std::snprintf(b, 8, "%d", preset); setState("preset", b); repaint();
    }
    void stepWave(int d) { click(pWave, float((wave() + d + bank->count) % bank->count)); }
    void say(const std::string& s) { msg = s; msgT = 200; repaint(); }

    bool onMouse(const MouseEvent& ev) override {
        const float x = float(ev.pos.getX()) / S, y = float(ev.pos.getY()) / S;
        if (ev.button != 1) return false;
        if (!ev.press) { if (drag >= 0) { editParameter(uint32_t(drag), false); drag = -1; repaint(); return true; } return false; }
        if (plist) { const int c = presetAt(x, y); if (c >= 0) loadPreset(c); plist = false; hoverP = -1; repaint(); return true; }
        if (table) { const int c = cellAt(x, y); if (c >= 0) click(pWave, float(c)); table = false; hoverCell = -1; repaint(); return true; }
        const int k = knobAt(x, y);
        if (k >= 0) {
            static uint32_t lastT = 0; static int lastK = -1; const bool dbl = lastK == k && ev.time - lastT < 350; lastT = ev.time; lastK = k;
            if (dbl) { click(k, kParams[k].def); return true; }
            drag = k; lastY = ev.pos.getY(); dragN = toNorm(k, v[k]); editParameter(uint32_t(k), true); repaint(); return true;
        }
        for (const Seg& s : segs) if (in(x, y, s.x, s.y, s.w, 24)) { int n = 0; while (n < 4 && kParams[s.id].names[n]) ++n; click(s.id, float(int((x - s.x) / s.w * n))); return true; }
        if (in(x, y, 368, 18, 344, 32)) { if (x < 408) loadPreset(preset - 1); else if (x > 672) loadPreset(preset + 1); else { plist = true; repaint(); } return true; }
        if (in(x, y, 24, 66, 320, 180)) { table = true; repaint(); return true; }
        if (in(x, y, 24, 260, 320, 32)) { if (x < 64) stepWave(-1); else if (x > 304) stepWave(1); else { table = true; repaint(); } return true; }
        if (bank->custom && in(x, y, 306, 306, 38, 24)) { bank = factoryBank(); setState("rom", "factory"); storeBank(nullptr); say("Werkswellen aktiv"); return true; }
        if (in(x, y, 172, 306, 172, 24)) { FileBrowserOptions o; o.title = "Firmware (.hex), Sounds (.syx) oder Wellen (.bin, .wav) laden"; openFileBrowser(o); return true; }
        return false;
    }
    bool onMotion(const MotionEvent& ev) override {
        const float x = float(ev.pos.getX()) / S, y = float(ev.pos.getY()) / S;
        if (drag >= 0) { const float sp = (ev.mod & kModifierShift) ? 1500.f : 220.f; dragN = std::min(1.f, std::max(0.f, dragN + float(lastY - ev.pos.getY()) / S / sp)); lastY = ev.pos.getY(); put(drag, fromNorm(drag, dragN)); return true; }
        if (plist) { const int c = presetAt(x, y); if (c != hoverP) { hoverP = c; repaint(); } return true; }
        if (table) { const int c = cellAt(x, y); if (c != hoverCell) { hoverCell = c; repaint(); } return true; }
        const int h = knobAt(x, y); if (h != hover) { hover = h; repaint(); }
        return false;
    }
    bool onScroll(const ScrollEvent& ev) override {
        const float x = float(ev.pos.getX()) / S, y = float(ev.pos.getY()) / S, d = float(ev.delta.getY()); if (d == 0) return false;
        if (table || plist) return true;
        const int k = knobAt(x, y);
        if (k >= 0) { const ParamDef& q = kParams[k]; click(k, (q.flags & fInt) ? v[k] + (d > 0 ? 1 : -1) : fromNorm(k, toNorm(k, v[k]) + d * ((ev.mod & kModifierShift) ? .003f : .02f))); return true; }
        if (in(x, y, 24, 66, 320, 226)) { stepWave(d > 0 ? 1 : -1); return true; }
        return false;
    }
    void uiFileBrowserSelected(const char* f) override {
        if (!f) return;
        std::string err;
        if (loadSounds(sounds, f, err)) { storeSounds(sounds); listPresets(); say(err); return; }
        BankPtr b = loadBankFile(f, err);
        if (!b) { say(err); return; }
        bank = b; setState("rom", bankToHex(*b).c_str()); storeBank(b.get()); say(std::to_string(b->count) + " Wellen geladen");
    }
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KaskadeUI)
};
UI* createUI() { return new KaskadeUI(); }
END_NAMESPACE_DISTRHO
