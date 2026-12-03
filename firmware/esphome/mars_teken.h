#pragma once
// M.A.R.S. 14 - drawing helpers for the instrument screens (3.2, 4.2, 4.7, 4.8, 4.11, 4.12).
// Each instrument draws on an LVGL canvas (RGB565, buffer in PSRAM). The parts that never change (scales,
// ticks, numbers) are drawn once and kept as a copy; every frame starts from that copy, then the moving
// parts are drawn on top. Included in main.cpp via esphome: includes.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "esp_heap_caps.h"
#include "esp_system.h"   // esp_reset_reason(): warm restart (MODI, OTA) vs. switched on (SHT45 correction)
#include "lvgl.h"

namespace mt {

// fonts (set once at boot from the ESPHome fonts: id(f15)->get_lv_font() ...)
inline const lv_font_t *F12 = nullptr, *F15 = nullptr, *F18 = nullptr, *F24 = nullptr, *F30 = nullptr,
                       *F44 = nullptr;

// LCARS colours (same as the generator)
constexpr uint32_t OR = 0xFF9900, PE = 0xFFCC99, LI = 0xCC99CC, BL = 0x9999FF, RD = 0xCC6666, ZW = 0x000000,
                   PANEEL = 0x1C1C26, GROEN = 0x66CC66, GRIJS = 0x555566, WIT = 0xFFFFFF, DONKER = 0x2A2A38;

constexpr float RAD = 0.01745329f;

inline lv_color_t C(uint32_t h) { return lv_color_hex(h); }

inline void komma(char *b) {
  for (char *p = b; *p; p++)
    if (*p == '.')
      *p = ',';
}

// ---------------------------------------------------------------- drawing on a canvas
struct Doek {
  lv_obj_t *obj;
  lv_layer_t layer;
  bool open = false;

  explicit Doek(lv_obj_t *o) : obj(o) {}
  void begin() {
    lv_canvas_init_layer(this->obj, &this->layer);
    this->open = true;
  }
  void end() {
    if (this->open)
      lv_canvas_finish_layer(this->obj, &this->layer);
    this->open = false;
  }
  ~Doek() { this->end(); }

  void lijn(float x1, float y1, float x2, float y2, uint32_t k, int w = 2, bool rond = false,
            lv_opa_t opa = LV_OPA_COVER) {
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1.x = x1;
    d.p1.y = y1;
    d.p2.x = x2;
    d.p2.y = y2;
    d.color = C(k);
    d.width = w;
    d.opa = opa;
    d.round_start = d.round_end = rond;
    lv_draw_line(&this->layer, &d);
  }
  // angles in degrees, 0 = to the right, clockwise (screen y points down)
  void boog(int cx, int cy, int r, int w, float a0, float a1, uint32_t k, bool rond = false,
            lv_opa_t opa = LV_OPA_COVER) {
    if (a1 < a0)
      std::swap(a0, a1);
    if (a1 - a0 < 0.3f)
      return;
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.center.x = cx;
    d.center.y = cy;
    d.radius = r;
    d.width = w;
    d.start_angle = a0;
    d.end_angle = a1;
    d.color = C(k);
    d.opa = opa;
    d.rounded = rond;
    lv_draw_arc(&this->layer, &d);
  }
  void rect(int x, int y, int w, int h, uint32_t k, int r = 0, lv_opa_t opa = LV_OPA_COVER) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = C(k);
    d.bg_opa = opa;
    d.radius = r;
    lv_area_t a = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(&this->layer, &d, &a);
  }
  void rand(int x, int y, int w, int h, uint32_t k, int bw, int r = 0) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_TRANSP;
    d.border_color = C(k);
    d.border_width = bw;
    d.border_opa = LV_OPA_COVER;
    d.radius = r;
    lv_area_t a = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(&this->layer, &d, &a);
  }
  void cirkel(int cx, int cy, int r, uint32_t k, lv_opa_t opa = LV_OPA_COVER) {
    this->rect(cx - r, cy - r, 2 * r + 1, 2 * r + 1, k, LV_RADIUS_CIRCLE, opa);
  }
  void ring(int cx, int cy, int r, uint32_t k, int bw) { this->rand(cx - r, cy - r, 2 * r + 1, 2 * r + 1, k, bw, LV_RADIUS_CIRCLE); }
  void drie(float x1, float y1, float x2, float y2, float x3, float y3, uint32_t k, lv_opa_t opa = LV_OPA_COVER) {
    lv_draw_triangle_dsc_t d;
    lv_draw_triangle_dsc_init(&d);
    d.p[0].x = x1;
    d.p[0].y = y1;
    d.p[1].x = x2;
    d.p[1].y = y2;
    d.p[2].x = x3;
    d.p[2].y = y3;
    d.color = C(k);
    d.opa = opa;
    lv_draw_triangle(&this->layer, &d);
  }
  // text in a box of width w starting at x (al: LEFT / CENTER / RIGHT), y = top of the text
  void tekst(int x, int y, int w, const char *t, const lv_font_t *f, uint32_t k,
             lv_text_align_t al = LV_TEXT_ALIGN_LEFT, lv_opa_t opa = LV_OPA_COVER) {
    if (f == nullptr)
      return;
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = f;
    d.color = C(k);
    d.opa = opa;
    d.align = al;
    d.text = t;
    d.text_local = 1;   // draw tasks run at finish: let LVGL copy the text
    int h = lv_font_get_line_height(f);
    lv_area_t a = {x, y, x + w - 1, y + h};
    lv_draw_label(&this->layer, &d, &a);
  }
  // text centred on (cx, cy)
  void midden(int cx, int cy, const char *t, const lv_font_t *f, uint32_t k, lv_opa_t opa = LV_OPA_COVER) {
    if (f == nullptr)
      return;
    int h = lv_font_get_line_height(f);
    this->tekst(cx - 100, cy - h / 2, 200, t, f, k, LV_TEXT_ALIGN_CENTER, opa);
  }
  // point at angle a (degrees, 0 = right, clockwise) and radius r around (cx, cy)
  static float px(float cx, float r, float a) { return cx + r * cosf(a * RAD); }
  static float py(float cy, float r, float a) { return cy + r * sinf(a * RAD); }
  void straal(float cx, float cy, float r0, float r1, float a, uint32_t k, int w = 2, bool rond = false,
              lv_opa_t opa = LV_OPA_COVER) {
    this->lijn(px(cx, r0, a), py(cy, r0, a), px(cx, r1, a), py(cy, r1, a), k, w, rond, opa);
  }
};

