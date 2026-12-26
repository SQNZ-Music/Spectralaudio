/* SPDX-License-Identifier: GPL-3.0-only */
/* KASKADE: monophoner Wellenspeicher-Synth nach dem Bauprinzip des Spectral Audio Syntrack, für fm1-dock.
 * Dieselben Gesetze wie das VST-Plugin (../../src/Engine.hpp), Modus "Original", mit 2facher Überabtastung.
 * Einfache Genauigkeit ohne Bibliothek; läuft auch auf dem PC (../test/engine_vs_plugin.cpp). */
#ifndef KASKADE_ENGINE_H
#define KASKADE_ENGINE_H
#include <stdint.h>
#include "tables.h"

enum { P_WAVE, P_CUT, P_RES, P_ENV, P_DEC, P_DIST, P_REL, P_MODE, P_VOL, P_RATE, P_DEPTH, P_MOD, P_SYNC, P_VEL, P_KEYF,
       P_RETR, P_BEND, P_GLIDE, P_TUNE, P_N };
#define K_TAPS 24
#define K_EV 32u                                /* Notenereignisse von der Hauptschleife zum Audio-Interrupt */

typedef struct {
    volatile uint8_t p[P_N];
    volatile uint8_t wheel, touch;              /* Modulationsrad, Aftertouch: 0..127 */
    volatile int32_t bend14;
    const signed char *waves;                   /* 100 x 256 */
    float step[256], integ[256];                /* die aktuelle Welle, gleichanteilfrei, und ihr Integral */
    int32_t cur;
    volatile uint32_t evw; uint32_t evr;
    volatile uint16_t ev[K_EV];
    uint8_t held[16]; int32_t n_held; uint8_t sustain, gate, att1, att2, idle, note, vel;
    float phase, inc, pitch, target, semis, s[4], zi, env1, env2, dc_x, dc_y, hist[K_TAPS]; int32_t hp;
    float tick, cut, k, shift, drive, env, vol; float hw[7]; int32_t mux;
    int32_t lfo_cnt; uint8_t lfo_up, lfo_pos; volatile uint8_t lfo_reset; volatile uint32_t clk;
    uint32_t rng;
} kas_t;

