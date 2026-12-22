// Slashimi Rush: thirty seconds at the sushi counter.
#include <pebble.h>
#include "draw.h"

#define C(r, g, b) (0xC0 | (r) << 4 | (g) << 2 | (b))
#define INK C(0, 0, 1)
#define WHITE C(3, 3, 3)
#define RED C(3, 0, 0)
#define YEL C(3, 3, 0)
#define MEL C(3, 0, 2)
#define LAV C(2, 1, 3)
#define BLU C(0, 2, 3)
#define CEL C(0, 3, 3)
#define MIN C(0, 3, 1)

#define FRAME_MS 33
#define GAME_MS 30000
#define BLADE 8          // clean cuts needed for the total slash
#define TOTAL_MS 2600    // time to hit the tuna
#define TOTAL_END_MS 3300
#define WASABI 5
#define TUNA 6
#define TILT DEG(-24.06)
#define ROUND PBL_IF_ROUND_ELSE(true, false)

enum { KEY_BEST = 1, KEY_WASABI_SEEN = 2 };
typedef enum { TITLE, PLAY, TOTAL, END } Mode;
typedef enum { NONE, CLEAN, OK, CROOKED, MISSED, OUCH, SMART } Result;

static const uint8_t SETS[6][4] = {{MEL, YEL, CEL, BLU}, {CEL, LAV, YEL, MEL}, {BLU, MIN, MEL, YEL}, {YEL, CEL, LAV, MIN}, {LAV, BLU, MIN, YEL}, {MIN, MEL, BLU, LAV}};
static const int32_t CUT[3] = {DEG(-37.8), 0, DEG(37.8)};

typedef struct { const char *press, *result[7], *total, *pieces, *best, *again, *record, *rank[4], *dont; } Words;
static const Words EN = {"PRESS SELECT", {"", "CLEAN!", "OK", "CROOKED", "MISSED", "OUCH! -3 s", "SMART!"}, "TOTAL SLASH", "PIECES", "Best", "Again?", "Record!", {"Dishwasher", "Kitchen hand", "Itamae", "Master"}, "DON'T CUT!"};
static const Words IT = {"PREMI SELECT", {"", "NETTO!", "OK", "STORTO", "PERSO", "AHI! -3 s", "FURBO!"}, "TAGLIO TOTALE", "PEZZI", "Record", "Ancora?", "Record!", {"Lavapiatti", "Aiuto cuoco", "Itamae", "Maestro"}, "NON TAGLIARE!"};
static const Words *T = &EN;

static Window *s_window;
static Layer *s_layer;
static AppTimer *s_timer;
static bool s_paused, s_wasabi_seen;
static uint32_t s_last;
static int s_best;

static struct {
  Mode mode;
  int t, clock, left, score, combo, blade, cut, n, pal, last;
  bool record;
  struct { int kind, dir, age, win, since, cut_dir, side; Result res; bool sliced; } p;
  struct { int count, shake; struct { int8_t x, y; int32_t a; } hit[9]; } tuna;
} g;

// ---- motion

static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
// 0..1024 in, about 0..1024 out, overshooting a little before it settles
static int back(int ms, int len) {
  if (ms <= 0) return 0;
  if (ms >= len) return 1024;
  int u = ms * 1024 / len - 1024, u2 = u * u / 1024, u3 = u2 * u / 1024;
  return 1024 + u3 * 2765 / 1024 + u2 * 1741 / 1024;
}

static void buzz(const uint32_t *seg, int n) {
  vibes_cancel();
  vibes_enqueue_custom_pattern((VibePattern){.durations = seg, .num_segments = n});
}
#define BUZZ(...) do { static const uint32_t s[] = {__VA_ARGS__}; buzz(s, ARRAY_LENGTH(s)); } while (0)

// ---- drawing