// ---------------------------------------------------------------- fixed background, kept as a copy
struct Achtergrond {
  uint16_t *kopie = nullptr;
  size_t bytes = 0;
  bool klaar = false;
};

// Start a frame: if the background was saved, copy it into the canvas and return true. Otherwise clear the
// canvas and return false: the caller draws the background, then calls bewaar().
inline bool begin_frame(lv_obj_t *c, Achtergrond &bg, uint32_t kleur = ZW) {
  lv_draw_buf_t *db = lv_canvas_get_draw_buf(c);
  if (db == nullptr)
    return false;
  if (bg.klaar) {
    memcpy(db->data, bg.kopie, bg.bytes);
    return true;
  }
  lv_canvas_fill_bg(c, C(kleur), LV_OPA_COVER);
  return false;
}
inline void bewaar(lv_obj_t *c, Achtergrond &bg) {
  lv_draw_buf_t *db = lv_canvas_get_draw_buf(c);
  if (db == nullptr)
    return;
  bg.bytes = db->data_size;
  if (bg.kopie == nullptr)
    bg.kopie = (uint16_t *) heap_caps_malloc(bg.bytes, MALLOC_CAP_SPIRAM);
  if (bg.kopie == nullptr)
    return;
  memcpy(bg.kopie, db->data, bg.bytes);
  bg.klaar = true;
}

// direct pixel work (fast traces): RGB565 buffer of the canvas
struct Pixels {
  uint16_t *p = nullptr;
  int stride = 0, w = 0, h = 0;
  explicit Pixels(lv_obj_t *c) {
    lv_draw_buf_t *db = lv_canvas_get_draw_buf(c);
    if (db == nullptr)
      return;
    this->p = (uint16_t *) db->data;
    this->stride = db->header.stride / 2;
    this->w = db->header.w;
    this->h = db->header.h;
  }
  static uint16_t k565(uint32_t h) { return lv_color_to_u16(lv_color_hex(h)); }
  void zet(int x, int y, uint16_t k) {
    if (x >= 0 && y >= 0 && x < this->w && y < this->h)
      this->p[y * this->stride + x] = k;
  }
  // vertical run from y0 to y1 (inclusive), 2 px wide
  void vlijn(int x, int y0, int y1, uint16_t k) {
    if (y0 > y1)
      std::swap(y0, y1);
    for (int y = y0; y <= y1; y++) {
      this->zet(x, y, k);
      this->zet(x + 1, y, k);
    }
  }
};

// ================================================================ 4.2 HOEKMETER
// Protractor: half circle -90..+90 degrees, a beam that tilts with M.A.R.S., the angle as a coloured sector,
// snap marks at 0 / 45 / 90 degrees, readout with slope % and 1:n ratio underneath.
struct HoekStaat {
  Achtergrond bg;
  float laatst = 999;
  int vlag = -1;
};

