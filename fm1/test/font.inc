#define RGB(r, g, b) HB_RGB(r, g, b)
typedef struct { uint8_t h, pad, first, last; const uint8_t *adv, *bw; const uint16_t *off; const uint8_t *data; uint8_t x2; } felucca_font_t;
#include "felucca_font.h"
static int f_w(const char *s) { return 8 * (int)strlen(s); }
static void f_draw(uint16_t *b, int W, int H, int x, int y, const char *s, uint16_t c) { for (; *s; s++, x += 8) { int g = (uint8_t)*s < 32 || (uint8_t)*s > 126 ? '?' - 32 : *s - 32, bpr = (FONT_S.bw[g] + 7) / 8; for (int j = 0; j < 16; j++) for (int i = 0; i < FONT_S.bw[g]; i++) if (FONT_S.data[FONT_S.off[g] + j * bpr + i / 8] >> (7 - (i & 7)) & 1) { int X = x - 2 + i, Y = y + j; if (X >= 0 && X < W && Y >= 0 && Y < H) b[Y * W + X] = c; } } }