static void background(int pal, int drift) {
  const uint8_t *s = SETS[pal % 6]; int f = pal % 2 ? 1 : -1;
  draw_quad((const int16_t[4][2]){{-40, -30}, {240, -30}, {240, 260}, {-40, 260}}, 4, s[0]);
  draw_band(TILT, -30 + f * 16 + drift, 78, 250, s[1]);
  draw_band(TILT, 48 + f * 16 + drift, 26, 250, s[2]);
  draw_band(TILT, -42 + f * 16 + drift, 12, 250, s[3]);
  draw_band(TILT, -88 + f * 10 - drift, 14, 250, WHITE);
}
static void plate(int x0, int x1, int y0, int y1, int slant, uint8_t col) { // leaning label, higher on the right
  int d = (x1 - x0) / 20;
  draw_quad((const int16_t[4][2]){{x0, y0 + d}, {x1 + slant, y0}, {x1, y1}, {x0 - slant, y1 + d}}, 4, col);
}
static void popup(const char *s, int y, uint8_t col) {
  int half = strlen(s) * 8 + 16;
  plate(100 - half, 100 + half, y - 19, y + 13, 7, col);
  draw_text(s, 100, y, 32, DEG(-3), WHITE, 0);
}
static const char *number(int n) { static char s[12]; snprintf(s, sizeof(s), "%d", n); return s; }

static void hud(void) {
  if (ROUND) { // the time runs around the edge, see update()
    plate(62, 138, -2, 22, 6, INK);
    draw_text(number(g.score), 100, 11, 25, DEG(-3), WHITE, 0);
  } else {
    int w = 200 * clamp(g.left, 0, GAME_MS) / GAME_MS;
    draw_quad((const int16_t[4][2]){{0, 0}, {200, 0}, {200, 9}, {0, 13}}, 4, WHITE);
    if (w > 6) draw_quad((const int16_t[4][2]){{0, 0}, {w, 0}, {w - 6, 10}, {0, 13}}, 4, g.left < 6000 ? RED : INK);
    draw_quad((const int16_t[4][2]){{0, 19}, {88, 15}, {78, 43}, {0, 47}}, 4, INK);
    draw_text(number(g.score), 39, 31, 27, DEG(-3), WHITE, 0);
  }
  int step = PBL_IF_ROUND_ELSE(15, 22), x0 = PBL_IF_ROUND_ELSE(42, 12), wide = step - 4, y = PBL_IF_ROUND_ELSE(214, 212);
  for (int i = 0; i < BLADE; i++) {
    int x = x0 + i * step;
    draw_quad((const int16_t[4][2]){{x, y}, {x + wide, y - 2}, {x + wide - 4, y + 9}, {x - 4, y + 11}}, 4, i < g.blade ? INK : WHITE);
  }
}

static void draw_title(void) {
  int d = back(g.t, 500), gap = 8 * d / 1024;
  background(0, 0);
  for (int side = -1; side <= 1; side += 2) {
    draw_clip(100, 72, DEG(-9), side);
    draw_text("SLASHIMI", 99 + side * gap / 2, 72, 50, DEG(-5.7), INK, WHITE);
  }
  draw_clip(0, 0, 0, 0);
  draw_slash(100, 72, DEG(-9), 130 * d / 1024, 34, RED);
  plate(118, 178, 90, 114, 5, RED);
  draw_text("RUSH", 148, 102, 27, DEG(-5), WHITE, 0);
  draw_halves(0, 88, 148, CUT[0], 4 + 4 * d / 1024, 3000);
  int in = PBL_IF_ROUND_ELSE(22, 0);
  draw_quad((const int16_t[4][2]){{26 + in, 193}, {204 - in, 185}, {198 - in, 214}, {18 + in, 221}}, 4, INK);
  draw_text(T->press, PBL_IF_ROUND_ELSE(113, 112), 203, PBL_IF_ROUND_ELSE(19, 22), DEG(-2.5), WHITE, 0);
  if (s_best) {
    static char s[24]; snprintf(s, sizeof(s), "%s %d", T->best, s_best);
    draw_text(s, PBL_IF_ROUND_ELSE(100, 146), PBL_IF_ROUND_ELSE(14, 20), 20, DEG(-3), INK, 0);
  }
}

