// A small anti-aliased polygon painter that writes straight into the frame buffer.
#pragma once
#include <pebble.h>

typedef struct { int32_t a, b, c, d, x, y; } Xf; // 2x2 matrix in Q12, position in 1/16 pixel

#define DEG(n) ((int32_t)((n) * TRIG_MAX_ANGLE / 360))

bool draw_begin(GContext *ctx);
void draw_end(GContext *ctx);

Xf xf(int x, int y, int32_t angle, int scale_q12); // pixel position on the 200x228 stage
void draw_poly(int poly, const Xf *m, uint8_t col);
void draw_quad(const int16_t (*p)[2], int n, uint8_t col);               // stage pixels
void draw_band(int32_t angle, int y, int h, int half, uint8_t col);      // stripe around the centre
void draw_slash(int x, int y, int32_t angle, int len, int w16, uint8_t col);
void draw_line(int x, int y, int32_t angle, int from, int to, int w16, uint8_t col);
void draw_number(int n, int x, int y, int h, uint8_t fill, uint8_t line);  // line 0: no outline
void draw_text(const char *s, int x, int y, int size, int32_t angle, uint8_t fill, uint8_t line);
void draw_piece(int k, const Xf *m);
void draw_halves(int k, int x, int y, int32_t cut, int gap, int scale_q12);
void draw_clip(int x, int y, int32_t angle, int side); // keep one side of a line; side 0 switches it off