static const uint8_t K_SEMIS[6] = {1, 2, 3, 4, 6, 12};
static inline float k_abs(float x) { return x < 0 ? -x : x; }
static inline float k_exp2(float x)              /* 2^x, -20 .. 20 */
{
    int32_t i = (int32_t)(x + 64.f) - 64; float f = (x - (float)i) * 64.f, r; int32_t j;
    if (f < 0) f = 0;
    j = (int32_t)f; if (j > 63) j = 63;
    r = T_EXP2[j] + (f - (float)j) * (T_EXP2[j + 1] - T_EXP2[j]);
    while (i > 0) { r *= 2.f; i--; }
    while (i < 0) { r *= .5f; i++; }
    return r;
}
static inline float k_tanh(float x)
{
    float a = k_abs(x) * 64.f, y; int32_t i;
    if (a >= 511.f) return x < 0 ? -1.f : 1.f;
    i = (int32_t)a; y = T_TANH[i] + (a - (float)i) * (T_TANH[i + 1] - T_TANH[i]);
    return x < 0 ? -y : y;
}
static inline float k_txx(float x)               /* tanh(x) / x */
{
    float a = x * x;
    if (a > 20.f) return 1.f / k_abs(x);
    return ((a + 105.f) * a + 945.f) / ((15.f * a + 420.f) * a + 945.f);
}
/* die Tonhöhe wie in der Firmware: ganzzahlige Teiler, dazwischen Zehntel eines Halbtons */
static float k_hz(float m)
{
    static const uint16_t D[78] = {3985,3761,3550,3351,3163,2985,2818,2659,2510,2369,2236,2111,1992,1880,1775,1675,1581,1492,1408,1329,1255,1184,1118,1055,996,940,887,837,790,746,704,664,627,592,558,527,996,940,887,837,790,746,704,664,627,592,558,527,497,469,443,418,394,372,351,332,313,295,279,263,248,234,221,208,197,186,175,165,156,147,139,131,124,117,110,104,98,92};
    int32_t t = (int32_t)(m * 10.f + .5f), n = t / 10, f = t - n * 10; float a, c, sc = n >= 67 ? 2.f : 1.f;
    if (n >= 31 && n < 108) { a = D[n - 31]; c = n == 66 ? a - 30.f : (float)D[n - 30]; }
    else { a = 195271.f * sc / (440.f * k_exp2(((float)n - 69.f) / 12.f)); c = a / 1.0594631f; }
    return 97600.f * sc / (a - (float)(int32_t)((a - c) * (float)f / 10.f));
}
static float k_pitch(const kas_t *e)
{
    int32_t wm = e->wheel | e->touch | e->p[P_MOD], bs = K_SEMIS[e->p[P_BEND]], ds = K_SEMIS[e->p[P_DEPTH]], R = 207 - 2 * e->p[P_RATE], q, l, b;
    b = (e->bend14 >> 7) * 2; b = b < 8 ? 8 : b > 0xF8 ? 0xF8 : b;
    q = R >> 4; if (q < 1) q = 1;
    q = (((12 * e->lfo_cnt >> 4) & 255) / q * 10) & 255;
    l = (q / (12 / ds)) * (wm >> 3) / 15;
    return (float)((int32_t)(e->pitch * 10.f + .5f) + b / (12 / bs) - 128 / (12 / bs) + (e->lfo_pos ? l : -l)) * .1f;
}
static void k_wave(kas_t *e, int32_t w)          /* eine Welle auspacken (im Audio-Interrupt: 256 Schritte) */
{
    const signed char *r; int32_t i, sum = 0; float mean, acc = 0;
    if (w > 99) w = 99;
    r = e->waves + w * 256;
    for (i = 0; i < 256; i++) sum += r[i];
    mean = (float)sum / 256.f;
    for (i = 0; i < 256; i++) { e->step[i] = ((float)r[i] - mean) / 127.f; e->integ[i] = acc; acc += e->step[i]; }
    e->cur = w;
}
static float k_target(const kas_t *e, int32_t i)
{
    static const uint8_t ID[7] = {P_CUT, P_RES, P_ENV, P_DEC, P_VOL, P_DIST, P_REL};
    int32_t x = e->p[ID[i]], vt = e->p[P_VEL], k;
    if ((i == 4 && vt == 1) || (i == 5 && vt == 3) || (i == 0 && vt == 2)) x = e->vel * 2;
    if (i == 0) {
        k = e->note > 35 ? e->note - 35 : 0;
        if (e->p[P_KEYF]) x += 2 * k + k / 4;
        if (x > 255) x = 255;
        if (e->note < 51 && x > 127 + 8 * k) x = 127 + 8 * k;      /* tiefe Noten: das Filter öffnet nicht ganz */
    }
    return (float)x;
}
static void kas_init(kas_t *e, const signed char *waves)
{
    uint8_t *b = (uint8_t *)e; uint32_t i;
    static const uint8_t DEF[P_N] = {0, 140, 98, 180, 230, 40, 215, 0, 191, 70, 1, 0, 0, 0, 0, 0, 1, 0, 100};
    for (i = 0; i < sizeof *e; i++) b[i] = 0;
    for (i = 0; i < P_N; i++) e->p[i] = DEF[i];
    e->waves = waves ? waves : T_WAVES; e->bend14 = 8192; e->idle = 1; e->pitch = e->target = 60.f; e->note = 60; e->vel = 100; e->lfo_up = 1; e->rng = 12345;
    k_wave(e, 0);
}
/* ---- Noten: aus der Hauptschleife in den Ring, im Audio-Interrupt heraus. 0x8000 = alles aus, 0x4000 = Haltepedal */
static void kas_event(kas_t *e, uint32_t x) { uint32_t w = e->evw; e->ev[w % K_EV] = (uint16_t)x; e->evw = w + 1u; }
static void kas_note(kas_t *e, uint32_t note, uint32_t vel) { kas_event(e, (note & 127u) << 7 | (vel & 127u)); }
static void kas_all_off(kas_t *e) { kas_event(e, 0x8000u); }
static void kas_pedal(kas_t *e, uint32_t on) { kas_event(e, 0x4000u | (on ? 1u : 0u)); }