inline void teken_hoek(lv_obj_t *c, HoekStaat &s, float h, bool rel, bool plat, bool vast) {
  const int W = 392, CX = 196, CY = 178, R = 168;
  int vlag = rel + 2 * plat + 4 * vast;
  if (fabsf(h - s.laatst) < 0.05f && s.bg.klaar && vlag == s.vlag)
    return;
  s.laatst = h;
  s.vlag = vlag;
  Doek d(c);
  if (!begin_frame(c, s.bg)) {
    d.begin();
    d.boog(CX, CY, R - 13, 26, 180, 360, PANEEL);
    for (int g = -90; g <= 90; g++) {
      float a = 270 + g;
      int len = g % 10 == 0 ? 16 : g % 5 == 0 ? 10 : 5;
      uint32_t k = g % 10 == 0 ? PE : g % 5 == 0 ? LI : GRIJS;
      d.straal(CX, CY, R - len, R, a, k, g % 10 == 0 ? 2 : 1);
    }
    for (int g = -90; g <= 90; g += 30) {
      char b[8];
      snprintf(b, sizeof(b), "%d", abs(g));
      float a = 270 + (g == 90 ? 82 : g == -90 ? -82 : g);   // 90 would sit on the beam: a bit higher
      d.midden((int) Doek::px(CX, R - 34, a), (int) Doek::py(CY, R - 34, a), b, F15, OR);
    }
    d.boog(CX, CY, R + 3, 2, 180, 360, OR);
    d.boog(CX, CY, 56, 1, 180, 360, DONKER);
    d.boog(CX, CY, 104, 1, 180, 360, DONKER);
    d.lijn(CX - R - 4, CY, CX + R + 4, CY, GRIJS, 1);   // the edge of M.A.R.S. (reference)
    d.end();
    bewaar(c, s.bg);
  }
  d.begin();
  float hv = std::max(-90.0f, std::min(90.0f, h));
  bool nul = fabsf(h) < 0.2f, lood = fabsf(fabsf(h) - 90.0f) < 0.2f, schuin = fabsf(fabsf(h) - 45.0f) < 0.2f;
  uint32_t k = vast ? 0xFFCC99 : (nul || lood || schuin) ? GROEN : OR;
  // coloured sector between 0 and the angle
  d.boog(CX, CY, 132, 22, std::min(270.0f, 270 - hv), std::max(270.0f, 270 - hv), k, false, 90);
  // snap marks: light up when the angle is on them
  const int snap[5] = {-90, -45, 0, 45, 90};
  for (int i = 0; i < 5; i++) {
    float a = 270 - snap[i];
    bool op = fabsf(h - snap[i]) < 0.2f;
    float x = Doek::px(CX, R + 12, a), y = Doek::py(CY, R + 12, a);
    if (y > CY + 2)
      y = CY + 2;
    d.cirkel((int) x, (int) y, op ? 6 : 3, op ? GROEN : GRIJS);
  }
  // the beam through the centre (perpendicular to the plumb line): tilts with M.A.R.S.
  float a = hv;   // beam angle on screen: 0 = horizontal, positive = clockwise visual tilt
  d.lijn(Doek::px(CX, -R + 6, -a), Doek::py(CY, -R + 6, -a), Doek::px(CX, R - 6, -a), Doek::py(CY, R - 6, -a), k, 5,
         true);
  d.straal(CX, CY, 0, R - 22, 270 - a, k, 3, true);   // pointer to the scale
  d.drie(Doek::px(CX, R - 4, 270 - a), Doek::py(CY, R - 4, 270 - a), Doek::px(CX, R - 22, 270 - a - 3),
         Doek::py(CY, R - 22, 270 - a - 3), Doek::px(CX, R - 22, 270 - a + 3), Doek::py(CY, R - 22, 270 - a + 3), k);
  d.cirkel(CX, CY, 9, k);
  d.cirkel(CX, CY, 4, ZW);
  // readout under the centre
  char b[40];
  snprintf(b, sizeof(b), "%+.1f°", h);
  komma(b);
  d.tekst(0, CY + 6, W, b, F44, k, LV_TEXT_ALIGN_CENTER);
  float pct = fabsf(h) < 89.0f ? tanf(h * RAD) * 100.0f : NAN;
  if (!std::isnan(pct)) {
    snprintf(b, sizeof(b), "%.1f %%", pct);
    komma(b);
    d.tekst(4, CY + 14, 110, "HELLING", F12, PE);
    d.tekst(4, CY + 30, 110, b, F24, LI);
    if (fabsf(pct) >= 0.05f) {
      snprintf(b, sizeof(b), "1 : %.0f", 100.0f / fabsf(pct));
      d.tekst(W - 114, CY + 14, 110, "VERHOUDING", F12, PE, LV_TEXT_ALIGN_RIGHT);
      d.tekst(W - 114, CY + 30, 110, b, F24, LI, LV_TEXT_ALIGN_RIGHT);
    }
  }
  d.tekst(4, 0, 180, plat ? "PLAT · LENGTE" : "RECHTOP · ONDERRAND", F12, GRIJS);
  const char *t = vast ? "VASTGEHOUDEN" : nul ? (rel ? "GELIJK AAN NUL" : "WATERPAS") : lood ? "HAAKS / LOOD"
                  : schuin ? "45° · VERSTEK" : (rel ? "RELATIEF T.O.V. NUL" : "ABSOLUUT");
  d.tekst(W - 184, 0, 180, t, F12, (nul || lood || schuin) ? GROEN : GRIJS, LV_TEXT_ALIGN_RIGHT);
  d.end();
  lv_obj_invalidate(c);
}

// ================================================================ 4.8 TRILLING in three directions
// Three scrolling traces (X, Y, Z: deviation from the slow average, autoscaled) with RMS per axis, and an
// isometric 3D view of the vibration: a box whose sides are the RMS in each direction.
constexpr int TR3_N = 270;   // samples on screen (50 per second -> 5.4 s)
struct TrilStaat {
  Achtergrond bg;
  float buf[3][TR3_N] = {};
  int kop = 0;
  float dc[3] = {0, 0, -1};
  bool dc_ok = false;
  float som[3] = {0, 0, 0};
  int n = 0;
  float rms[3] = {0, 0, 0};
  float piek = 0;
  int kruis[3] = {0, 0, 0};   // zero crossings in the RMS window -> frequency estimate
  float hz[3] = {0, 0, 0};
  float vorig[3] = {0, 0, 0};
};
constexpr uint32_t AS_K[3] = {0xFF7744, 0x66CC66, 0x7799FF};   // X red-orange, Y green, Z blue
inline const char *AS_N[3] = {"X", "Y", "Z"};

