#include <pebble.h>
#include "countdown.h"

// Test hook: build with -DFAKE_* via test copy only. Shipping build uses real time.
#ifdef FAKE_TIME
static time_t now_time(void) { struct tm t = { .tm_year = FAKE_YEAR - 1900, .tm_mon = FAKE_MON - 1, .tm_mday = FAKE_DAY, .tm_hour = FAKE_HOUR, .tm_min = FAKE_MIN, .tm_isdst = -1 }; return mktime(&t); }
#else
static time_t now_time(void) { return time(NULL); }
#endif

// ---------- palette ----------
#define COL_BG      GColorOxfordBlue
#define COL_TIME    GColorWhite
#define COL_GOLD    GColorYellow
#define COL_RED     GColorDarkCandyAppleRed
#define COL_PILL_TX GColorWhite
#define COL_GREEN   GColorIslamicGreen
#define COL_SUB     GColorCeleste

// ---------- layout (per shape) ----------
#if defined(PBL_ROUND)
  #define Y_DATE     16
  #define Y_TIME     32
  #define Y_PILL    112
  #define H_PILL     58
  #define W_PILL    188
  #define Y_SUB     172
  #define STAR_CY   214
  #define Y_TREE    236   // trunk base
  #define BAT_W      90
  #define BAT_Y     242
#else
  #define Y_DATE      0
  #define Y_TIME     16
  #define STAR_CY   181
  #define Y_PILL     88
  #define H_PILL     54
  #define W_PILL    184
  #define Y_SUB     143
  #define Y_TREE    210   // trunk base
  #define BAT_W     150
  #define BAT_Y     214
#endif
#define BAT_H 8
#if defined(PBL_ROUND)
  #define AMPM_INSET 28
  #define TIME_SHIFT 6
#else
  #define AMPM_INSET 4
  #define TIME_SHIFT 13
#endif
#if defined(PBL_ROUND)
  #define NUM_UP 9
#else
  #define NUM_UP 11
#endif
#define DAYS_DY 27

static Window *s_window;
static Layer *s_canvas;

static char s_time[8];
static char s_ampm[3];
static char s_date[16];
static Countdown s_cd;
static int s_batt = 100;
static bool s_charging = false;

static GPath *s_star;
static GFont s_f_time, s_f_num, s_f_label, s_f_text, s_f_small;

// ---------- snow ----------
#define NUM_FLAKES   44
#define SNOW_MS      4000
#define FRAME_MS     55
#define SNOW_FRAMES  (SNOW_MS / FRAME_MS)
#define SPAWN_FRAMES (SNOW_FRAMES - 22)

typedef struct { int16_t x, y; uint8_t vy, size; uint16_t phase; uint8_t amp; } Flake;
static Flake s_flakes[NUM_FLAKES];
static AppTimer *s_snow_timer;
static int s_snow_frame;
static bool s_snowing;
static uint32_t s_seed = 12345;

static uint32_t rnd(void) { s_seed = s_seed * 1664525u + 1013904223u; return s_seed >> 8; }

static void flake_init(Flake *f, int w, int h, bool anywhere) {
  f->x = rnd() % w;
  f->y = anywhere ? (int)(rnd() % (h * 8 / 10)) - 20 : -(int)(rnd() % 20) - 4;
  f->vy = 2 + rnd() % 4;
  f->size = 1 + rnd() % 3;
  f->phase = rnd() % TRIG_MAX_ANGLE;
  f->amp = 3 + rnd() % 8;
}

static void snow_tick(void *ctx) {
  s_snow_timer = NULL;
  GRect b = layer_get_bounds(s_canvas);
  s_snow_frame++;
  if (s_snow_frame >= SNOW_FRAMES) {
    s_snowing = false;
    layer_mark_dirty(s_canvas);
    return;
  }
  for (int i = 0; i < NUM_FLAKES; i++) {
    Flake *f = &s_flakes[i];
    f->y += f->vy + (f->size > 2 ? 1 : 0);
    f->phase += 2600 + f->size * 400;
    if (f->y > b.size.h + 6 && s_snow_frame < SPAWN_FRAMES) flake_init(f, b.size.w, b.size.h, false);
  }
  layer_mark_dirty(s_canvas);
  s_snow_timer = app_timer_register(FRAME_MS, snow_tick, NULL);
}

