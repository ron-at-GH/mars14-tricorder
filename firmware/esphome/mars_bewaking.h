#pragma once
// M.A.R.S. 14 - 2.6 BEWAKING (alarm): watch one quantity against a limit (above or below) and raise the alarm
// with a siren (tone generator) and / or the white LED of the AS7341 blinking, optionally an event to Home
// Assistant. The checking runs in the background (every 0.5 s, on every screen); this file holds the drawing.

#include "mars_teken.h"

namespace mt {

constexpr int AL_N = 120;   // history: one point per second = 2 minutes
struct AlarmStaat {
  Achtergrond bg;
  float hist[AL_N];
  int kop = 0, n = 0;
  uint32_t t_punt = 0;
  int sensor = -1;
  AlarmStaat() {
    for (float &h : hist)
      h = NAN;
  }
};

inline void teken_bewaking(lv_obj_t *c, AlarmStaat &s, int sensor, const char *naam, const char *eenheid, int dec,
                           float v, float grens, float stap, bool boven, bool aan, bool alarm, bool toon, bool licht,
                           bool ha) {
  const int W = 392;
  char b[64], f[16];
  if (sensor != s.sensor) {   // other quantity: start the history again
    s.sensor = sensor;
    s.n = 0;
    s.kop = 0;
  }
  uint32_t nu = lv_tick_get();
  if (nu - s.t_punt >= 1000) {
    s.t_punt = nu;
    s.hist[s.kop] = v;
    s.kop = (s.kop + 1) % AL_N;
    s.n = std::min(AL_N, s.n + 1);
  }
  snprintf(f, sizeof(f), "%%.%df", dec);
  bool knip = (nu / 350) % 2;
  Doek d(c);
  if (!begin_frame(c, s.bg)) {
    d.begin();
    // canvas 392 x 160: value 0..88, bar 92..122, history 126..160 (TOON / LICHT / NAAR HA are pills below)
    d.rect(0, 92, W, 30, PANEEL, 6);
    d.rect(0, 126, W, 34, PANEEL, 6);
    d.tekst(6, 127, 200, "LAATSTE 2 MINUTEN", F12, GRIJS);
    d.end();
    bewaar(c, s.bg);
  }
  d.begin();
  if (alarm)   // whole top area flashes red
    d.rect(0, 0, W, 88, knip ? 0x661111 : 0x2A0808, 8);
  bool over = !std::isnan(v) && (boven ? v > grens : v < grens);
  uint32_t kv = std::isnan(v) ? GRIJS : over ? RD : GROEN;
  d.tekst(8, 2, 220, naam, F18, PE);
  // status pill
  const char *st = alarm ? "ALARM!" : aan ? "GEWAPEND" : "UIT";
  uint32_t ks = alarm ? (knip ? RD : 0xFF4444) : aan ? GROEN : GRIJS;
  d.rect(W - 130, 4, 124, 30, ks, 15);
  d.tekst(W - 130, 8, 124, st, F18, ZW, LV_TEXT_ALIGN_CENTER);
  // value
  if (std::isnan(v))
    snprintf(b, sizeof(b), "--");
  else
    snprintf(b, sizeof(b), f, v);
  komma(b);
  d.tekst(8, 26, 200, b, F44, kv);
  // unit right after the number (the width of the number in the big font)
  lv_point_t sz;
  lv_text_get_size(&sz, b, F44, 0, 0, 1000, LV_TEXT_FLAG_NONE);
  int bw = sz.x;
  d.tekst(8 + bw + 6, 50, 80, eenheid, F18, PE);
  char g[24];
  snprintf(g, sizeof(g), f, grens);
  komma(g);
  snprintf(b, sizeof(b), "%s %s%s", boven ? "BOVEN" : "ONDER", g, eenheid);
  d.tekst(W - 200, 44, 194, b, F24, alarm ? WIT : OR, LV_TEXT_ALIGN_RIGHT);
  // bar: grens - 10 steps .. grens + 10 steps, alarm side shaded
  float lo = grens - 10 * stap, hi = grens + 10 * stap;
  auto X = [&](float x) { return 4 + (std::max(lo, std::min(hi, x)) - lo) / (hi - lo) * (W - 8); };
  float xg = X(grens);
  if (boven)
    d.rect((int) xg, 96, (int) (W - 4 - xg), 22, RD, 4, 90);
  else
    d.rect(4, 96, (int) (xg - 4), 22, RD, 4, 90);
  if (!std::isnan(v)) {
    float xv = X(v);
    d.rect(4, 101, std::max(2, (int) (xv - 4)), 12, kv, 4);
    d.drie(xv, 94, xv - 6, 86, xv + 6, 86, WIT);
  }
  d.rect((int) xg - 1, 92, 3, 30, WIT);
  // history with the limit
  float glo = 1e9f, ghi = -1e9f;
  for (int i = 0; i < s.n; i++) {
    float h = s.hist[(s.kop - s.n + i + AL_N) % AL_N];
    if (!std::isnan(h)) {
      glo = std::min(glo, h);
      ghi = std::max(ghi, h);
    }
  }
  glo = std::min(glo, grens);
  ghi = std::max(ghi, grens);
  if (ghi - glo < stap * 2) {
    glo -= stap;
    ghi += stap;
  }
  auto Y = [&](float h) { return 156 - (h - glo) / (ghi - glo) * 26; };
  float yg = Y(grens);
  for (int x = 4; x < W - 4; x += 8)
    d.lijn(x, yg, x + 4, yg, OR, 1);
  float px = -1, py = 0;
  for (int i = 0; i < s.n; i++) {
    float h = s.hist[(s.kop - s.n + i + AL_N) % AL_N];
    if (std::isnan(h)) {
      px = -1;
      continue;
    }
    float x = 4 + (W - 8) * (i + AL_N - s.n) / (float) (AL_N - 1), y = Y(h);
    bool o = boven ? h > grens : h < grens;
    if (px >= 0)
      d.lijn(px, py, x, y, o ? RD : GROEN, 2);
    px = x;
    py = y;
  }
  (void) toon;   // shown on the pills under the drawing
  (void) licht;
  (void) ha;
  d.end();
  lv_obj_invalidate(c);
}

}  // namespace mt
