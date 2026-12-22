#include "draw.h"
#include "shapes.h"

#define W PBL_DISPLAY_WIDTH
#define H PBL_DISPLAY_HEIGHT
#define OX ((W - 200) / 2)
#define OY ((H - 228) / 2)
#define MAX_V (MAX_PTS * 2 + 8)
#define SUB 4

typedef struct { int32_t x, y; } V;

static GBitmap *s_fb;
static uint8_t *s_row[H];
static int16_t s_min[H], s_max[H];
static V s_v[MAX_V], s_w[MAX_V];
static uint16_t s_end[24], s_wend[24];
static int s_nv, s_nc;
static struct { int32_t nx, ny, d; bool on; } s_clip;

bool draw_begin(GContext *ctx) {
  s_fb = graphics_capture_frame_buffer(ctx);
  if (!s_fb) return false;
  for (int y = 0; y < H; y++) {
    GBitmapDataRowInfo r = gbitmap_get_data_row_info(s_fb, y);
    s_row[y] = r.data; s_min[y] = r.min_x; s_max[y] = r.max_x;
  }
  s_clip.on = false;
  return true;
}
void draw_end(GContext *ctx) { graphics_release_frame_buffer(ctx, s_fb); }

static inline uint8_t mix(uint8_t d, uint8_t s, int c) { // c: 0..64
  int k = 64 - c;
  int r = (((d >> 4) & 3) * k + ((s >> 4) & 3) * c + 32) >> 6;
  int g = (((d >> 2) & 3) * k + ((s >> 2) & 3) * c + 32) >> 6;
  int b = ((d & 3) * k + (s & 3) * c + 32) >> 6;
  return 0xC0 | r << 4 | g << 2 | b;
}

// Keeps the part of every contour on one side of the clip line
static void clip(void) {
  int n = 0, from = 0;
  for (int c = 0; c < s_nc; c++) {
    int to = s_end[c];
    for (int i = from; i < to; i++) {
      V p = s_v[i], q = s_v[i + 1 < to ? i + 1 : from];
      int32_t a = ((p.x * s_clip.nx + p.y * s_clip.ny) >> 12) - s_clip.d;
      int32_t b = ((q.x * s_clip.nx + q.y * s_clip.ny) >> 12) - s_clip.d;
      if (a >= 0 && n < MAX_V) s_w[n++] = p;
      if ((a >= 0) != (b >= 0) && n < MAX_V)
        s_w[n++] = (V){p.x + (q.x - p.x) * a / (a - b), p.y + (q.y - p.y) * a / (a - b)};
    }
    s_wend[c] = n; from = to;
  }
  memcpy(s_v, s_w, n * sizeof(V)); memcpy(s_end, s_wend, sizeof(s_end)); s_nv = n;
}

static void paint(uint8_t col) {
  static int16_t acc[W + 2];
  static struct { int32_t y0, y1, x, dx; } e[MAX_V]; // x and dx in Q12 of 1/16 pixel
  if (s_clip.on) clip();
  int ne = 0, from = 0; int32_t lo = H * 16, hi = 0;
  for (int c = 0; c < s_nc; c++) {
    int to = s_end[c];
    for (int i = from; i < to; i++) {
      V p = s_v[i], q = s_v[i + 1 < to ? i + 1 : from];
      if (p.y == q.y) continue;
      if (p.y > q.y) { V t = p; p = q; q = t; }
      if (q.y <= 0 || p.y >= H * 16) continue;
      e[ne].y0 = p.y; e[ne].y1 = q.y; e[ne].x = p.x;
      e[ne].dx = (q.x - p.x) * 4096 / (q.y - p.y);
      if (p.y < lo) lo = p.y;
      if (q.y > hi) hi = q.y;
      ne++;
    }
    from = to;
  }
  if (!ne) return;
  int y0 = lo < 0 ? 0 : lo >> 4, y1 = (hi + 15) >> 4;
  if (y1 > H) y1 = H;
  for (int y = y0; y < y1; y++) {
    int left = W, right = 0;
    for (int s = 0; s < SUB; s++) {
      int32_t sy = y * 16 + 2 + s * 4, xs[24]; int n = 0;
      for (int i = 0; i < ne && n < 24; i++) {
        if (sy < e[i].y0 || sy >= e[i].y1) continue;
        int32_t x = e[i].x + (((sy - e[i].y0) * e[i].dx) >> 12); int j = n++;
        while (j && xs[j - 1] > x) { xs[j] = xs[j - 1]; j--; }
        xs[j] = x;
      }
      for (int i = 0; i + 1 < n; i += 2) {
        int32_t a = xs[i] < 0 ? 0 : xs[i], b = xs[i + 1] > W * 16 ? W * 16 : xs[i + 1];
        if (a >= b) continue;
        int pa = a >> 4, fa = a & 15, pb = b >> 4, fb = b & 15;
        acc[pa] += 16 - fa; acc[pa + 1] += fa; acc[pb] -= 16 - fb; acc[pb + 1] -= fb;
        if (pa < left) left = pa;
        if (pb + 1 > right) right = pb + 1;
      }
    }
    int sum = 0; uint8_t *row = s_row[y];
    for (int x = left; x <= right; x++) {
      sum += acc[x]; acc[x] = 0;
      if (sum <= 3 || x < s_min[y] || x > s_max[y]) continue;
      row[x] = sum >= 61 ? col : mix(row[x], col, sum);
    }
  }
}