static void snow_start(void) {
  GRect b = layer_get_bounds(s_canvas);
  s_snow_frame = 0;
  if (s_snowing && s_snow_timer) return;  // already running; frame counter was extended
  for (int i = 0; i < NUM_FLAKES; i++) flake_init(&s_flakes[i], b.size.w, b.size.h, true);
  s_snowing = true;
  s_snow_timer = app_timer_register(FRAME_MS, snow_tick, NULL);
}

static void tap_handler(AccelAxisType axis, int32_t direction) { snow_start(); }

// ---------- data ----------
static void update_data(void) {
  time_t now = now_time();
  struct tm *t = localtime(&now);
  static const char *DOW[] = {"SUN","MON","TUE","WED","THU","FRI","SAT"};
  static const char *MON[] = {"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};
  snprintf(s_date, sizeof(s_date), "%s %s %d", DOW[t->tm_wday], MON[t->tm_mon], t->tm_mday);
  if (clock_is_24h_style()) {
    snprintf(s_time, sizeof(s_time), "%02d:%02d", t->tm_hour, t->tm_min);
    s_ampm[0] = 0;
  } else {
    int h = t->tm_hour % 12; if (h == 0) h = 12;
    snprintf(s_time, sizeof(s_time), "%d:%02d", h, t->tm_min);
    snprintf(s_ampm, sizeof(s_ampm), "%s", t->tm_hour < 12 ? "AM" : "PM");
  }
  s_cd = countdown_compute(now);
}

static void tick_handler(struct tm *tick_time, TimeUnits units) {
  update_data();
  layer_mark_dirty(s_canvas);
}

static void battery_handler(BatteryChargeState st) {
  s_batt = st.charge_percent;
  s_charging = st.is_charging;
  layer_mark_dirty(s_canvas);
}

// ---------- drawing helpers ----------
typedef struct { const char *text; GFont font; GColor color; int dy; } Seg;

static void draw_row(GContext *ctx, Seg *s, int n, int cx, int top, int h) {
  int ws[4], total = 0, gap = 5;
  for (int i = 0; i < n; i++) {
    GSize sz = graphics_text_layout_get_content_size(s[i].text, s[i].font, GRect(0, 0, 400, 100), GTextOverflowModeWordWrap, GTextAlignmentLeft);
    ws[i] = sz.w; total += sz.w;
  }
  total += gap * (n - 1);
  int x = cx - total / 2;
  for (int i = 0; i < n; i++) {
    graphics_context_set_text_color(ctx, s[i].color);
    graphics_draw_text(ctx, s[i].text, s[i].font, GRect(x, top + s[i].dy, ws[i] + 8, h), GTextOverflowModeFill, GTextAlignmentLeft, NULL);
    x += ws[i] + gap;
  }
}

// Star of Bethlehem: four tapered rays (longest pointing down), pale diagonal glints,
// warm-white heart, golden rays, faint halo. Centered at (cx, cy).
static void draw_star(GContext *ctx, int cx, int cy) {
  graphics_context_set_fill_color(ctx, GColorDukeBlue);
  graphics_fill_circle(ctx, GPoint(cx, cy), 6);
  graphics_context_set_stroke_color(ctx, GColorPastelYellow);
  graphics_context_set_stroke_width(ctx, 1);
  for (int sx = -1; sx <= 1; sx += 2) for (int sy = -1; sy <= 1; sy += 2)
    graphics_draw_line(ctx, GPoint(cx + sx * 3, cy + sy * 3), GPoint(cx + sx * 9, cy + sy * 9));
  graphics_context_set_fill_color(ctx, GColorYellow);
  gpath_move_to(s_star, GPoint(cx, cy));
  gpath_draw_filled(ctx, s_star);
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_circle(ctx, GPoint(cx, cy), 4);
}

static void draw_battery(GContext *ctx, int cx, int y, int w) {
  int x = cx - w / 2;
  GColor c = s_charging ? GColorCyan : (s_batt >= 50 ? GColorGreen : (s_batt >= 20 ? GColorYellow : GColorRed));
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(x, y, w, BAT_H), 4, GCornersAll);
  int fw = (w - 4) * s_batt / 100;
  if (fw < 3) fw = 3;
  graphics_context_set_fill_color(ctx, c);
  graphics_fill_rect(ctx, GRect(x + 2, y + 2, fw, BAT_H - 4), 2, GCornersAll);
  graphics_context_set_stroke_color(ctx, GColorLightGray);
  graphics_draw_round_rect(ctx, GRect(x, y, w, BAT_H), 4);
}