static void draw_play(void) {
  background(g.pal, 4 * sin_lookup(g.clock * 10) / TRIG_MAX_RATIO);
  if (g.combo > 1) draw_number(g.combo, g.combo > 9 ? 116 : 142, 150, 116, WHITE, 0);
  bool bomb = g.p.kind == WASABI;
  int x = 100 + g.p.side * (1024 - back(g.p.age, 220)) * 170 / 1024, y = 116;
  if (g.p.sliced) {
    draw_halves(g.p.kind, 100, y, CUT[g.p.cut_dir], 6 + g.p.since * 19 / 100, 4096);
  } else {
    if (g.p.res && bomb) x -= g.p.since / 2;
    if (g.p.res && !bomb) y += g.p.since * g.p.since / 660;
    Xf m = xf(x, y, 0, 4096);
    draw_piece(g.p.kind, &m);
  }
  if (!bomb && !g.p.res) {
    int32_t a = CUT[g.p.dir];
    draw_line(x, y, a, -80, 80, 150, WHITE);
    for (int i = -80; i < 80; i += 18) draw_line(x, y, a, i, clamp(i + 11, -80, 80), 66, INK);
    int my = (const int[]){PBL_IF_ROUND_ELSE(62, 52), 114, PBL_IF_ROUND_ELSE(166, 178)}[g.p.dir];
    int mx = PBL_IF_ROUND_ELSE(g.p.dir == 1 ? 216 : 204, 200);
    draw_quad((const int16_t[3][2]){{mx - 22, my - 15}, {mx, my}, {mx - 22, my + 15}}, 3, INK);
  }
  if (bomb && !g.p.res && !s_wasabi_seen) popup(T->dont, 188, INK);
  if (g.p.res) {
    bool good = g.p.res == CLEAN || g.p.res == OK || g.p.res == SMART;
    if (g.p.cut_dir >= 0 && g.p.since < 200)
      draw_slash(100, 116, CUT[g.p.cut_dir], 150, 110 - g.p.since / 2, g.p.sliced ? INK : RED);
    popup(T->result[g.p.res], 188, good ? INK : RED);
  }
  hud();
}

static void draw_total(void) {
  const uint8_t *s = SETS[g.pal % 6];
  draw_quad((const int16_t[4][2]){{-40, -30}, {240, -30}, {240, 260}, {-40, 260}}, 4, INK);
  int16_t star[24][2];
  for (int i = 0; i < 24; i++) {
    int32_t a = TRIG_MAX_ANGLE * i / 24 + g.t * 5; int r = i % 2 ? 74 : 130;
    star[i][0] = 100 + r * cos_lookup(a) / TRIG_MAX_RATIO; star[i][1] = 118 + r * sin_lookup(a) / TRIG_MAX_RATIO;
  }
  draw_quad(star, 24, s[0]);
  int done = g.t - TOTAL_MS;
  if (done < 0) {
    Xf m = xf(100 + (1024 - back(g.t, 300)) * 200 / 1024 + g.tuna.shake, 118, 0, 4096);
    draw_piece(TUNA, &m);
  } else {
    draw_halves(TUNA, 100, 118, TILT, done * 13 / 100, 4096);
  }
  int shown = clamp(g.tuna.count, 0, 9);
  for (int i = 0; i < shown; i++)
    draw_slash(100 + g.tuna.hit[i].x, 118 + g.tuna.hit[i].y, g.tuna.hit[i].a, 105, 60, i % 2 ? WHITE : RED);
  if (ROUND) draw_quad((const int16_t[4][2]){{-40, 10}, {240, -4}, {240, 30}, {-40, 44}}, 4, WHITE);
  else draw_quad((const int16_t[4][2]){{0, 10}, {200, 0}, {200, 34}, {0, 46}}, 4, WHITE);
  draw_text(T->total, 100, PBL_IF_ROUND_ELSE(21, 23), PBL_IF_ROUND_ELSE(26, 31), DEG(-3), INK, 0);
  draw_number(g.tuna.count, 146, 186, 52, WHITE, INK);
}

