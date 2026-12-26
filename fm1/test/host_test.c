/* Das Modul auf dem PC: ein nachgebildeter fm1-dock-Host mit Bildschirm. Schreibt Bilder (PPM) und Ton (float32).
 * Braucht firmware/dock/hb_module.h und firmware/gen (Schrift) aus fm1-dock. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../kaskade/kaskade_module.c"
static uint32_t host_ms_v; static uint16_t fb[240 * 240], cv[240 * 96]; static int cw, chh; static unsigned char *pk; static uint32_t pkn;
static uint8_t st_[256], bk_[8192]; static int st_ok, bk_ok;
static int bad; 
static void px(int x, int y, uint16_t c) { if (x < 0 || y < 0 || x > 239 || y > 239) { bad++; return; } fb[y * 240 + x] = c; }
static void h_fill(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) px(x + i, y + j, c); }
#include "font.inc"
static void h_text(int32_t x, int32_t y, int32_t w, uint32_t big, const char *s, uint16_t fg, uint32_t al) { (void)big; h_fill(x, y, w, 16, 0); int tw = f_w(s); if (tw > w) { fprintf(stderr, "Text zu breit: %s (%d > %d)\n", s, tw, w); bad++; } f_draw(fb, 240, 240, x + (al == 1 ? (w - tw) / 2 : al == 2 ? w - tw : 0), y, s, fg); }
static void h_cvb(int32_t w, int32_t h, uint16_t c) { cw = w; chh = h; if (w > 240 || h > 96) { puts("Leinwand zu gross"); exit(1); } for (int i = 0; i < w * h; i++) cv[i] = c; }
static void h_cvl(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c) { int n = abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0); for (int i = 0; i <= n; i++) { int x = x0 + (n ? (x1 - x0) * i / n : 0), y = y0 + (n ? (y1 - y0) * i / n : 0); if (x >= 0 && x < cw && y >= 0 && y < chh) cv[y * cw + x] = c; else bad++; } }
static void h_cvt(int32_t x, int32_t y, uint32_t b, const char *s, uint16_t c) { (void)b; f_draw(cv, cw, chh, x, y, s, c); }
static void h_cvs(int32_t x, int32_t y) { for (int j = 0; j < chh; j++) for (int i = 0; i < cw; i++) px(x + i, y + j, cv[j * cw + i]); }
static uint32_t h_ms(void) { return host_ms_v; } static void h_log(const char *s) { printf("log: %s\n", s); } static void h_led(uint32_t a, uint32_t b) { (void)a; (void)b; }
static int h_load(void *p, uint32_t n) { if (!st_ok) return -1; memcpy(p, st_, n); return 0; } static void h_save(const void *p, uint32_t n) { if (n > 240) bad++; memcpy(st_, p, n); st_ok = 1; }
static int h_bl(void *p, uint32_t n) { if (!bk_ok) return -1; memcpy(p, bk_, n); return 0; } static int h_bs(const void *p, uint32_t n) { memcpy(bk_, p, n); bk_ok = 1; return 0; }
static const void *h_pack(const char *n, uint32_t *s) { if (!pk || strcmp(n, "KASKADE-DATA")) return 0; *s = pkn; return pk; }
static void h_kb(uint32_t n) { (void)n; }
static FILE *au; static float peak;
static void run(int ms) { static int32_t o[512]; for (int t = 0; t < ms * 441 / 2560; t++) { memset(o, 0, sizeof o); hb_module.render(o, 256); for (int i = 0; i < 256; i++) { float v = o[2 * i] / 32767.f; if (v != v || v > 4 || v < -4) bad++; if (v > peak) peak = v; if (-v > peak) peak = -v; fwrite(&v, 4, 1, au); } host_ms_v += 6; hb_module.draw(0); } }
static void shot(const char *n) { FILE *f = fopen(n, "wb"); fprintf(f, "P6 240 240 255\n"); for (int i = 0; i < 57600; i++) { uint16_t c = fb[i]; fputc(c >> 8 & 0xF8, f); fputc(c >> 3 & 0xFC, f); fputc(c << 3 & 0xF8, f); } fclose(f); }
static void btn(int b) { hb_module.ui(HB_EV_BTN_DOWN | b, 0); hb_module.ui(HB_EV_BTN_UP | b, 0); } static void enc(int e, int a) { hb_module.ui(HB_EV_ENC | e, a); }
int main(int c, char **a) {
    static hb_host_t h; h.abi = HB_ABI; h.size = sizeof h; h.ms = h_ms; h.log = h_log; h.fill = h_fill; h.text = h_text; h.cv_begin = h_cvb; h.cv_line = h_cvl; h.cv_text = h_cvt; h.cv_blit = h_cvs; h.led = h_led; h.load = h_load; h.save = h_save; h.bank_load = h_bl; h.bank_save = h_bs; h.pack_find = h_pack;
    h.key_base = h_kb; h.size = __builtin_offsetof(hb_host_t, key_note);
    if (c > 2) { FILE *f = fopen(a[2], "rb"); pk = malloc(300000); pkn = fread(pk, 1, 300000, f); fclose(f); }
    char n[200]; sprintf(n, "%s.f32", a[1]); au = fopen(n, "wb");
#define SHOT(x) (sprintf(n, "%s_" x ".ppm", a[1]), shot(n))
    if (hb_module.init(&h)) return 1;
    hb_module.draw(1); run(50); SHOT("1filter");
    hb_module.ui(HB_EV_KEY_DOWN | 7, 0); run(400); hb_module.ui(HB_EV_KEY_UP | 7, 0); run(300);
    int vol = E.p[P_VOL]; enc(HB_ENC_KNOB4, 0); btn(HB_BTN_ENV); enc(HB_ENC_KNOB4, -20); vol = E.p[P_VOL]; run(30); SHOT("2level");
    for (uint32_t i = 0; i < n_sounds(); i++) { enc(HB_ENC_PRESETS, 1); hb_module.note(0, 40, 100); run(120); hb_module.note(0, 40, 0); run(60); if (E.p[P_VOL] != vol) { puts("Volume verstellt"); bad++; } if (i == 11) SHOT("3preset"); }
    btn(HB_BTN_LFO); enc(HB_ENC_KNOB3, 60); run(30); SHOT("4lfo"); btn(HB_BTN_GLO); run(30); SHOT("5setup"); btn(HB_BTN_FX); run(30); SHOT("6extra");
    enc(HB_ENC_ALGORITHM, 13); btn(HB_BTN_EDIT); enc(HB_ENC_KNOB1, 9); int cut = E.p[P_CUT], wv = E.p[P_WAVE]; btn(HB_BTN_SAVE); enc(HB_ENC_PRESETS, 1); run(30); SHOT("7save"); btn(HB_BTN_SAVE); run(30);
    enc(HB_ENC_PRESETS, 3); run(2600); enc(HB_ENC_PRESETS, -3); run(20); if (E.p[P_CUT] != cut || E.p[P_WAVE] != wv) { puts("USER-Sound falsch"); bad++; }
    run(1800); memset(&set, 0, sizeof set); memset(&bank, 0, sizeof bank); if (hb_module.init(&h)) return 1; hb_module.draw(1); run(20); if (E.p[P_CUT] != cut) { puts("nach Neustart falsch"); bad++; } SHOT("8restart");
    srand(3); for (int i = 0; i < 20000; i++) { int r = rand() % 10; if (r < 2) hb_module.midi(0xB0, rand() % 128, rand() % 128); else if (r < 4) hb_module.midi(rand() % 3 ? 0x90 : 0x80, rand() % 128, rand() % 128); else if (r < 5) hb_module.midi(0xE0, rand() % 128, rand() % 128); else if (r < 6) hb_module.midi(0xF8, 0, 0); else if (r < 7) btn(rand() % 14); else if (r < 9) enc(rand() % 7, rand() % 41 - 20); else run(6); }
    printf("Peak %.2f, Fehler %d, Sounds %u\n", peak, bad, n_sounds()); fclose(au); return bad != 0; }
