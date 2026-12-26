/* SPDX-License-Identifier: GPL-3.0-only */
/* KASKADE als fm1-dock-Modul.
 *   PRESETS     Sound: eigene, SYNTRACK 1-99 (mit dem Datenpaket KASKADE-DATA), USER 1-16
 *   ALGORITHM   Welle                      KNOB1-4  die vier Werte der Seite
 *   EDIT Filter   ENV Lautstärke   LFO LFO   GLO Setup   FX Extra   (SELECT blättert)
 *   SAVE        in einen USER-Platz: PRESETS wählt, SAVE bestätigt, jede andere Taste bricht ab
 *   OCT- OCT+   Oktave der Tasten          HOME lang: fm1-docks Liste
 * MIDI: Noten, Bender, Aftertouch, Program Change und die Controller des Originals (CC 1 2 7 16-23 34 50 64 68). */
#include "hb_module.h"
#include "engine.h"

#define PACK "KASKADE-DATA"                     /* "KSD1", 25600 Byte Wellen, 99 x 7 Byte Sounds, 8 Byte Setup */
#define PACK_N (4u + 25600u + 693u + 8u)
#define N_USER 16u
#define N_PAGES 5u
static const hb_host_t *H;
static kas_t E;
static const unsigned char *data_;              /* das Datenpaket oder 0 */
static struct { uint32_t magic; uint8_t p[P_N], sound, oct, page; } set;
static struct { uint32_t magic; uint8_t used[N_USER], p[N_USER][P_N]; } bank;
static uint8_t dirty, saving, save_at, key_held[27];
static uint32_t t_save, t_msg, clk12; static const char *msg;
static uint8_t re_all = 1, re_name, re_wave, re_val, re_foot; static uint8_t shown[4];

#define C_BG HB_RGB(0, 0, 0)                     /* text() löscht seinen Kasten schwarz */
#define C_MINT HB_RGB(134, 240, 205)
#define C_HOT HB_RGB(248, 84, 36)
#define C_GREY HB_RGB(120, 140, 135)
#define C_DIM HB_RGB(30, 48, 46)
#define C_WHITE HB_RGB(240, 246, 243)

typedef struct { const char *name; uint8_t id, lo, hi, kind; } prm_t;
enum { NUM, SIGNED, ONOFF, MODE, SEMI, VELO, CENT };
static const char *const PAGE[N_PAGES] = {"FILTER", "LEVEL", "LFO", "SETUP", "EXTRA"};
static const uint8_t PBTN[N_PAGES] = {HB_BTN_EDIT, HB_BTN_ENV, HB_BTN_LFO, HB_BTN_GLO, HB_BTN_FX};
static const char *const PBTN_N[N_PAGES] = {"EDIT", "ENV", "LFO", "GLO", "FX"};
static const prm_t PRM[N_PAGES][4] = {
    {{"CUTOFF", P_CUT, 0, 255, NUM}, {"RESO", P_RES, 0, 254, NUM}, {"ENV MOD", P_ENV, 0, 255, SIGNED}, {"DECAY", P_DEC, 0, 255, NUM}},
    {{"DIST", P_DIST, 0, 255, NUM}, {"RELEASE", P_REL, 0, 255, NUM}, {"ENV 2", P_MODE, 0, 1, MODE}, {"VOLUME", P_VOL, 0, 255, NUM}},
    {{"RATE", P_RATE, 1, 98, NUM}, {"DEPTH", P_DEPTH, 0, 5, SEMI}, {"AMOUNT", P_MOD, 0, 127, NUM}, {"SYNC", P_SYNC, 0, 1, ONOFF}},
    {{"VELO", P_VEL, 0, 3, VELO}, {"KEYFOL", P_KEYF, 0, 1, ONOFF}, {"RETRIG", P_RETR, 0, 1, ONOFF}, {"BEND", P_BEND, 0, 5, SEMI}},
    {{"GLIDE", P_GLIDE, 0, 200, NUM}, {"TUNE", P_TUNE, 0, 200, CENT}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}},
};