static void draw_static_snow(GContext *ctx, GRect b) {
  static const int16_t P[][2] = { {90,400},{60,480},{25,560},{110,610},{40,700},{80,780},
                                  {910,420},{940,520},{885,600},{960,660},{900,730},{930,800},{850,770} };
  graphics_context_set_fill_color(ctx, GColorWhite);
  for (unsigned i = 0; i < sizeof(P)/sizeof(P[0]); i++) {
    int x = b.size.w * P[i][0] / 1000, y = b.size.h * P[i][1] / 1000;
    graphics_fill_rect(ctx, GRect(x, y, (i % 3 == 0) ? 3 : 2, (i % 3 == 0) ? 3 : 2), 0, GCornerNone);
  }
}

static void draw_flakes(GContext *ctx) {
  graphics_context_set_fill_color(ctx, GColorWhite);
  for (int i = 0; i < NUM_FLAKES; i++) {
    Flake *f = &s_flakes[i];
    int x = f->x + (sin_lookup(f->phase) * f->amp) / TRIG_MAX_RATIO;
    if (f->size == 1) graphics_fill_rect(ctx, GRect(x, f->y, 2, 2), 0, GCornerNone);
    else graphics_fill_circle(ctx, GPoint(x, f->y), f->size);
  }
}

static void canvas_update(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  int cx = b.size.w / 2;

  graphics_context_set_fill_color(ctx, COL_BG);
  graphics_fill_rect(ctx, b, 0, GCornerNone);
  draw_static_snow(ctx, b);

  // date
  graphics_context_set_text_color(ctx, COL_GOLD);
  graphics_draw_text(ctx, s_date, s_f_text,
                     GRect(0, Y_DATE, b.size.w, 28), GTextOverflowModeFill, GTextAlignmentCenter, NULL);

  // time (big)
  graphics_context_set_text_color(ctx, COL_TIME);
  graphics_draw_text(ctx, s_time, s_f_time,
                     GRect(s_ampm[0] ? -TIME_SHIFT : 0, Y_TIME, b.size.w, 76), GTextOverflowModeFill, GTextAlignmentCenter, NULL);
  if (s_ampm[0]) {
    graphics_context_set_text_color(ctx, COL_GOLD);
    graphics_draw_text(ctx, s_ampm, s_f_small,
                       GRect(0, Y_TIME + 46, b.size.w - AMPM_INSET, 16), GTextOverflowModeFill, GTextAlignmentRight, NULL);
  }

  // countdown pill
  GRect pill = GRect(cx - W_PILL / 2, Y_PILL, W_PILL, H_PILL);
  graphics_context_set_fill_color(ctx, COL_GOLD);
  graphics_fill_rect(ctx, pill, 12, GCornersAll);
  graphics_context_set_fill_color(ctx, COL_RED);
  graphics_fill_rect(ctx, GRect(pill.origin.x + 2, pill.origin.y + 2, pill.size.w - 4, pill.size.h - 4), 10, GCornersAll);

  GFont big = s_f_num;
  GFont huge = s_f_num;
  GFont lab = s_f_label;
  char n1[8], n2[8], sub[28];
  sub[0] = 0;
  if (s_cd.kind == CD_DAYS) {
    snprintf(n1, sizeof(n1), "%d", s_cd.days);
    Seg seg[2] = { {n1, huge, COL_PILL_TX, 0}, {s_cd.days == 1 ? "DAY" : "DAYS", lab, COL_PILL_TX, DAYS_DY} };
    draw_row(ctx, seg, 2, cx, Y_PILL - NUM_UP, H_PILL);
    snprintf(sub, sizeof(sub), "+ %d %s to Christmas", s_cd.hours, s_cd.hours == 1 ? "hr" : "hrs");
  } else if (s_cd.kind == CD_EVE) {
    snprintf(n1, sizeof(n1), "%d", s_cd.hours);
    snprintf(n2, sizeof(n2), "%d", s_cd.minutes);
    Seg seg[4] = { {n1, big, COL_PILL_TX, 0}, {"h", lab, COL_PILL_TX, DAYS_DY}, {n2, big, COL_PILL_TX, 0}, {"m", lab, COL_PILL_TX, DAYS_DY} };
    draw_row(ctx, seg, 4, cx, Y_PILL - NUM_UP, H_PILL);
    snprintf(sub, sizeof(sub), "Christmas Eve!");
  } else {
    graphics_context_set_text_color(ctx, COL_PILL_TX);
    graphics_draw_text(ctx, "Merry Christmas!", s_f_text,
                       GRect(pill.origin.x + 2, pill.origin.y + 13, pill.size.w - 4, pill.size.h - 13),
                       GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
  }
    if (sub[0]) {
    graphics_context_set_text_color(ctx, COL_SUB);
    graphics_draw_text(ctx, sub, s_f_small,
                       GRect(0, Y_SUB, b.size.w, 22), GTextOverflowModeFill, GTextAlignmentCenter, NULL);
  }

  draw_star(ctx, cx, STAR_CY);
  draw_battery(ctx, cx, BAT_Y, BAT_W);
  if (s_snowing) draw_flakes(ctx);
}

// ---------- window ----------
static void window_load(Window *w) {
  Layer *root = window_get_root_layer(w);
  GRect b = layer_get_bounds(root);
  s_canvas = layer_create(b);
  layer_set_update_proc(s_canvas, canvas_update);
  layer_add_child(root, s_canvas);

  static GPoint st[] = {{0,-15},{3,-3},{15,0},{3,3},{0,26},{-3,3},{-15,0},{-3,-3}};
  static GPathInfo is = {8, st};
  s_star = gpath_create(&is);
  s_f_time  = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_TIME_64));
  s_f_num   = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_NUM_56));
  s_f_label = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_LABEL_26));
  s_f_text  = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_TEXT_22));
  s_f_small = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_TEXT_18));
  update_data();
  BatteryChargeState st0 = battery_state_service_peek();
  s_batt = st0.charge_percent; s_charging = st0.is_charging;
}

static void window_unload(Window *w) {
  gpath_destroy(s_star);
  fonts_unload_custom_font(s_f_time); fonts_unload_custom_font(s_f_num); fonts_unload_custom_font(s_f_label);
  fonts_unload_custom_font(s_f_text); fonts_unload_custom_font(s_f_small);
  layer_destroy(s_canvas);
}

static void init(void) {
  s_window = window_create();
  window_set_background_color(s_window, COL_BG);
  window_set_window_handlers(s_window, (WindowHandlers){ .load = window_load, .unload = window_unload });
  window_stack_push(s_window, true);
  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
  battery_state_service_subscribe(battery_handler);
  accel_tap_service_subscribe(tap_handler);
}

static void deinit(void) {
  accel_tap_service_unsubscribe();
  battery_state_service_unsubscribe();
  tick_timer_service_unsubscribe();
  if (s_snow_timer) { app_timer_cancel(s_snow_timer); s_snow_timer = NULL; }
  s_snowing = false;
  window_destroy(s_window);
}

int main(void) { init(); app_event_loop(); deinit(); }