// one sample (g); returns true every 0.5 s (new RMS)
inline bool tril_meet(TrilStaat &s, float ax, float ay, float az) {
  float v[3] = {ax, ay, az};
  if (!s.dc_ok) {
    for (int i = 0; i < 3; i++)
      s.dc[i] = v[i];
    s.dc_ok = true;
  }
  for (int i = 0; i < 3; i++) {
    s.dc[i] += 0.02f * (v[i] - s.dc[i]);
    float d = v[i] - s.dc[i];
    s.buf[i][s.kop] = d;
    s.som[i] += d * d;
    if ((d > 0) != (s.vorig[i] > 0))
      s.kruis[i]++;
    s.vorig[i] = d;
    if (fabsf(d) > s.piek)
      s.piek = fabsf(d);
  }
  s.kop = (s.kop + 1) % TR3_N;
  if (++s.n < 25)
    return false;
  for (int i = 0; i < 3; i++) {
    s.rms[i] = sqrtf(s.som[i] / s.n);
    s.hz[i] = s.kruis[i] / 2.0f / 0.5f;   // crossings per 0.5 s -> Hz
    s.som[i] = 0;
    s.kruis[i] = 0;
  }
  s.n = 0;
  return true;
}

inline void teken_tril(lv_obj_t *c, TrilStaat &s) {
  const int GW = 272, SH = 82;   // graph width, strip height (3 strips)
  const int RX = GW + 8;         // right panel x
  Doek d(c);
  if (!begin_frame(c, s.bg)) {
    d.begin();
    for (int i = 0; i < 3; i++) {
      int y0 = i * (SH + 2);
      d.rect(0, y0, GW, SH, PANEEL, 6);
      d.lijn(18, y0 + SH / 2, GW - 2, y0 + SH / 2, DONKER, 1);
      d.rect(0, y0, 16, SH, AS_K[i], 6);
      d.tekst(0, y0 + SH / 2 - 9, 16, AS_N[i], F15, ZW, LV_TEXT_ALIGN_CENTER);
    }
    d.end();
    bewaar(c, s.bg);
  }
  d.begin();
  // per strip: scale (shared autoscale per axis) + RMS + frequency
  float schaal[3];
  char b[40];
  for (int i = 0; i < 3; i++) {
    float m = 0.002f;
    for (int j = 0; j < TR3_N; j++)
      m = std::max(m, fabsf(s.buf[i][j]));
    // round the scale up to 1-2-5 steps
    float st[] = {0.002f, 0.005f, 0.01f, 0.02f, 0.05f, 0.1f, 0.2f, 0.5f, 1, 2, 4};
    float sc = 4;
    for (float v : st)
      if (m <= v) {
        sc = v;
        break;
      }
    schaal[i] = sc;
    int y0 = i * (SH + 2);
    snprintf(b, sizeof(b), "±%g G", sc);
    komma(b);
    d.tekst(GW - 70, y0 + 2, 66, b, F12, GRIJS, LV_TEXT_ALIGN_RIGHT);
    snprintf(b, sizeof(b), "%.3f", s.rms[i]);
    komma(b);
    d.tekst(22, y0 + 2, 80, b, F15, AS_K[i]);
    if (s.rms[i] > 0.003f && s.hz[i] > 0.4f) {
      snprintf(b, sizeof(b), "≈%.0f HZ", s.hz[i]);
      d.tekst(22, y0 + SH - 18, 80, b, F12, PE);
    }
  }
  // isometric 3D view: box with sides proportional to RMS (log scale), axes X right-down, Y left-down, Z up
  int ox = RX + 56, oy = 128;
  float L = 46;
  auto lg = [](float v) { return v <= 0.001f ? 0.0f : std::min(1.0f, (log10f(v) + 3.0f) / 3.0f); };
  float lx = lg(s.rms[0]) * L, ly = lg(s.rms[1]) * L, lz = lg(s.rms[2]) * L;
  const float c30 = 0.866f, s30 = 0.5f;
  // axis directions on screen
  float xv[2] = {c30, s30}, yv[2] = {-c30, s30}, zv[2] = {0, -1};
  for (int i = 0; i < 3; i++) {
    float *v = i == 0 ? xv : i == 1 ? yv : zv;
    d.lijn(ox, oy, ox + v[0] * L, oy + v[1] * L, DONKER, 2);
    d.tekst((int) (ox + v[0] * (L + 10)) - 8, (int) (oy + v[1] * (L + 10)) - 9, 16, AS_N[i], F15, AS_K[i],
            LV_TEXT_ALIGN_CENTER);
  }
  auto P = [&](float a, float bb, float cc, float &X, float &Y) {
    X = ox + a * xv[0] + bb * yv[0] + cc * zv[0];
    Y = oy + a * xv[1] + bb * yv[1] + cc * zv[1];
  };
  float pts[8][2];
  for (int i = 0; i < 8; i++)
    P((i & 1) ? lx : 0, (i & 2) ? ly : 0, (i & 4) ? lz : 0, pts[i][0], pts[i][1]);
  float tot = sqrtf(s.rms[0] * s.rms[0] + s.rms[1] * s.rms[1] + s.rms[2] * s.rms[2]);
  uint32_t kk = tot < 0.005f ? GROEN : tot < 0.02f ? 0x99DD66 : tot < 0.1f ? OR : RD;
  // top face filled lightly, all 12 edges
  d.drie(pts[4][0], pts[4][1], pts[5][0], pts[5][1], pts[7][0], pts[7][1], kk, 70);
  d.drie(pts[4][0], pts[4][1], pts[6][0], pts[6][1], pts[7][0], pts[7][1], kk, 70);
  const int ed[12][2] = {{0, 1}, {0, 2}, {1, 3}, {2, 3}, {4, 5}, {4, 6}, {5, 7}, {6, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
  for (auto &e : ed)
    d.lijn(pts[e[0]][0], pts[e[0]][1], pts[e[1]][0], pts[e[1]][1], kk, 2);
  // the strongest direction as an arrow from the origin
  int maxi = s.rms[0] >= s.rms[1] && s.rms[0] >= s.rms[2] ? 0 : s.rms[1] >= s.rms[2] ? 1 : 2;
  d.tekst(RX, 0, 112, "3D-TRILLING", F12, PE);
  snprintf(b, sizeof(b), "%.3f G", tot);
  komma(b);
  d.tekst(RX, 172, 112, b, F24, kk);
  const char *niv = tot < 0.005f ? "STIL" : tot < 0.02f ? "LICHT" : tot < 0.1f ? "MERKBAAR" : "STERK";
  snprintf(b, sizeof(b), "%s · VOORAL %s", niv, tot < 0.003f ? "-" : AS_N[maxi]);
  d.tekst(RX, 204, 112, b, F12, kk);
  snprintf(b, sizeof(b), "PIEK %.3f G", s.piek);
  komma(b);
  d.tekst(RX, 222, 112, b, F12, RD);
  d.end();
  // traces straight into the pixels (fast): oldest left, newest right
  Pixels px(c);
  if (px.p == nullptr)
    return;
  for (int i = 0; i < 3; i++) {
    uint16_t k = Pixels::k565(AS_K[i]);
    int y0 = i * (SH + 2), mid = y0 + SH / 2, half = SH / 2 - 4;
    int vy = mid;
    for (int j = 0; j < (GW - 20) / 1; j++) {
      int idx = (s.kop + TR3_N - (GW - 20) + j) % TR3_N;
      if (idx < 0)
        idx += TR3_N;
      float v = s.buf[i][idx] / schaal[i];
      int y = mid - (int) (std::max(-1.0f, std::min(1.0f, v)) * half);
      px.vlijn(18 + j, j == 0 ? y : vy, y, k);
      vy = y;
    }
  }
  lv_obj_invalidate(c);
}

// ================================================================ 4.7 STEMAPPARAAT
// Arc gauge -50..+50 cent with a smoothed needle, the note in a hub, a strobe band that stands still when in
// tune, and a row with the 12 notes (or the 6 guitar strings) with the current one lit.
struct StemStaat {
  Achtergrond bg;
  float naald = 0;
  float fase = 0;
  bool gitaar_bg = false;
};
inline const char *NOOT[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

inline void teken_stem(lv_obj_t *c, StemStaat &s, bool actief, int midi, float cent, float hz, float doel_hz,
                       bool gitaar, int snaar) {
  const int W = 392, CX = 196, CY = 168, R = 150;
  const float SPAN = 1.4f;   // degrees per cent
  if (s.gitaar_bg != gitaar) {
    s.bg.klaar = false;
    s.gitaar_bg = gitaar;
  }
  Doek d(c);
  if (!begin_frame(c, s.bg)) {
    d.begin();
    // colour zones
    d.boog(CX, CY, R - 6, 12, 270 - 50 * SPAN, 270 - 20 * SPAN, RD);
    d.boog(CX, CY, R - 6, 12, 270 + 20 * SPAN, 270 + 50 * SPAN, RD);
    d.boog(CX, CY, R - 6, 12, 270 - 20 * SPAN, 270 - 5 * SPAN, OR);
    d.boog(CX, CY, R - 6, 12, 270 + 5 * SPAN, 270 + 20 * SPAN, OR);
    d.boog(CX, CY, R - 6, 12, 270 - 5 * SPAN, 270 + 5 * SPAN, GROEN);
    for (int ct = -50; ct <= 50; ct += 5) {
      float a = 270 + ct * SPAN;
      bool groot = ct % 25 == 0;
      d.straal(CX, CY, R + 2, R + (groot ? 16 : 9), a, groot ? PE : GRIJS, groot ? 2 : 1);
    }
    const char *lab[5] = {"−50", "−25", "0", "+25", "+50"};
    for (int i = 0; i < 5; i++) {
      float a = 270 + (-50 + i * 25) * SPAN;
      d.midden((int) Doek::px(CX, R + 28, a), (int) Doek::py(CY, R + 28, a), lab[i], F12, GRIJS);
    }
    d.tekst(4, CY - 20, 60, "LAAG", F12, GRIJS);
    d.tekst(W - 64, CY - 20, 60, "HOOG", F12, GRIJS, LV_TEXT_ALIGN_RIGHT);
    // note row / guitar strings
    if (gitaar) {
      const char *sn[6] = {"E2", "A2", "D3", "G3", "B3", "E4"};
      for (int i = 0; i < 6; i++)
        d.rand(4 + i * 64, 252, 60, 24, GRIJS, 1, 12);
      for (int i = 0; i < 6; i++)
        d.tekst(4 + i * 64, 255, 60, sn[i], F15, GRIJS, LV_TEXT_ALIGN_CENTER);
    } else {
      for (int i = 0; i < 12; i++)
        d.tekst(4 + i * 32, 255, 32, NOOT[i], F15, GRIJS, LV_TEXT_ALIGN_CENTER);
    }
    d.end();
    bewaar(c, s.bg);
  }
  d.begin();
  // needle (smoothed)
  float doel = actief ? cent : 0;
  s.naald += 0.45f * (doel - s.naald);
  bool zuiver = actief && fabsf(cent) <= 5;
  uint32_t k = !actief ? GRIJS : zuiver ? GROEN : fabsf(cent) <= 20 ? OR : RD;
  float a = 270 + s.naald * SPAN;
  d.straal(CX, CY, 44, R - 2, a, k, 4, true);
  d.drie(Doek::px(CX, R + 1, a), Doek::py(CY, R + 1, a), Doek::px(CX, R - 18, a - 2.5f), Doek::py(CY, R - 18, a - 2.5f),
         Doek::px(CX, R - 18, a + 2.5f), Doek::py(CY, R - 18, a + 2.5f), k);
  // hub with the note
  d.cirkel(CX, CY, 46, zuiver ? 0x1E3A1E : PANEEL);
  d.ring(CX, CY, 46, k, 3);
  char b[48];
  if (actief) {
    snprintf(b, sizeof(b), "%s", NOOT[((midi % 12) + 12) % 12]);
    d.midden(CX, CY - 6, b, F44, k);
    snprintf(b, sizeof(b), "%d", midi / 12 - 1);
    d.midden(CX, CY + 28, b, F15, PE);
    // neighbours: flatter to the left, sharper to the right
    d.midden(CX - 108, CY + 4, NOOT[(((midi - 1) % 12) + 12) % 12], F24, 0x666677);
    d.midden(CX + 108, CY + 4, NOOT[(((midi + 1) % 12) + 12) % 12], F24, 0x666677);
  } else {
    d.midden(CX, CY, "--", F44, GRIJS);
  }
  // strobe band: stripes move with the deviation, stand still when in tune
  const int SY = 222, SHH = 22;
  d.rect(0, SY, W, SHH, PANEEL, 4);
  if (actief)
    s.fase += cent * 0.35f;
  float ph = fmodf(s.fase, 24.0f);
  if (ph < 0)
    ph += 24;
  for (float x = -24 + ph; x < W; x += 24) {
    float x0 = std::max(0.0f, x), x1 = std::min((float) W, x + 12);
    if (x1 > x0)
      d.rect((int) x0, SY + 3, (int) (x1 - x0), SHH - 6, actief ? k : DONKER, 2, actief ? 220 : 120);
  }
  // current note / string lit
  if (actief) {
    if (gitaar && snaar >= 0) {
      d.rect(4 + snaar * 64, 252, 60, 24, k, 12);
      const char *sn[6] = {"E2", "A2", "D3", "G3", "B3", "E4"};
      d.tekst(4 + snaar * 64, 255, 60, sn[snaar], F15, ZW, LV_TEXT_ALIGN_CENTER);
    } else if (!gitaar) {
      int i = ((midi % 12) + 12) % 12;
      d.rect(4 + i * 32 + 2, 252, 28, 24, k, 8);
      d.tekst(4 + i * 32, 255, 32, NOOT[i], F15, ZW, LV_TEXT_ALIGN_CENTER);
    }
    snprintf(b, sizeof(b), "%.1f HZ", hz);
    komma(b);
    d.tekst(4, 0, 150, b, F18, PE);
    snprintf(b, sizeof(b), "DOEL %.1f HZ", doel_hz);
    komma(b);
    d.tekst(W - 154, 0, 150, b, F15, GRIJS, LV_TEXT_ALIGN_RIGHT);
    snprintf(b, sizeof(b), "%+.0f CENT", cent);
    d.tekst(4, 22, 150, b, F15, k);
  } else {
    d.tekst(4, 0, 300, "SPEEL OF ZING EEN TOON", F15, GRIJS);
  }
  d.end();
  lv_obj_invalidate(c);
}

// ================================================================ 4.12 KOMPAS
// Rotating compass card (5 degree ticks, numbers every 30, N O Z W), fixed lubber line and a heading pointer,
// and an optional target bearing (DOEL) as a marker on the card with the turn arc to it.
struct KompasStaat {
  float laatst = 999;
  float doel_laatst = -2;
};

inline void teken_kompas(lv_obj_t *c, KompasStaat &s, float h, float doel) {
  const int CX = 110, CY = 124, R = 104;
  if (!std::isfinite(h))
    return;
  if (fabsf(h - s.laatst) < 0.4f && doel == s.doel_laatst)
    return;
  s.laatst = h;
  s.doel_laatst = doel;
  lv_canvas_fill_bg(c, C(ZW), LV_OPA_COVER);
  Doek d(c);
  d.begin();
  d.cirkel(CX, CY, R, PANEEL);
  d.ring(CX, CY, R, OR, 3);
  // card: bearing b is drawn at screen angle (b - h) - 90
  for (int g = 0; g < 360; g += 5) {
    float a = g - h - 90;
    int len = g % 30 == 0 ? 14 : g % 10 == 0 ? 9 : 5;
    d.straal(CX, CY, R - 3 - len, R - 3, a, g % 30 == 0 ? PE : GRIJS, g % 30 == 0 ? 2 : 1);
  }
  static const char *hoofd[4] = {"N", "O", "Z", "W"};
  static const char *tussen[4] = {"NO", "ZO", "ZW", "NW"};
  for (int i = 0; i < 4; i++) {
    float a = i * 90 - h - 90;
    d.midden((int) Doek::px(CX, R - 32, a), (int) Doek::py(CY, R - 32, a), hoofd[i], F24, i == 0 ? RD : PE);
    float a2 = i * 90 + 45 - h - 90;
    d.midden((int) Doek::px(CX, R - 30, a2), (int) Doek::py(CY, R - 30, a2), tussen[i], F12, LI);
  }
  for (int g = 30; g < 360; g += 30) {
    if (g % 90 == 0)
      continue;
    char b[6];
    snprintf(b, sizeof(b), "%d", g / 10);
    float a = g - h - 90;
    d.midden((int) Doek::px(CX, R - 52, a), (int) Doek::py(CY, R - 52, a), b, F12, GRIJS);
  }
  // north arrow on the card
  float an = -h - 90;
  d.drie(Doek::px(CX, R - 48, an), Doek::py(CY, R - 48, an), Doek::px(CX, 14, an - 90), Doek::py(CY, 14, an - 90),
         Doek::px(CX, 14, an + 90), Doek::py(CY, 14, an + 90), RD, 200);
  d.drie(Doek::px(CX, R - 48, an + 180), Doek::py(CY, R - 48, an + 180), Doek::px(CX, 14, an - 90),
         Doek::py(CY, 14, an - 90), Doek::px(CX, 14, an + 90), Doek::py(CY, 14, an + 90), GRIJS, 200);
  // target bearing
  if (doel >= 0) {
    float ad = doel - h - 90;
    float dif = fmodf(doel - h + 540.0f, 360.0f) - 180.0f;
    d.boog(CX, CY, R + 6, 4, std::min(-90.0f, -90 + dif), std::max(-90.0f, -90 + dif), BL, true);
    d.drie(Doek::px(CX, R + 2, ad), Doek::py(CY, R + 2, ad), Doek::px(CX, R - 16, ad - 5), Doek::py(CY, R - 16, ad - 5),
           Doek::px(CX, R - 16, ad + 5), Doek::py(CY, R - 16, ad + 5), BL);
  }
  // fixed lubber line + heading pointer at the top
  d.drie(CX, CY - R - 2, CX - 8, CY - R - 16, CX + 8, CY - R - 16, OR);
  d.lijn(CX, CY - R + 2, CX, CY - R + 26, OR, 3, true);
  d.cirkel(CX, CY, 6, OR);
  d.end();
  lv_obj_invalidate(c);
}

// ================================================================ 3.2 TOONGENERATOR: wave preview
inline void teken_golf(lv_obj_t *c, int vorm, float hz, bool aan) {
  const int W = 392, H = 46;
  lv_canvas_fill_bg(c, C(PANEEL), LV_OPA_COVER);
  Doek d(c);
  d.begin();
  for (int x = 0; x < W; x += 49)
    d.lijn(x, 2, x, H - 2, DONKER, 1);
  d.lijn(0, H / 2, W, H / 2, DONKER, 1);
  uint32_t k = aan ? OR : PE;
  float per = 2.0f;   // show two periods (sine / square); sweep: chirp, noise: random
  float px = 0, py = H / 2;
  uint32_t r = 12345;
  for (int x = 0; x <= W; x += 3) {
    float t = x / (float) W;
    float y;
    if (vorm == 0)
      y = sinf(t * per * 6.2832f);
    else if (vorm == 1)
      y = sinf(t * per * 6.2832f) >= 0 ? 0.85f : -0.85f;
    else if (vorm == 2) {
      r = r * 1103515245u + 12345u;
      y = ((r >> 16) & 0x7FFF) / 16384.0f - 1.0f;
    } else
      y = sinf(6.2832f * (1.0f * t + 5.0f * t * t));   // rising frequency
    float yy = H / 2 - y * (H / 2 - 5);
    if (x > 0) {
      if (vorm == 1 && ((yy < H / 2) != (py < H / 2)))
        d.lijn(x, py, x, yy, k, 2);
      d.lijn(px, py, x, (vorm == 1) ? py : yy, k, 2);
    }
    px = x;
    py = yy;
  }
  char b[32];
  if (vorm == 0 || vorm == 1) {
    float ms = 2000.0f / std::max(1.0f, hz);
    snprintf(b, sizeof(b), ms >= 1 ? "2 PERIODES = %.1f MS" : "2 PERIODES = %.0f µS", ms >= 1 ? ms : ms * 1000);
    komma(b);
  } else
    snprintf(b, sizeof(b), "%s", vorm == 2 ? "WITTE RUIS" : "SWEEP 100 HZ TOT 10 KHZ");
  d.tekst(W - 184, 2, 180, b, F12, GRIJS, LV_TEXT_ALIGN_RIGHT);
  d.end();
  lv_obj_invalidate(c);
}

// ================================================================ 4.11 LINIAAL
// Full-screen ruler (bottom and right edge, true size) in CM or INCH, with a sliding calliper: two jaws on the
// bottom ruler that you drag to the edges of an object; the distance between them is shown large.
constexpr float PX_MM = 480.0f / 73.44f;   // ST7796 3.5": 73.44 mm active width for 480 px
struct LiniaalStaat {
  Achtergrond bg[2];   // one per unit
  float bek[2] = {40.0f, 300.0f};   // jaw positions in px from the left edge of the image
};

inline void teken_liniaal(lv_obj_t *c, LiniaalStaat &s, int eenheid) {
  const int W = 480, H = 320;
  Achtergrond &bg = s.bg[eenheid ? 1 : 0];
  Doek d(c);
  if (!begin_frame(c, bg)) {
    d.begin();
    d.rect(0, H - 40, W, 40, 0x101018);
    d.rect(W - 40, 0, 40, H - 40, 0x101018);
    char b[8];
    if (eenheid == 0) {   // centimetres: tick per mm
      for (int mm = 0; mm <= 73; mm++) {
        int x = (int) roundf(mm * PX_MM);
        int h = mm % 10 == 0 ? 30 : mm % 5 == 0 ? 20 : 11;
        d.rect(std::min(x, W - 2), H - h, 2, h, mm % 10 == 0 ? WIT : mm % 5 == 0 ? PE : GRIJS);
        if (mm % 10 == 0 && mm > 0 && mm < 73) {
          snprintf(b, sizeof(b), "%d", mm / 10);
          d.tekst(x - 20, H - h - 22, 40, b, F18, OR, LV_TEXT_ALIGN_CENTER);
        }
      }
      for (int mm = 0; mm <= 42; mm++) {
        int y = (int) roundf(mm * PX_MM);
        int h = mm % 10 == 0 ? 30 : mm % 5 == 0 ? 20 : 11;
        if (y > H - 42)
          break;
        d.rect(W - h, std::min(y, H - 2), h, 2, mm % 10 == 0 ? WIT : mm % 5 == 0 ? PE : GRIJS);
        if (mm % 10 == 0 && mm > 0) {
          snprintf(b, sizeof(b), "%d", mm / 10);
          d.tekst(W - h - 30, y - 11, 24, b, F18, OR, LV_TEXT_ALIGN_RIGHT);
        }
      }
      d.tekst(8, H - 64, 120, "CM", F15, PE);
    } else {   // inches: tick per 1/16"
      const float PX_IN = PX_MM * 25.4f;
      for (int t = 0; t <= 46; t++) {
        int x = (int) roundf(t * PX_IN / 16);
        int h = t % 16 == 0 ? 30 : t % 8 == 0 ? 24 : t % 4 == 0 ? 18 : t % 2 == 0 ? 13 : 8;
        d.rect(std::min(x, W - 2), H - h, 2, h, t % 16 == 0 ? WIT : t % 4 == 0 ? PE : GRIJS);
        if (t % 16 == 0 && t > 0) {
          snprintf(b, sizeof(b), "%d", t / 16);
          d.tekst(x - 20, H - h - 22, 40, b, F18, OR, LV_TEXT_ALIGN_CENTER);
        }
      }
      for (int t = 0; t <= 26; t++) {
        int y = (int) roundf(t * PX_IN / 16);
        if (y > H - 42)
          break;
        int h = t % 16 == 0 ? 30 : t % 8 == 0 ? 24 : t % 4 == 0 ? 18 : t % 2 == 0 ? 13 : 8;
        d.rect(W - h, std::min(y, H - 2), h, 2, t % 16 == 0 ? WIT : t % 4 == 0 ? PE : GRIJS);
        if (t % 16 == 0 && t > 0) {
          snprintf(b, sizeof(b), "%d", t / 16);
          d.tekst(W - h - 30, y - 11, 24, b, F18, OR, LV_TEXT_ALIGN_RIGHT);
        }
      }
      d.tekst(8, H - 64, 120, "INCH", F15, PE);
    }
    d.end();
    bewaar(c, bg);
  }
  d.begin();
  // calliper
  float a = std::min(s.bek[0], s.bek[1]), z = std::max(s.bek[0], s.bek[1]);
  d.rect((int) a, H - 40, (int) (z - a), 40, BL, 0, 60);
  for (int i = 0; i < 2; i++) {
    int x = (int) s.bek[i];
    uint32_t k = i == 0 ? OR : LI;
    d.lijn(x, 128, x, H, k, 2);
    d.rect(x - 14, 128, 28, 34, k, 8);   // grip
    d.lijn(x - 5, 136, x - 5, 154, ZW, 2);
    d.lijn(x, 136, x, 154, ZW, 2);
    d.lijn(x + 5, 136, x + 5, 154, ZW, 2);
  }
  float mm = (z - a) / PX_MM;
  char b[40], fr[24];
  {
    int n64 = (int) roundf(mm / 25.4f * 64), heel = n64 / 64, rest = n64 % 64, noemer = 64;
    while (rest && rest % 2 == 0) {
      rest /= 2;
      noemer /= 2;
    }
    if (rest == 0)
      snprintf(fr, sizeof(fr), "%d\"", heel);
    else if (heel == 0)
      snprintf(fr, sizeof(fr), "%d/%d\"", rest, noemer);
    else
      snprintf(fr, sizeof(fr), "%d %d/%d\"", heel, rest, noemer);
  }
  if (eenheid == 0)
    snprintf(b, sizeof(b), mm >= 10 ? "%.1f MM" : "%.2f MM", mm);
  else
    snprintf(b, sizeof(b), "%.3f\"", mm / 25.4f);
  komma(b);
  d.tekst(232, 12, 196, b, F44, WIT, LV_TEXT_ALIGN_RIGHT);
  if (eenheid == 0)
    snprintf(b, sizeof(b), "= %.3f INCH · ≈ %s", mm / 25.4f, fr);
  else
    snprintf(b, sizeof(b), "≈ %s · = %.1f MM", fr, mm);
  komma(b);
  d.tekst(232, 68, 196, b, F15, PE, LV_TEXT_ALIGN_RIGHT);
  d.end();
  lv_obj_invalidate(c);
}

// touch on the ruler: move the nearest jaw to x (only in the band above the bottom ruler)
inline bool liniaal_tik(LiniaalStaat &s, int x, int y) {
  if (y < 120 || x > 440)
    return false;
  int i = fabsf(x - s.bek[0]) <= fabsf(x - s.bek[1]) ? 0 : 1;
  s.bek[i] = std::max(0.0f, std::min(438.0f, (float) x));
  return true;
}

}  // namespace mt

namespace mt {
inline LiniaalStaat LIN;   // 4.11: shared between the draw call and the touch handler
}  // namespace mt