static void k_do(kas_t *e, uint32_t x)
{
    int32_t i, j = 0, n = (int32_t)(x >> 7 & 127u), v = (int32_t)(x & 127u), legato;
    if (x & 0x8000u) { e->n_held = 0; e->sustain = 0; e->gate = 0; return; }
    if (x & 0x4000u) { e->sustain = (uint8_t)(x & 1u); if (!e->sustain && !e->n_held) e->gate = 0; return; }
    for (i = 0; i < e->n_held; i++) if (e->held[i] != n) e->held[j++] = e->held[i];
    e->n_held = j;
    if (!v) { if (!j && !e->sustain) e->gate = 0; return; }        /* kein Rücksprung auf eine gehaltene Note */
    if (j == 16) { for (i = 0; i < 15; i++) e->held[i] = e->held[i + 1]; j = e->n_held = 15; }
    legato = j > 0 && e->gate; e->held[j] = (uint8_t)n; e->n_held = j + 1;
    e->note = (uint8_t)n; e->vel = (uint8_t)v; e->target = (float)n;
    if (e->idle || !e->p[P_GLIDE]) e->pitch = e->target;
    e->gate = 1; if (!legato || e->p[P_RETR]) e->att1 = e->att2 = 1;
    if (e->idle) { float a = T_K[e->p[P_RES]] > 4.f ? .35f : 2e-3f; e->s[0] = a; e->s[1] = a * .5f; e->s[2] = 0; e->s[3] = -a * .25f; e->zi = 0; e->mux = -1; }
    e->idle = 0;
}
static void k_tick(kas_t *e, int32_t first)      /* ein Durchlauf der Hauptschleife des Originals: 0,62 ms */
{
    int32_t R = 207 - 2 * e->p[P_RATE], i;
    if (e->lfo_reset) { e->lfo_reset = 0; e->lfo_cnt = 0; e->lfo_up = 1; e->lfo_pos = 0; }
    if (e->lfo_up) { if (++e->lfo_cnt >= R) { e->lfo_cnt = R; e->lfo_up = 0; } }
    else if (--e->lfo_cnt <= 0) { e->lfo_cnt = 0; e->lfo_up = 1; e->lfo_pos ^= 1; }
    if (first) { for (i = 0; i < 7; i++) e->hw[i] = k_target(e, i); e->mux = 0; }
    else { e->hw[e->mux] = k_target(e, e->mux); if (++e->mux > 6) e->mux = 0; }
    if (e->p[P_WAVE] != e->cur) k_wave(e, e->p[P_WAVE]);
    e->inc = k_hz(k_pitch(e)) * k_exp2(((float)e->p[P_TUNE] - 100.f) / 1200.f) * (256.f / 88200.f);
    if (e->inc > 100.f) e->inc = 100.f;
}
#ifndef KAS_HOT
#define KAS_HOT
#endif
/* n Rahmen, einkanalig, addiert L R in Q15 */
KAS_HOT static void kas_render(kas_t *e, int32_t *out, uint32_t n)
{
    const float SM = .02795f, ATK = .02795f, DOFF = 1.f / 882.f;   /* 1 - e^(-1 / (44100 * 0,8 ms)), 20 ms */
    float gl = 1.f; uint32_t i; int32_t o, j;
    if (e->p[P_GLIDE]) gl = 1.f / (1.f + 147.f * (float)e->p[P_GLIDE]);
    while (e->evr != e->evw) { k_do(e, e->ev[e->evr % K_EV]); e->evr++; }
    if (e->idle) return;
    for (i = 0; i < n; i++) {
        float code, g, k, vca, u, y, acc; int32_t c;
        if (e->mux < 0) {                        /* aus der Ruhe: alle Werte sofort */
            k_tick(e, 1); e->tick = 0; e->cut = e->hw[0]; e->env = e->hw[2]; c = (int32_t)e->hw[1]; e->k = T_K[c]; e->shift = T_SHIFT[c];
            e->drive = T_DIST[(int32_t)e->hw[5]] * T_DRIVE[c]; e->vol = T_VOL[(int32_t)e->hw[4]] * T_LEVEL[(int32_t)e->hw[5]];
        }
        e->pitch += gl * (e->target - e->pitch);
        e->tick += 1.f; if (e->tick >= 27.50341f) { e->tick -= 27.50341f; k_tick(e, 0); }
        c = (int32_t)e->hw[1];
        e->cut += SM * (e->hw[0] - e->cut); e->env += SM * (e->hw[2] - e->env); e->k += SM * (T_K[c] - e->k); e->shift += SM * (T_SHIFT[c] - e->shift);
        e->drive += SM * (T_DIST[(int32_t)e->hw[5]] * T_DRIVE[c] - e->drive);
        e->vol += SM * (T_VOL[(int32_t)e->hw[4]] * T_LEVEL[(int32_t)e->hw[5]] - e->vol);
        if (e->att1) { e->env1 += ATK * (1.02f - e->env1); if (e->env1 >= 1.f) { e->env1 = 1.f; e->att1 = 0; } }
        else e->env1 -= T_DEC1[(int32_t)e->hw[3]] * (e->env1 < .42f ? e->env1 * 2.380952f : 1.f);
        if (e->att2) { e->env2 += ATK * (1.02f - e->env2); if (e->env2 >= 1.f) { e->env2 = 1.f; e->att2 = 0; } }
        else if (e->p[P_MODE] || !e->gate) {
            float d = T_DEC2[(int32_t)e->hw[6]];
            if (e->p[P_MODE] && !e->gate && d < DOFF) d = DOFF;
            e->env2 -= d; if (e->env2 < 0) e->env2 = 0;
        }
        if (!e->gate && !e->att2 && e->env2 <= 0) {
            e->idle = 1; e->env1 = e->env2 = 0; e->dc_x = e->dc_y = 0;
            for (j = 0; j < 4; j++) e->s[j] = 0;
            for (j = 0; j < K_TAPS; j++) e->hist[j] = 0;
            return;
        }
        u = e->env - 128.f; if (u < -116.f) u = -116.f;
        code = e->cut + u * (1.525f * e->env1 - .685f);
        u = code / 115.f; u = u < 0 ? 0 : u > 1.15f ? 1.15f : u;
        code += e->shift * u;
        k = code > 225.f ? e->k * (1.f + .004f * (code - 225.f)) : e->k;
        code *= 4.f; code = code < 0 ? 0 : code > 1023.f ? 1023.f : code; c = (int32_t)code;
        g = T_G[c] + (code - (float)c) * (T_G[c + 1] - T_G[c]);
        u = e->env2 * 256.f; c = (int32_t)u; if (c > 255) c = 255;
        vca = (T_AMP[c] + (u - (float)c) * (T_AMP[c + 1] - T_AMP[c])) * e->vol;
        for (o = 0; o < 2; o++) {
            float in, q1, ih, t0, t1, t2, t3, t4, g0, g1, g2, g3, f0, f1, f2, f3, y3, xx, y0, y1, y2, yo; int32_t i0, i1;
            q1 = e->phase + e->inc; i0 = (int32_t)e->phase; i1 = (int32_t)q1;     /* Treppe des 8-Bit-Speichers, über das Intervall gemittelt */
            if (i0 == i1) in = e->step[i0];
            else { float a = e->integ[i1 & 255] + (q1 - (float)i1) * e->step[i1 & 255] - e->integ[i0] - (e->phase - (float)i0) * e->step[i0]; in = a / e->inc; }
            e->phase = q1 >= 256.f ? q1 - 256.f : q1;
            e->rng = e->rng * 1664525u + 1013904223u;
            in = in * .5f + (float)(int32_t)e->rng * 2.3e-14f;
            ih = .5f * (in + e->zi); e->zi = in;                                  /* vier Stufen mit Sättigung, Rückkopplung ohne Verzögerung */
            t0 = k_txx(ih - k * e->s[3]); t1 = k_txx(e->s[0]); t2 = k_txx(e->s[1]); t3 = k_txx(e->s[2]); t4 = k_txx(e->s[3]);
            g0 = 1.f / (1.f + g * t1); g1 = 1.f / (1.f + g * t2); g2 = 1.f / (1.f + g * t3); g3 = 1.f / (1.f + g * t4);
            f3 = g * t3 * g3; f2 = g * t2 * g2 * f3; f1 = g * t1 * g1 * f2; f0 = g * t0 * g0 * f1;
            y3 = (g3 * e->s[3] + f3 * g2 * e->s[2] + f2 * g1 * e->s[1] + f1 * g0 * e->s[0] + f0 * in) / (1.f + k * f0);
            xx = t0 * (in - k * y3);
            y0 = t1 * g0 * (e->s[0] + g * xx); y1 = t2 * g1 * (e->s[1] + g * y0); y2 = t3 * g2 * (e->s[2] + g * y1); yo = t4 * g3 * (e->s[3] + g * y2);
            e->s[0] += 2.f * g * (xx - y0); e->s[1] += 2.f * g * (y0 - y1); e->s[2] += 2.f * g * (y1 - y2); e->s[3] += 2.f * g * (y2 - yo);
            e->hist[e->hp] = (k_tanh(y3 * e->drive + .056f) - .05594f) * vca; if (++e->hp >= K_TAPS) e->hp = 0;
        }
        for (j = 0; j < 4; j++) if (!(k_abs(e->s[j]) < 50.f)) e->s[j] = 0;
        acc = 0; o = e->hp;
        for (j = 0; j < K_TAPS; j++) { acc += T_FIR[j] * e->hist[o]; if (++o >= K_TAPS) o = 0; }
        y = acc - e->dc_x + .9996866f * e->dc_y; e->dc_x = acc; e->dc_y = y;
        c = (int32_t)(y * 14745.f);
        out[2 * i] += c; out[2 * i + 1] += c;
    }
}
#endif