static char *put(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *num(char *d, int32_t v, int32_t min2)
{
    char t[8]; int32_t n = 0;
    if (v < 0) { *d++ = '-'; v = -v; }
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n < min2) t[n++] = '0';
    while (n) *d++ = t[--n];
    *d = 0; return d;
}
static uint32_t n_orig(void) { return data_ ? 99u : 0u; }
static uint32_t n_sounds(void) { return N_OWN + n_orig() + N_USER; }
static void sound_name(uint32_t i, char *d)
{
    if (i < N_OWN) put(d, OWN[i].name);
    else if (i < N_OWN + n_orig()) num(put(d, "SYNTRACK "), (int32_t)(i - N_OWN) + 1, 2);
    else { i -= N_OWN + n_orig(); d = num(put(d, "USER "), (int32_t)i + 1, 2); if (i < N_USER && !bank.used[i]) put(d, " EMPTY"); }
}
static void touched(void) { dirty = 1; t_save = H->ms(); }
static void setp(uint32_t id, int32_t v)
{
    static const uint8_t HI[P_N] = {99, 255, 255, 255, 255, 255, 255, 1, 255, 98, 5, 127, 1, 3, 1, 1, 5, 200, 200};
    if (v < 0) v = 0;
    if (v > HI[id]) v = HI[id];
    if (id == P_RATE && v < 1) v = 1;
    set.p[id] = (uint8_t)v; E.p[id] = (uint8_t)v; touched(); re_val = 1;
    if (id == P_WAVE) re_wave = 1;
}
static void load_sound(uint32_t i)               /* Volume, Tune und das LFO-Rad bleiben, wie sie eingestellt sind */
{
    uint32_t k; static const uint8_t ORD[7] = {P_WAVE, P_CUT, P_RES, P_ENV, P_DEC, P_DIST, P_REL};
    if (i >= n_sounds()) i = 0;
    set.sound = (uint8_t)i; re_name = 1; touched();
    if (i < N_OWN) {
        const own_t *o = &OWN[i];
        for (k = 0; k < 7u; k++) setp(ORD[k], o->v[k]);
        setp(P_MODE, o->mode); setp(P_VEL, o->vel); setp(P_KEYF, o->keyf); setp(P_RETR, o->retr); setp(P_DEPTH, o->depth); setp(P_RATE, 70);
    } else if (i < N_OWN + n_orig()) {
        const unsigned char *q = data_ + 4 + 25600 + 7u * (i - N_OWN), *s = data_ + 4 + 25600 + 693; int32_t d = 0;
        setp(P_WAVE, q[0] & 127); setp(P_CUT, q[1]); setp(P_RES, q[2] & 254); setp(P_MODE, q[2] & 1); setp(P_ENV, q[3]); setp(P_DEC, q[4]); setp(P_DIST, q[5]); setp(P_REL, q[6]);
        setp(P_RATE, (207 - s[4]) / 2); setp(P_VEL, s[5] & 3); setp(P_SYNC, s[7] & 1); setp(P_KEYF, s[7] >> 1 & 1); setp(P_RETR, s[7] >> 2 & 1);
        while (d < 5 && K_SEMIS[d] * (s[6] ? s[6] : 1) < 12) d++;
        setp(P_DEPTH, d);
    } else {
        i -= N_OWN + n_orig();
        if (bank.used[i]) for (k = 0; k < P_N; k++) if (k != P_VOL && k != P_TUNE) setp(k, bank.p[i][k]);
    }
}
static void say(const char *s) { msg = s; t_msg = H->ms(); re_foot = 1; }