static void draw_end_screen(void) {
  background(g.pal, 0);
  int in = (1024 - back(g.t, 500)) * 160 / 1024;
  draw_number(g.cut, PBL_IF_ROUND_ELSE(100, 82) - in, PBL_IF_ROUND_ELSE(92, 84), PBL_IF_ROUND_ELSE(98, 108), INK, WHITE);
  if (ROUND) { plate(66, 134, 0, 24, 5, INK); draw_text(T->pieces, 100, 13, 23, DEG(-3), WHITE, 0); }
  else { draw_quad((const int16_t[4][2]){{132, 8}, {204, 2}, {204, 32}, {138, 38}}, 4, INK); draw_text(T->pieces, 169, 20, 23, DEG(-4), WHITE, 0); }
  int rank = g.cut >= 32 ? 3 : g.cut >= 24 ? 2 : g.cut >= 14 ? 1 : 0;
  draw_quad((const int16_t[4][2]){{-40, 152}, {240, 136}, {240, 172}, {-40, 190}}, 4, WHITE);
  draw_text(T->rank[rank], 100, 163, 34, DEG(-3.3), INK, 0);
  if (ROUND) {
    plate(62, 138, 184, 208, 6, INK); draw_text(number(g.score), 100, 197, 26, DEG(-3), WHITE, 0);
    draw_text(g.record ? T->record : T->again, 100, 222, 20, DEG(-3), INK, 0);
  } else {
    draw_quad((const int16_t[4][2]){{0, 194}, {120, 187}, {110, 222}, {0, 228}}, 4, INK);
    draw_text(number(g.score), 54, 208, 28, DEG(-3), WHITE, 0);
    draw_text(g.record ? T->record : T->again, 158, 205, 24, DEG(-3), INK, 0);
  }
}

static void update(Layer *layer, GContext *ctx) {
  if (!draw_begin(ctx)) return;
  switch (g.mode) {
    case TITLE: draw_title(); break;
    case PLAY: draw_play(); break;
    case TOTAL: draw_total(); break;
    case END: draw_end_screen(); break;
  }
  draw_end(ctx);
#ifdef PBL_ROUND
  if (g.mode == PLAY) {
    GRect b = layer_get_bounds(layer);
    graphics_context_set_fill_color(ctx, GColorWhite);
    graphics_fill_radial(ctx, b, GOvalScaleModeFitCircle, 9, 0, TRIG_MAX_ANGLE);
    graphics_context_set_fill_color(ctx, (GColor){.argb = g.left < 6000 ? RED : INK});
    graphics_fill_radial(ctx, b, GOvalScaleModeFitCircle, 9, 0, TRIG_MAX_ANGLE / 1000 * (clamp(g.left, 0, GAME_MS) / 30));
  }
#endif
}

// ---- rules

static void next_piece(void) {
  int k = g.n > 2 && g.last != WASABI && rand() % 6 == 0 ? WASABI : rand() % 5;
  if (k == g.last) k = (k + 1) % 5;
  g.last = k;
  memset(&g.p, 0, sizeof(g.p));
  g.p.kind = k; g.p.dir = rand() % 3; g.p.cut_dir = -1; g.p.side = g.n % 2 ? -1 : 1;
  g.p.win = k == WASABI ? 1000 : clamp(1700 - g.n * 30, 780, 1700);
  g.n++;
}

static void start(void) {
  memset(&g, 0, sizeof(g));
  g.mode = PLAY; g.left = GAME_MS; g.last = -1;
  next_piece();
}

static void hit_tuna(int32_t a, bool feel) {
  if (g.t < 250 || g.t >= TOTAL_MS) return;
  int i = g.tuna.count++ % 9;
  g.tuna.hit[i].a = a + (rand() % 31 - 15) * DEG(1); g.tuna.hit[i].x = rand() % 50 - 25; g.tuna.hit[i].y = rand() % 50 - 25;
  g.tuna.shake = g.tuna.count % 2 ? 6 : -6;
  if (feel) BUZZ(20);
}