Xf xf(int x, int y, int32_t angle, int s) {
  int32_t c = cos_lookup(angle), n = sin_lookup(angle);
  int32_t a = (c >> 4) * s >> 12, b = (n >> 4) * s >> 12;
  return (Xf){a, -b, b, a, (x + OX) * 16, (y + OY) * 16};
}
static V apply(const Xf *m, int32_t x, int32_t y) {
  return (V){((m->a * x + m->b * y) >> 12) + m->x, ((m->c * x + m->d * y) >> 12) + m->y};
}
void draw_poly(int poly, const Xf *m, uint8_t col) {
  s_nv = s_nc = 0;
  for (int i = POLY[poly]; i < POLY[poly + 1]; i++) {
    s_v[s_nv++] = apply(m, PTS[i].x >> 1, PTS[i].y);
    if (PTS[i].x & 1) s_end[s_nc++] = s_nv;
  }
  paint(col);
}
void draw_quad(const int16_t (*p)[2], int n, uint8_t col) {
  for (int i = 0; i < n; i++) s_v[i] = (V){(p[i][0] + OX) * 16, (p[i][1] + OY) * 16};
  s_nv = s_end[0] = n; s_nc = 1; paint(col);
}
static void four(const Xf *m, const int32_t p[4][2], uint8_t col) {
  for (int i = 0; i < 4; i++) s_v[i] = apply(m, p[i][0], p[i][1]);
  s_nv = s_end[0] = 4; s_nc = 1; paint(col);
}
void draw_line(int x, int y, int32_t angle, int from, int to, int w, uint8_t col) {
  Xf m = xf(x, y, angle, 4096);
  four(&m, (const int32_t[4][2]){{from * 16, -w / 2}, {to * 16, -w / 2}, {to * 16, w / 2}, {from * 16, w / 2}}, col);
}
void draw_band(int32_t angle, int y, int h, int half, uint8_t col) {
  Xf m = xf(100, 114, angle, 4096);
  four(&m, (const int32_t[4][2]){{-half * 16, y * 16}, {half * 16, y * 16}, {half * 16, (y + h) * 16}, {-half * 16, (y + h) * 16}}, col);
}
void draw_slash(int x, int y, int32_t angle, int len, int w, uint8_t col) {
  Xf m = xf(x, y, angle, 4096);
  four(&m, (const int32_t[4][2]){{-len * 16, 0}, {0, -w}, {len * 16, 0}, {0, w}}, col);
}
void draw_number(int n, int x, int y, int h, uint8_t fill, uint8_t line) {
  char s[8]; snprintf(s, sizeof(s), "%d", n);
  int len = strlen(s);
  for (int pass = line ? 0 : 1; pass < 2; pass++)
    for (int i = 0; i < len; i++) {
      int o = (2 * i - len + 1) * h;
      Xf m = xf(x, y, DEG(-5.73), h * 4096 / 160); // 256 units a cell, 10 cells high, 16 units a pixel
      m.x += o * 56 / 10; m.y -= o * 56 / 100;
      m.b -= m.a / 10; m.d -= m.c / 10;
      draw_poly(pass ? DIG[s[i] - '0'] : DIG_LINE[s[i] - '0'], &m, pass ? fill : line);
    }
}
static const Glyph *glyph(char c) {
  const char *p = strchr(CHARS, c);
  return p && c ? &GLYPHS[p - CHARS] : NULL;
}
void draw_text(const char *s, int x, int y, int size, int32_t angle, uint8_t fill, uint8_t line) {
  int32_t wide = 0;
  for (const char *p = s; *p; p++) { const Glyph *g = glyph(*p); wide += g ? g->adv : 210; }
  for (int pass = line ? 0 : 1; pass < 2; pass++) {
    int32_t at = -wide / 2;
    for (const char *p = s; *p; p++) {
      const Glyph *g = glyph(*p);
      if (!g) { at += 210; continue; }
      Xf m = xf(x, y, angle, size * 64); // 1024 units an em
      V o = apply(&m, at, 0); m.x = o.x; m.y = o.y;
      if (pass) draw_poly(g->poly, &m, fill); else if (g->line) draw_poly(g->line, &m, line);
      at += g->adv;
    }
  }
}
void draw_piece(int k, const Xf *m) {
  for (int i = 0; i < PIECES[k].count; i++) {
    const Part *l = &PARTS[PIECES[k].first + i];
    draw_poly(l->poly, m, l->col);
  }
}
void draw_clip(int x, int y, int32_t angle, int side) {
  s_clip.on = side != 0;
  if (!side) return;
  s_clip.nx = -side * (sin_lookup(angle) >> 4); s_clip.ny = side * (cos_lookup(angle) >> 4);
  s_clip.d = ((x + OX) * 16 * s_clip.nx + (y + OY) * 16 * s_clip.ny) >> 12;
}
void draw_halves(int k, int x, int y, int32_t cut, int gap, int s) {
  for (int side = -1; side <= 1; side += 2) {
    int32_t turn = side * gap * DEG(1) / 3;
    int px = x - side * gap * sin_lookup(cut) / TRIG_MAX_RATIO, py = y + side * gap * cos_lookup(cut) / TRIG_MAX_RATIO + gap * gap / 90;
    if (py > 400) continue;
    Xf m = xf(px, py, turn, s);
    draw_clip(px, py, cut + turn, side);
    draw_piece(k, &m);
  }
  s_clip.on = false;
}