/* ---- Bildschirm */
static void value(char *d, const prm_t *q, int32_t v)
{
    static const char *const V[4] = {"OFF", "VOL", "CUT", "DIST"};
    switch (q->kind) {
    case SIGNED: v -= 128; if (v > 0) *d++ = '+'; num(d, v, 1); break;
    case ONOFF: put(d, v ? "ON" : "OFF"); break;
    case MODE: put(d, v ? "DECAY" : "REL"); break;
    case SEMI: put(num(d, K_SEMIS[v], 1), " st"); break;
    case VELO: put(d, V[v & 3]); break;
    case CENT: v -= 100; if (v > 0) *d++ = '+'; num(d, v, 1); break;
    default: num(d, v, 1);
    }
}
static void draw_wave(void)
{
    const signed char *w = E.waves + 256 * (int32_t)set.p[P_WAVE]; int32_t x, y0 = 0, y; char t[24];
    H->cv_begin(240, 92, C_BG);
    H->cv_line(0, 40, 239, 40, C_DIM);
    for (x = 0; x < 232; x++) {
        y = 40 - ((w[x * 256 / 232] * 34 + 64) >> 7);
        if (x) { H->cv_line(x + 3, y0, x + 4, y, C_MINT); H->cv_line(x + 3, y0 + 1, x + 4, y + 1, C_MINT); }
        y0 = y;
    }
    num(put(t, "WAVE "), set.p[P_WAVE], 2);
    H->cv_text(6, 76, 0, t, C_GREY);
    if (!data_) H->cv_text(150, 76, 0, "BUILT-IN", C_GREY);
    H->cv_blit(0, 50);
}
static void draw(uint32_t full)
{
    char t[28]; uint32_t i, keys = 0;
    hb_key0(H, 41 + 12 * (int32_t)set.oct);
    if (full || re_all) { re_all = 0; re_name = re_wave = re_val = re_foot = 1; for (i = 0; i < 4u; i++) shown[i] = 0; H->fill(0, 0, 240, 240, C_BG); H->text(6, 4, 120, 0, "KASKADE", C_GREY, 0); full = 1; }
    if (msg && H->ms() - t_msg > 1800u) { msg = 0; re_foot = 1; }
    if (re_name) { re_name = 0; H->fill(0, 22, 240, 26, C_BG); sound_name(saving ? N_OWN + n_orig() + save_at : set.sound, t); H->text(6, 26, 228, 0, t, saving ? C_HOT : C_WHITE, 0);
        put(num(put(t, "OCT "), (int32_t)set.oct - 1, 1), ""); H->fill(150, 4, 90, 18, C_BG); H->text(150, 4, 84, 0, t, C_GREY, 2); }
    if (re_wave) { re_wave = 0; draw_wave(); }
    if (re_val || full) {
        re_val = 0;
        if (full || !shown[0]) H->text(72, 4, 80, 0, PAGE[set.page], C_MINT, 1);
        for (i = 0; i < 4u; i++) {
            const prm_t *q = &PRM[set.page][i]; int32_t x = 4 + (int32_t)i * 59, v, w;
            if (full || !shown[i]) { H->fill(x, 146, 57, 62, C_BG); if (q->name) H->text(x, 148, 57, 0, q->id == P_REL && set.p[P_MODE] ? "DECAY" : q->name, C_GREY, 1); }
            if (!q->name) { shown[i] = 1; continue; }
            v = set.p[q->id]; value(t, q, v);
            H->fill(x, 168, 57, 20, C_BG); H->text(x, 169, 57, 0, t, C_WHITE, 1);
            w = (v - q->lo) * 51 / (q->hi - q->lo);
            H->fill(x + 3, 194, 51, 5, C_DIM);
            if (q->kind == SIGNED || q->kind == CENT) { int32_t m = 25; if (w > m) H->fill(x + 3 + m, 194, w - m + 1, 5, C_HOT); else H->fill(x + 3 + w, 194, m - w + 1, 5, C_HOT); }
            else if (w > 0) H->fill(x + 3, 194, w, 5, C_HOT);
            shown[i] = 1;
        }
    }
    if (re_foot) {
        re_foot = 0; H->fill(0, 212, 240, 28, C_BG); H->fill(0, 210, 240, 1, C_DIM);
        if (saving) H->text(4, 218, 232, 0, "PRESETS: SLOT  SAVE: OK", C_HOT, 1);
        else if (msg) H->text(4, 218, 232, 0, msg, C_HOT, 1);
        else for (i = 0; i < N_PAGES; i++) H->text(4 + (int32_t)i * 47, 218, 45, 0, PBTN_N[i], i == set.page ? C_MINT : C_GREY, 1);
    }
    for (i = 0; i < N_PAGES; i++) H->led(PBTN[i], i == set.page ? 1u : 2u);
    H->led(HB_BTN_SAVE, saving ? 1u : 2u); H->led(HB_BTN_OCT_DOWN, set.oct < 1 ? 1u : 2u); H->led(HB_BTN_OCT_UP, set.oct > 1 ? 1u : 2u);
    if (E.gate) { int32_t k = (int32_t)E.note - (41 + 12 * (int32_t)set.oct); if (k >= 0 && k < 27) keys = 1u << k; }
    for (i = 0; i < 27u; i++) H->led(HB_LED_KEY(i), keys >> i & 1u);
    if (dirty && H->ms() - t_save > 1500u) { dirty = 0; set.magic = 0x3153414Bu; H->save(&set, sizeof set); }
}