static void cut(int dir) {
  if (g.mode == TOTAL) { hit_tuna(CUT[dir], true); return; }
  if (g.mode != PLAY || g.p.res || g.p.age < 100 || g.p.age > g.p.win) return;
  g.p.cut_dir = dir;
  if (g.p.kind == WASABI) {
    g.p.res = OUCH; g.p.sliced = true; g.combo = 0; g.left -= 3000; BUZZ(300);
  } else if (dir != g.p.dir) {
    g.p.res = CROOKED; g.combo = 0; BUZZ(120);
  } else {
    bool clean = g.p.age < g.p.win * 55 / 100;
    g.p.res = clean ? CLEAN : OK; g.p.sliced = true;
    g.combo++; g.cut++;
    g.score += (clean ? 100 : 50) * clamp(1 + g.combo / 5, 1, 4);
    if (clean && g.blade < BLADE) g.blade++;
    if (g.combo % 5 == 0) g.pal++;
    if (clean) BUZZ(25, 30, 25); else BUZZ(25);
  }
}

static void press(int dir) {
  if (g.mode == TITLE && dir == 1) start();
  else if (g.mode == END && dir == 1 && g.t > 700) start();
  else cut(dir);
}

static void step(int dt) {
  g.t += dt;
  if (g.mode == TOTAL) {
    g.tuna.shake = g.tuna.shake * 6 / 10;
    if (g.t > TOTAL_END_MS) {
      g.score += g.tuna.count * 100; g.cut++; g.blade = 0; g.pal++;
      g.mode = PLAY; next_piece();
    }
    return;
  }
  if (g.mode != PLAY) return;
  g.clock += dt; g.left -= dt; g.p.age += dt;
  if (g.p.res) {
    g.p.since += dt;
    if (g.p.since > 400 && g.left > 0) {
      if (g.blade >= BLADE) { g.mode = TOTAL; g.t = 0; memset(&g.tuna, 0, sizeof(g.tuna)); BUZZ(60, 60, 60, 60, 120); return; }
      next_piece();
    }
  } else if (g.p.age > g.p.win + (g.p.kind == WASABI ? 0 : 160)) {
    if (g.p.kind == WASABI) {
      g.p.res = SMART; g.combo++; g.score += 50;
      if (!s_wasabi_seen) { s_wasabi_seen = true; persist_write_bool(KEY_WASABI_SEEN, true); }
    } else { g.p.res = MISSED; g.combo = 0; }
  }
  if (g.left <= 0 && (!g.p.res || g.p.since > 350)) {
    g.record = g.score > s_best;
    if (g.record) { s_best = g.score; persist_write_int(KEY_BEST, s_best); }
    g.mode = END; g.t = 0; g.pal++;
    BUZZ(200);
  }
}

static void on_accel(AccelData *d, uint32_t n);
static void listen(bool on) { // the motion sensor runs only during the total slash
  static bool s_on;
  if (on == s_on) return;
  s_on = on;
  if (on) { accel_data_service_subscribe(2, on_accel); accel_service_set_sampling_rate(ACCEL_SAMPLING_50HZ); }
  else accel_data_service_unsubscribe();
}

static uint32_t now(void) { time_t s; uint16_t ms; time_ms(&s, &ms); return (uint32_t)s * 1000 + ms; }

#ifdef BOT // plays by itself, for tests and store pictures
static void bot(void) {
  static int wait;
  if (g.mode == TITLE && g.t > 5000) start();
  if (g.mode == TOTAL && ++wait % 4 == 0) hit_tuna(CUT[rand() % 3], false);
  if (g.mode == PLAY && g.p.kind != WASABI && g.p.age > 420) cut(g.p.dir);
}
#endif