/* ---- Bedienung */
static void page_to(uint32_t p) { uint32_t i; set.page = (uint8_t)(p % N_PAGES); for (i = 0; i < 4u; i++) shown[i] = 0; re_val = re_foot = 1; touched(); }
static void save_ok(void)
{
    uint32_t i;
    for (i = 0; i < P_N; i++) bank.p[save_at][i] = set.p[i];
    bank.used[save_at] = 1; bank.magic = 0x3142414Bu; saving = 0; re_name = re_foot = 1;
    if (H->bank_save(&bank, sizeof bank)) say("NOT SAVED");
    else { set.sound = (uint8_t)(N_OWN + n_orig() + save_at); touched(); say("SAVED"); }
}
static void ui(uint32_t ev, int32_t arg)
{
    uint32_t id = HB_EV_ID(ev), i; int32_t v;
    switch (HB_EV_KIND(ev)) {
    case HB_EV_KEY_DOWN:
        if (id > 26u) return;
        i = hb_key_note(H, 41u + id + 12u * set.oct, id, arg > 0 ? (uint32_t)arg : 100u); key_held[id] = (uint8_t)i;
        if (i != HB_NO_NOTE) kas_note(&E, i, arg > 0 ? (uint32_t)arg : 100u);
        return;
    case HB_EV_KEY_UP:
        if (id < 27u && key_held[id] != HB_NO_NOTE) { hb_key_note(H, 41u + id + 12u * set.oct, id, 0); kas_note(&E, key_held[id], 0); key_held[id] = HB_NO_NOTE; }
        return;
    case HB_EV_BTN_DOWN:
        if (saving) { if (id == HB_BTN_SAVE) save_ok(); else { saving = 0; re_name = re_foot = 1; } return; }
        if (id == HB_BTN_SAVE) { saving = 1; i = N_OWN + n_orig(); save_at = set.sound >= i ? (uint8_t)(set.sound - i) : 0; if (set.sound < i) while (save_at < N_USER - 1u && bank.used[save_at]) save_at++; re_name = re_foot = 1; return; }
        if (id == HB_BTN_OCT_DOWN && set.oct > 0) { set.oct--; re_name = 1; touched(); return; }
        if (id == HB_BTN_OCT_UP && set.oct < 4) { set.oct++; re_name = 1; touched(); return; }
        for (i = 0; i < N_PAGES; i++) if (id == PBTN[i]) page_to(i);
        return;
    case HB_EV_ENC:
        if (id == HB_ENC_PRESETS) {
            if (saving) { v = (int32_t)save_at + (arg > 0 ? 1 : -1); save_at = (uint8_t)(v < 0 ? 0 : v > (int32_t)N_USER - 1 ? (int32_t)N_USER - 1 : v); re_name = 1; return; }
            v = ((int32_t)set.sound + arg) % (int32_t)n_sounds(); if (v < 0) v += (int32_t)n_sounds();
            load_sound((uint32_t)v); return;
        }
        if (id == HB_ENC_ALGORITHM) { setp(P_WAVE, set.p[P_WAVE] + arg); return; }
        if (id == HB_ENC_SELECT) { page_to(set.page + N_PAGES + (arg > 0 ? 1u : N_PAGES - 1u)); return; }
        if (id >= HB_ENC_KNOB1 && id <= HB_ENC_KNOB4) {
            const prm_t *q = &PRM[set.page][id - HB_ENC_KNOB1];
            if (!q->name) return;
            if (q->hi - q->lo < 12) arg = arg > 0 ? 1 : -1; else if (q->hi > 200) arg *= 2;
            v = (int32_t)set.p[q->id] + arg; v = v < q->lo ? q->lo : v > q->hi ? q->hi : v; setp(q->id, v);
            if (q->id == P_MODE) { uint32_t k; for (k = 0; k < 4u; k++) shown[k] = 0; }
        }
        return;
    default: return;
    }
}
static void midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (st == 0xF8u) { if (++clk12 >= 12u) { clk12 = 0; if (E.p[P_SYNC]) E.lfo_reset = 1; } return; }   /* wie im Original: alle zwölf Clocks */
    if (st == 0xFAu) { clk12 = 11; return; }
    switch (st & 0xF0u) {
    case 0x90: kas_note(&E, d1, d2); return;
    case 0x80: kas_note(&E, d1, 0); return;
    case 0xE0: E.bend14 = (int32_t)(d2 << 7 | d1); return;
    case 0xD0: E.touch = (uint8_t)d1; return;
    case 0xC0: if (n_orig() && d1 < 99u) load_sound(N_OWN + d1); else if (d1 < n_sounds()) load_sound(d1); return;
    case 0xB0: break;
    default: return;
    }
    switch (d1) {
    case 1: E.wheel = (uint8_t)d2; break;
    case 2: setp(P_CUT, (int32_t)(d2 * 2u | (set.p[P_CUT] & 1u))); break;
    case 34: setp(P_CUT, (int32_t)((set.p[P_CUT] & 254u) | (d2 >> 6 & 1u))); break;
    case 7: setp(P_VOL, (int32_t)d2 * 2); break;
    case 16: { int32_t a = (127 - (int32_t)d2) * 2; if (a > 0xC4) a = 0xC4; setp(P_RATE, (207 - a - 9) / 2); break; }
    case 17: setp(P_RES, (int32_t)d2 * 2); break;
    case 18: setp(P_ENV, (int32_t)(d2 * 2u | (set.p[P_ENV] & 1u))); break;
    case 50: setp(P_ENV, (int32_t)((set.p[P_ENV] & 254u) | (d2 >> 6 & 1u))); break;
    case 19: setp(P_DEC, (int32_t)d2 * 2); break;
    case 20: setp(P_DIST, (int32_t)d2 * 2); break;
    case 21: setp(P_REL, (int32_t)d2 * 2); break;
    case 22: setp(P_WAVE, (int32_t)d2); break;
    case 64: kas_pedal(&E, d2 >= 64u); break;
    case 68: setp(P_MODE, d2 >= 64u); break;
    case 120: case 123: kas_all_off(&E); break;
    default: break;
    }
}
static void note(uint32_t ch, uint32_t key, uint32_t vel) { (void)ch; kas_note(&E, key, vel); }
static void cc(uint32_t ch, uint32_t n, uint32_t v) { midi(0xB0u | ch, n, v); }
static void render(int32_t *out, uint32_t n) { kas_render(&E, out, n); }
static void key_play(uint32_t n, uint32_t vel) { kas_note(&E, n, vel); }
static int init(const hb_host_t *h)
{
    uint32_t i, n = 0; const unsigned char *q = 0;
    H = h;
    if (HB_HOST_HAS(H, pack_find)) q = H->pack_find(PACK, &n);
    data_ = q && n >= PACK_N && q[0] == 'K' && q[1] == 'S' && q[2] == 'D' && q[3] == '1' ? q : 0;
    kas_init(&E, data_ ? (const signed char *)data_ + 4 : 0);
    for (i = 0; i < 27u; i++) key_held[i] = HB_NO_NOTE;
    if (H->bank_load(&bank, sizeof bank) || bank.magic != 0x3142414Bu) for (i = 0; i < N_USER; i++) bank.used[i] = 0;
    if (H->load(&set, sizeof set) || set.magic != 0x3153414Bu || set.sound >= n_sounds() || set.page >= N_PAGES || set.oct > 4) {
        for (i = 0; i < P_N; i++) set.p[i] = E.p[i];
        set.oct = 1; set.page = 0; load_sound(data_ ? N_OWN : 0);
    }
    for (i = 0; i < P_N; i++) setp(i, set.p[i]);
    dirty = 0; saving = 0; msg = 0; re_all = 1; clk12 = 0;
    hb_play_entry(H, key_play);
    H->log(data_ ? "kaskade: original waves" : "kaskade: built-in waves");
    return 0;
}
static void release(void) { kas_all_off(&E); }

HB_DESC = {HB_ABI, "KASKADE", init, release, note, cc, render, ui, draw, 0, 0, HB_F_SCREEN | HB_F_PANEL | HB_F_MIDI_RT | HB_F_ASK, midi};