static void tick(void *data) {
  s_timer = NULL;
  uint32_t t = now(); int dt = clamp((int)(t - s_last), 0, 100); s_last = t;
#ifdef BOT
  bot();
#endif
  step(dt);
  listen(g.mode == TOTAL);
  layer_mark_dirty(s_layer);
  // The title and the final score stand still, so the timer stops and the battery rests
  bool still = (g.mode == TITLE || g.mode == END) && g.t > 900;
#ifdef BOT
  still = false;
#endif
  if (!s_paused && !still) s_timer = app_timer_register(FRAME_MS, tick, NULL);
}
static void wake(void) {
  if (!s_timer && !s_paused) { s_last = now(); s_timer = app_timer_register(1, tick, NULL); }
}

// ---- input

static void on_button(ClickRecognizerRef r, void *ctx) {
  ButtonId b = click_recognizer_get_button_id(r);
  press(b == BUTTON_ID_UP ? 0 : b == BUTTON_ID_SELECT ? 1 : 2);
  wake();
}
static void clicks(void *ctx) {
  for (ButtonId b = BUTTON_ID_UP; b <= BUTTON_ID_DOWN; b++) window_raw_click_subscribe(b, on_button, NULL, NULL);
}

static void on_touch(const TouchEvent *e, void *ctx) {
  static int x0, y0; static bool down, moved;
  if (e->type == TouchEvent_Touchdown) { x0 = e->x; y0 = e->y; down = true; moved = false; return; }
  if (!down) return;
  int dx = e->x - x0, dy = e->y - y0;
  if (dx * dx + dy * dy > 32 * 32) {
    int dir = abs(dy) * 3 < abs(dx) ? 1 : (dx < 0) != (dy < 0) ? 0 : 2;
    if (g.mode == TOTAL) { cut(dir); x0 = e->x; y0 = e->y; }
    else if (!moved) cut(dir);
    moved = true;
  }
  if (e->type == TouchEvent_Liftoff) {
    down = false;
    if (!moved && (g.mode == TITLE || g.mode == END)) press(1);
  }
  wake();
}

// During the total slash, shaking the wrist strikes too
static void on_accel(AccelData *d, uint32_t n) {
  static AccelData old; static uint64_t last;
  for (uint32_t i = 0; i < n; i++) {
    int j = abs(d[i].x - old.x) + abs(d[i].y - old.y) + abs(d[i].z - old.z);
    bool known = old.timestamp && d[i].timestamp - old.timestamp < 200;
    old = d[i];
    if (g.mode == TOTAL && known && !d[i].did_vibrate && j > 1500 && d[i].timestamp - last > 110) {
      last = d[i].timestamp; hit_tuna(CUT[rand() % 3], false);
    }
  }
}

static void on_focus(bool in) { // a notification pauses the game
  s_paused = !in;
  if (in) {
    if (g.mode == PLAY && !g.p.res) g.p.age = 0; // the piece comes in again, with all its time
    wake();
  } else {
    listen(false);
    if (s_timer) { app_timer_cancel(s_timer); s_timer = NULL; }
  }
}

// ---- life cycle

static void load(Window *w) {
  Layer *root = window_get_root_layer(w);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, update);
  layer_add_child(root, s_layer);
}
static void unload(Window *w) { layer_destroy(s_layer); }

int main(void) {
  srand(time(NULL));
  if (!strncmp(i18n_get_system_locale(), "it", 2)) T = &IT;
  s_best = persist_read_int(KEY_BEST); s_wasabi_seen = persist_read_bool(KEY_WASABI_SEEN);
  s_window = window_create();
  window_set_background_color(s_window, (GColor){.argb = MEL});
  window_set_window_handlers(s_window, (WindowHandlers){.load = load, .unload = unload});
  window_set_click_config_provider(s_window, clicks);
  window_set_touch_bridge_disabled(s_window, true);
  window_stack_push(s_window, true);
  touch_service_subscribe(on_touch, NULL);
  app_focus_service_subscribe_handlers((AppFocusHandlers){.did_focus = on_focus, .will_focus = NULL});
  wake();
  app_event_loop();
  listen(false); touch_service_unsubscribe(); app_focus_service_unsubscribe();
  window_destroy(s_window);
}
