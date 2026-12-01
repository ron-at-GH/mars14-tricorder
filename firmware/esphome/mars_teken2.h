#pragma once
// M.A.R.S. 14 - drawings for 4.1 WATERPAS, 4.6 GELUIDSMETER, 4.9 HOOGTE, 4.10 STOPWATCH, 4.13 LICHT.
// Uses the helpers in mars_teken.h (Doek, Achtergrond, Pixels, colours, fonts).

#include <vector>

#include "mars_teken.h"

namespace mt {

// ================================================================ 4.1 WATERPAS
// 2D: round vial with 1 / 2 / 5 / 10 degree rings (square-root scale: fine in the middle), a glossy bubble with
// a short trail, and a mini level per axis. 1D: a tube vial, the reading, and a side view of a plank that
// tilts ten times exaggerated.
struct WaterpasStaat {
  Achtergrond bg[2];
  float spoor[8][2] = {};
  int n_spoor = 0;
};

inline float wp_straal(float graden, float R) { return R * sqrtf(std::min(graden, 20.0f) / 20.0f); }

inline void teken_waterpas(lv_obj_t *c, WaterpasStaat &s, float p, float r, bool een_d, bool nul, bool houd) {
  const int W = 392;
  Achtergrond &bg = s.bg[een_d ? 1 : 0];
  bool vlak = fabsf(p) < 0.5f && (een_d || fabsf(r) < 0.5f);
  uint32_t k = houd ? PE : vlak ? GROEN : OR;
  char b[40];
  Doek d(c);
  if (!een_d) {
    const int CX = 124, CY = 126, R = 120, RI = R - 16;
    if (!begin_frame(c, bg)) {
      d.begin();
      // glass: darker towards the rim
      d.cirkel(CX, CY, R, 0x10141C);
      d.cirkel(CX, CY, R - 8, 0x161C28);
      d.cirkel(CX, CY, R - 30, 0x1A2232);
      d.ring(CX, CY, R, OR, 3);
      const float ringen[4] = {1, 2, 5, 10};
      for (float g : ringen) {
        int rr = (int) wp_straal(g, RI);
        d.ring(CX, CY, rr, g == 1 ? GROEN : 0x3A4458, 1);
        snprintf(b, sizeof(b), "%.0f°", g);
        d.tekst(CX + (int) (rr * 0.707f) + 2, CY - (int) (rr * 0.707f) - 14, 30, b, F12, GRIJS);
      }
      d.lijn(CX - R + 6, CY, CX + R - 6, CY, 0x3A4458, 1);
      d.lijn(CX, CY - R + 6, CX, CY + R - 6, 0x3A4458, 1);
      // right panel frame
      d.rect(256, 0, 136, 252, PANEEL, 8);
      d.tekst(264, 4, 120, "TOTALE HELLING", F12, PE);
      d.tekst(264, 104, 120, "X · LENGTE", F12, PE);
      d.tekst(264, 152, 120, "Y · BREEDTE", F12, PE);
      d.end();
      bewaar(c, bg);
    }
    d.begin();
    // bubble position: to the high side
    float t = sqrtf(p * p + r * r);
    float rr = wp_straal(t, RI);
    float bx = CX, by = CY;
    if (t > 0.001f) {
      bx = CX + rr * p / t;
      by = CY - rr * r / t;
    }
    // trail
    if (!houd) {
      for (int i = 7; i > 0; i--) {
        s.spoor[i][0] = s.spoor[i - 1][0];
        s.spoor[i][1] = s.spoor[i - 1][1];
      }
      s.spoor[0][0] = bx;
      s.spoor[0][1] = by;
      s.n_spoor = std::min(8, s.n_spoor + 1);
    }
    for (int i = s.n_spoor - 1; i > 0; i--)
      d.cirkel((int) s.spoor[i][0], (int) s.spoor[i][1], 14 - i, k, (lv_opa_t) (90 - i * 10));
    d.cirkel((int) bx, (int) by, 15, k, 230);
    d.ring((int) bx, (int) by, 15, WIT, 1);
    d.cirkel((int) bx - 5, (int) by - 5, 4, WIT, 170);   // glint
    // centre target
    d.ring(CX, CY, 17, vlak ? GROEN : 0x3A4458, 2);
    // right panel values
    snprintf(b, sizeof(b), "%.1f°", t);
    komma(b);
    d.tekst(264, 18, 120, b, F44, k);
    snprintf(b, sizeof(b), "%d MM/M", (int) roundf(tanf(t * RAD) * 1000.0f));
    d.tekst(264, 72, 120, b, F15, LI);
    float as[2] = {p, r};
    for (int i = 0; i < 2; i++) {
      int y = 120 + i * 48;
      snprintf(b, sizeof(b), "%+.1f°", as[i]);
      komma(b);
      d.tekst(264, y - 16, 120, b, F15, WIT, LV_TEXT_ALIGN_RIGHT);
      d.rect(264, y + 4, 120, 18, 0x0E1018, 9);
      d.lijn(324, y + 2, 324, y + 24, GROEN, 1);
      float x = 324 + std::max(-52.0f, std::min(52.0f, as[i] * 10.0f));
      d.rect((int) x - 9, y + 6, 18, 14, fabsf(as[i]) < 0.5f ? GROEN : OR, 7);
    }
    d.rect(264, 216, 120, 28, vlak ? GROEN : RD, 14);
    d.tekst(264, 220, 120, houd ? "VASTGEHOUDEN" : vlak ? "WATERPAS" : "NIET WATERPAS", F15, ZW,
            LV_TEXT_ALIGN_CENTER);
    if (nul)
      d.tekst(4, 0, 100, "NUL ACTIEF", F12, BL);
    d.end();
  } else {
    // ---- 1D tube
    const int TY = 16, TH = 50, TX0 = 8, TX1 = W - 8, MX = W / 2;
    if (!begin_frame(c, bg)) {
      d.begin();
      d.rect(TX0, TY, TX1 - TX0, TH, 0x161C28, TH / 2);
      d.rect(TX0 + 6, TY + 6, TX1 - TX0 - 12, 10, 0x222C3E, 5);   // glass reflection
      d.rand(TX0, TY, TX1 - TX0, TH, OR, 3, TH / 2);
      for (int g = -11; g <= 11; g++) {
        int x = MX + g * 16;
        bool groot = g % 5 == 0;
        d.lijn(x, TY + TH + 2, x, TY + TH + (groot ? 12 : 6), groot ? PE : GRIJS, 1);
        if (groot && g != 0) {
          snprintf(b, sizeof(b), "%d°", abs(g));
          d.tekst(x - 15, TY + TH + 12, 30, b, F12, GRIJS, LV_TEXT_ALIGN_CENTER);
        }
      }
      d.lijn(MX - 26, TY + 4, MX - 26, TY + TH - 4, GROEN, 2);
      d.lijn(MX + 26, TY + 4, MX + 26, TY + TH - 4, GROEN, 2);
      // side view frame
      d.rect(0, 150, W, 102, PANEEL, 8);
      d.tekst(8, 154, 200, "ZIJAANZICHT · 10× OVERDREVEN", F12, PE);
      d.lijn(40, 236, W - 40, 236, 0x3A4458, 1);
      d.end();
      bewaar(c, bg);
    }
    d.begin();
    float x = MX + std::max(-(MX - 40.0f), std::min(MX - 40.0f, p * 16.0f));
    d.rect((int) x - 22, TY + 9, 44, TH - 18, k, (TH - 18) / 2, 230);
    d.rect((int) x - 14, TY + 12, 16, 6, WIT, 3, 160);
    snprintf(b, sizeof(b), "%+.1f°", p);
    komma(b);
    d.tekst(0, 86, W, b, F44, k, LV_TEXT_ALIGN_CENTER);
    snprintf(b, sizeof(b), "%d MM/M", (int) roundf(fabsf(tanf(p * RAD)) * 1000.0f));
    d.tekst(8, 100, 120, b, F18, LI);
    if (fabsf(p) >= 0.05f && fabsf(p) < 45) {
      snprintf(b, sizeof(b), "1 : %.0f", 1.0f / fabsf(tanf(p * RAD)));
      d.tekst(W - 128, 100, 120, b, F18, LI, LV_TEXT_ALIGN_RIGHT);
    }
    // plank, exaggerated x10
    float a = std::max(-30.0f, std::min(30.0f, p * 10.0f)) * RAD;
    float L = 150, cx = MX, cy = 206;
    float dx = L * cosf(a), dy = L * sinf(a);
    d.lijn(cx - dx, cy + dy, cx + dx, cy - dy, k, 10, true);
    d.drie(cx, cy + 6, cx - 12, 236, cx + 12, 236, GRIJS);
    if (vlak)
      d.tekst(W - 128, 154, 120, "WATERPAS", F12, GROEN, LV_TEXT_ALIGN_RIGHT);
    d.end();
  }
  lv_obj_invalidate(c);
}

// ================================================================ 4.6 GELUIDSMETER
// VU-style dial 30..110 dB with zones, needle and max marker; the last minute as a graph with the 85 dB line.
constexpr int GM_N = 98;   // one point per 0.6 s -> about a minute
struct GeluidStaat {
  Achtergrond bg;
  float naald = 30;
  float hist[GM_N] = {};
  int kop = 0;
  int tel = 0;
  float blok_max = 0;
};

inline void teken_geluid(lv_obj_t *c, GeluidStaat &s, float db, float mx, float gem, bool houd, bool traag) {
  const int W = 392, CX = 196, CY = 156, R = 124;
  auto hoek = [](float v) { return 180.0f + (std::max(30.0f, std::min(110.0f, v)) - 30.0f) / 80.0f * 180.0f; };
  char b[40];
  // history: max per 0.6 s
  s.blok_max = std::max(s.blok_max, db);
  if (++s.tel >= 4) {
    s.hist[s.kop] = s.blok_max;
    s.kop = (s.kop + 1) % GM_N;
    s.tel = 0;
    s.blok_max = 0;
  }
  Doek d(c);
  if (!begin_frame(c, s.bg)) {
    d.begin();
    d.boog(CX, CY, R - 6, 12, hoek(30), hoek(70), GROEN);
    d.boog(CX, CY, R - 6, 12, hoek(70), hoek(85), OR);
    d.boog(CX, CY, R - 6, 12, hoek(85), hoek(110), RD);
    for (int v = 30; v <= 110; v += 5) {
      bool groot = v % 10 == 0;
      d.straal(CX, CY, R + 2, R + (groot ? 14 : 7), hoek(v), groot ? PE : GRIJS, groot ? 2 : 1);
      if (groot) {
        snprintf(b, sizeof(b), "%d", v);
        d.midden((int) Doek::px(CX, R + 22, hoek(v)), (int) Doek::py(CY, R + 22, hoek(v)), b, F12, GRIJS);
      }
    }
    const struct {
      float v;
      const char *t;
    } ref[4] = {{38, "STIL"}, {60, "PRATEN"}, {78, "DRUK"}, {97, "HARD"}};
    for (auto &x : ref)
      d.midden((int) Doek::px(CX, R - 30, hoek(x.v)), (int) Doek::py(CY, R - 30, hoek(x.v)), x.t, F12, 0x777788);
    d.rect(0, 212, W, 40, PANEEL, 6);
    d.tekst(4, 212, 120, "LAATSTE MINUUT", F12, GRIJS);
    d.end();
    bewaar(c, s.bg);
  }
  d.begin();
  s.naald += (traag ? 0.25f : 0.6f) * (db - s.naald);
  float a = hoek(s.naald);
  uint32_t k = s.naald > 85 ? RD : s.naald > 70 ? OR : GROEN;
  // max marker
  float am = hoek(mx);
  d.drie(Doek::px(CX, R - 13, am), Doek::py(CY, R - 13, am), Doek::px(CX, R - 27, am - 3), Doek::py(CY, R - 27, am - 3),
         Doek::px(CX, R - 27, am + 3), Doek::py(CY, R - 27, am + 3), RD);
  d.straal(CX, CY, 18, R - 4, a, WIT, 3, true);
  d.cirkel(CX, CY, 14, k);
  d.cirkel(CX, CY, 5, ZW);
  snprintf(b, sizeof(b), "%.0f", houd ? mx : db);
  d.tekst(CX - 100, CY + 4, 200, b, F44, k, LV_TEXT_ALIGN_CENTER);
  d.tekst(CX + 44, CY + 26, 40, "DB", F15, PE);
  snprintf(b, sizeof(b), "MAX %.0f", mx);
  d.tekst(4, CY + 20, 120, b, F18, RD);
  if (gem > 0) {
    snprintf(b, sizeof(b), "GEM %.0f", gem);
    d.tekst(W - 124, CY + 20, 120, b, F18, OR, LV_TEXT_ALIGN_RIGHT);
  }
  d.tekst(4, 0, 160, houd ? "MAX HOUD" : traag ? "LANGZAAM" : "SNEL", F12, houd ? RD : GRIJS);
  d.end();
  // history bars straight into the pixels; 85 dB line
  Pixels px(c);
  if (px.p == nullptr)
    return;
  const int Y0 = 249, HH = 28;
  uint16_t k85 = Pixels::k565(RD);
  for (int x = 0; x < W; x += 2)
    px.zet(x, Y0 - (int) ((85 - 30) / 80.0f * HH), k85);
  for (int j = 0; j < GM_N; j++) {
    float v = s.hist[(s.kop + j) % GM_N];
    if (v <= 30)
      continue;
    int h = (int) ((std::min(110.0f, v) - 30) / 80.0f * HH);
    uint16_t kk = Pixels::k565(v > 85 ? RD : v > 70 ? OR : GROEN);
    int x = 4 + j * 4;
    for (int y = Y0 - h; y <= Y0; y++) {
      px.zet(x, y, kk);
      px.zet(x + 1, y, kk);
      px.zet(x + 2, y, kk);
    }
  }
  lv_obj_invalidate(c);
}

// ================================================================ 4.9 HOOGTE
// Altitude tape (like an aircraft altimeter) for the height above NUL, a house cross-section with the floor you
// are on, and the air pressure of the last hour as a small graph with the trend.
struct HoogteStaat {
  Achtergrond bg;
};

inline void teken_hoogte(lv_obj_t *c, HoogteStaat &s, float dh, float p, float h_zee, const float *hist, int n,
                         float per_u, float minuten) {
  const int W = 392, H = 252, TW = 112, MID = H / 2;
  const float PXM = 34.0f;   // pixels per metre on the tape
  char b[48];
  Doek d(c);
  if (!begin_frame(c, s.bg)) {
    d.begin();
    d.rect(0, 0, TW, H, PANEEL, 8);
    // house
    d.rect(124, 0, 122, H, PANEEL, 8);
    // pressure panel
    d.rect(254, 0, 138, H, PANEEL, 8);
    d.tekst(262, 2, 120, "LUCHTDRUK", F12, PE);
    d.tekst(262, 92, 120, "LAATSTE UUR", F12, PE);
    d.end();
    bewaar(c, s.bg);
  }
  d.begin();
  // ---- tape: ticks every 0.1 m around the current height
  for (int i = -40; i <= 40; i++) {
    float m = floorf(dh * 10) / 10 + i * 0.1f;
    int y = (int) (MID - (m - dh) * PXM);
    if (y < 4 || y > H - 4)
      continue;
    int t10 = (int) roundf(m * 10);
    bool heel = t10 % 10 == 0, half = t10 % 5 == 0;
    d.lijn(TW - (heel ? 30 : half ? 20 : 10), y, TW - 2, y, heel ? WIT : half ? PE : GRIJS, heel ? 2 : 1);
    if (heel) {
      snprintf(b, sizeof(b), "%+d", t10 / 10);
      d.tekst(6, y - 10, 60, b, F18, OR);
    }
  }
  // pointer box with the value
  d.rect(2, MID - 22, TW - 4, 44, ZW, 6);
  d.rand(2, MID - 22, TW - 4, 44, OR, 2, 6);
  d.drie(TW - 2, MID, TW + 8, MID - 8, TW + 8, MID + 8, OR);
  snprintf(b, sizeof(b), "%+.2f", dh);
  komma(b);
  d.tekst(4, MID - 18, TW - 26, b, F30, OR, LV_TEXT_ALIGN_RIGHT);
  d.tekst(TW - 22, MID - 4, 20, "M", F12, PE);
  // ---- house: floors of 2.7 m, NUL = ground floor
  const float VD = 2.7f;
  const int HB = 20, FH = 52;   // ground floor y and floor height (pixels)
  int vloer0 = H - 62;
  const char *naam[4] = {"KELDER", "BEGANE GROND", "1E", "2E"};
  for (int f = -1; f <= 2; f++) {
    int y = vloer0 - f * FH;
    d.rect(132, y, 106, 4, 0x3A4458);
    d.tekst(136, y - 16, 100, naam[f + 1], F12, GRIJS);
  }
  d.drie(132, vloer0 - 3 * FH + 4, 185, vloer0 - 3 * FH - 24, 238, vloer0 - 3 * FH + 4, 0x3A4458);   // roof
  (void) HB;
  float yy = vloer0 - dh / VD * FH - 10;
  yy = std::max(10.0f, std::min((float) H - 10, yy));
  int vd = (int) roundf(dh / VD);
  d.cirkel(214, (int) yy, 8, OR);
  d.cirkel(214, (int) yy - 14, 5, OR);   // a little person: head + body
  snprintf(b, sizeof(b), vd == 0 ? "BEGANE GROND" : vd < 0 ? "%d ONDER" : "≈ %dE VERDIEPING", abs(vd));
  d.tekst(128, 2, 116, b, F12, OR, LV_TEXT_ALIGN_CENTER);
  // ---- pressure
  if (!std::isnan(p)) {
    snprintf(b, sizeof(b), "%.1f", p);
    komma(b);
    d.tekst(262, 16, 120, b, F30, BL);
    d.tekst(262, 52, 120, "HPA", F12, PE);
    snprintf(b, sizeof(b), "≈ %.0f M BOVEN ZEE", h_zee);
    d.tekst(262, 68, 126, b, F12, 0xBBBBCC);
  }
  // graph of the last hour
  const int GX = 262, GY = 110, GW = 122, GH = 70;
  d.rect(GX, GY, GW, GH, 0x0E1018, 4);
  if (n >= 2) {
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < n; i++)
      if (!std::isnan(hist[i])) {
        lo = std::min(lo, hist[i]);
        hi = std::max(hi, hist[i]);
      }
    if (hi - lo < 1.0f) {
      float m = (hi + lo) / 2;
      lo = m - 0.5f;
      hi = m + 0.5f;
    }
    float px = -1, py = 0;
    for (int i = 0; i < n; i++) {
      if (std::isnan(hist[i]))
        continue;
      float x = GX + 2 + (GW - 4) * i / (float) (n - 1);
      float y = GY + GH - 4 - (GH - 8) * (hist[i] - lo) / (hi - lo);
      if (px >= 0)
        d.lijn(px, py, x, y, BL, 2);
      px = x;
      py = y;
    }
  }
  if (std::isnan(per_u) || minuten < 10) {
    snprintf(b, sizeof(b), "VERZAMELEN · NOG %.0f MIN", std::max(0.0f, 10 - minuten));
    d.tekst(262, 188, 126, b, F12, GRIJS);
  } else {
    uint32_t kt = per_u > 1.0f ? GROEN : per_u < -1.0f ? OR : PE;
    // trend arrow
    int ax = 278, ay = 214;
    float hoek = std::max(-60.0f, std::min(60.0f, -per_u * 30.0f));   // rising = arrow up
    d.lijn(ax - 12 * cosf(hoek * RAD), ay - 12 * sinf(hoek * RAD), ax + 12 * cosf(hoek * RAD),
           ay + 12 * sinf(hoek * RAD), kt, 4, true);
    d.drie(ax + 16 * cosf(hoek * RAD), ay + 16 * sinf(hoek * RAD), ax + 6 * cosf((hoek - 35) * RAD),
           ay + 6 * sinf((hoek - 35) * RAD), ax + 6 * cosf((hoek + 35) * RAD), ay + 6 * sinf((hoek + 35) * RAD), kt);
    d.tekst(298, 196, 92, per_u > 1.0f ? "STIJGT" : per_u < -1.0f ? "DAALT" : "STABIEL", F18, kt);
    snprintf(b, sizeof(b), "%+.1f HPA/U", per_u);
    komma(b);
    d.tekst(298, 222, 92, b, F12, 0xBBBBCC);
    d.tekst(262, 236, 126, per_u > 1.0f ? "BETER WEER" : per_u < -1.0f ? "SLECHTER WEER" : "", F12, kt);
  }
  d.end();
  lv_obj_invalidate(c);
}

// ================================================================ 4.10 STOPWATCH
// Analogue stopwatch: 60 s dial with a sweeping hand and a 30 minute sub-dial, the digital time, and the laps
// as bars (fastest green, slowest red).
struct StopStaat {
  Achtergrond bg;
  uint32_t laatst = 0xFFFFFFFF;
  size_t rondes = 9999;
};

inline void stop_fmt(uint32_t ms, char *b, size_t n) {
  unsigned cs = (ms / 10) % 100, s = (ms / 1000) % 60, m = (ms / 60000) % 60, h = ms / 3600000;
  if (h)
    snprintf(b, n, "%u:%02u:%02u,%02u", h, m, s, cs);
  else
    snprintf(b, n, "%02u:%02u,%02u", m, s, cs);
}

inline void teken_stopwatch(lv_obj_t *c, StopStaat &s, uint32_t t, bool loopt, const std::vector<uint32_t> &r) {
  if (t == s.laatst && r.size() == s.rondes)
    return;
  s.laatst = t;
  s.rondes = r.size();
  const int CX = 100, CY = 100, R = 96;
  const int SX = CX, SY = CY + 40, SR = 22;   // minute sub-dial
  char b[40];
  Doek d(c);
  if (!begin_frame(c, s.bg)) {
    d.begin();
    d.cirkel(CX, CY, R, PANEEL);
    d.ring(CX, CY, R, BL, 3);
    for (int i = 0; i < 300; i++) {   // fifths of a second
      float a = i * 1.2f - 90;
      bool sec = i % 5 == 0, vijf = i % 25 == 0;
      if (vijf)
        d.straal(CX, CY, R - 16, R - 3, a, WIT, 2);
      else if (sec)
        d.straal(CX, CY, R - 9, R - 3, a, PE, 1);
      else if (i % 5 == 2)
        d.straal(CX, CY, R - 5, R - 3, a, GRIJS, 1);
    }
    for (int v = 5; v <= 60; v += 5) {
      snprintf(b, sizeof(b), "%d", v);
      float a = v * 6.0f - 90;
      d.midden((int) Doek::px(CX, R - 28, a), (int) Doek::py(CY, R - 28, a), b, F15, BL);
    }
    d.cirkel(SX, SY, SR, 0x10141C);
    d.ring(SX, SY, SR, 0x3A4458, 1);
    for (int m = 0; m < 30; m++)
      d.straal(SX, SY, SR - (m % 5 == 0 ? 6 : 3), SR - 1, m * 12.0f - 90, m % 5 == 0 ? PE : GRIJS, 1);
    d.rect(212, 70, 180, 176, PANEEL, 8);
    d.tekst(220, 72, 100, "RONDETIJDEN", F12, PE);
    d.end();
    bewaar(c, s.bg);
  }
  d.begin();
  // hands
  float sec = (t % 60000) / 1000.0f;
  float mn = (t % 1800000) / 60000.0f;
  float am = mn * 12.0f - 90;
  d.straal(SX, SY, 0, SR - 4, am, OR, 2, true);
  d.cirkel(SX, SY, 3, OR);
  float as = sec * 6.0f - 90;
  uint32_t kh = loopt ? OR : (t > 0 ? PE : GRIJS);
  d.straal(CX, CY, -18, R - 6, as, kh, 3, true);
  d.cirkel(CX, CY, 7, kh);
  d.cirkel(CX, CY, 3, ZW);
  // digital time
  stop_fmt(t, b, sizeof(b));
  d.tekst(204, 0, 188, b, F44, loopt ? OR : t > 0 ? PE : GRIJS, LV_TEXT_ALIGN_RIGHT);
  d.tekst(204, 50, 188, loopt ? "LOOPT" : t > 0 ? "GESTOPT" : "KLAAR", F12, loopt ? GROEN : GRIJS,
          LV_TEXT_ALIGN_RIGHT);
  // laps: newest at the top, up to 6; bar length = lap time vs slowest
  size_t n = r.size();
  if (n == 0) {
    d.tekst(220, 100, 168, "TIK RONDE TERWIJL HIJ LOOPT", F12, GRIJS);
  } else {
    uint32_t snel = 0xFFFFFFFF, traag = 0;
    for (size_t i = 0; i < n; i++) {
      uint32_t lap = r[i] - (i ? r[i - 1] : 0);
      snel = std::min(snel, lap);
      traag = std::max(traag, lap);
    }
    int regel = 0;
    for (int i = (int) n - 1; i >= 0 && regel < 6; i--, regel++) {
      uint32_t lap = r[i] - (i ? r[i - 1] : 0);
      uint32_t k = n > 1 && lap == snel ? GROEN : n > 1 && lap == traag ? RD : PE;
      int y = 90 + regel * 26;
      snprintf(b, sizeof(b), "R%d", i + 1);
      d.tekst(220, y, 34, b, F15, k);
      stop_fmt(lap, b, sizeof(b));
      d.tekst(254, y, 130, b, F15, WIT, LV_TEXT_ALIGN_RIGHT);
      int bw = traag ? (int) (130.0f * lap / traag) : 0;
      d.rect(254, y + 19, std::max(2, bw), 3, k, 1);
    }
  }
  d.end();
  lv_obj_invalidate(c);
}

// ================================================================ 4.13 LICHT & SPECTRUM
// The spectrum as a rainbow-filled curve over 400..700 nm through the 8 colour channels, NIR as its own bar,
// a swatch with the colour of the light and a colour temperature scale from warm to cool.
inline uint32_t golf_rgb(float nm) {
  float r = 0, g = 0, b = 0;
  if (nm < 440) {
    r = (440 - nm) / 60;
    b = 1;
  } else if (nm < 490) {
    g = (nm - 440) / 50;
    b = 1;
  } else if (nm < 510) {
    g = 1;
    b = (510 - nm) / 20;
  } else if (nm < 580) {
    r = (nm - 510) / 70;
    g = 1;
  } else if (nm < 645) {
    r = 1;
    g = (645 - nm) / 65;
  } else {
    r = 1;
  }
  float f = nm < 420 ? 0.35f + 0.65f * (nm - 380) / 40 : nm > 680 ? std::max(0.35f, 1 - (nm - 680) / 60) : 1;
  r = std::max(0.0f, std::min(1.0f, r)) * f;
  g = std::max(0.0f, std::min(1.0f, g)) * f;
  b = std::max(0.0f, std::min(1.0f, b)) * f;
  return ((uint32_t) (r * 255) << 16) | ((uint32_t) (g * 255) << 8) | (uint32_t) (b * 255);
}

// colour of a black body at temperature k (Tanner Helland's fit)
inline uint32_t kelvin_rgb(float k) {
  float t = k / 100, r, g, b;
  if (t <= 66) {
    r = 255;
    g = 99.47f * logf(t) - 161.12f;
    b = t <= 19 ? 0 : 138.52f * logf(t - 10) - 305.04f;
  } else {
    r = 329.7f * powf(t - 60, -0.1332f);
    g = 288.12f * powf(t - 60, -0.0755f);
    b = 255;
  }
  auto kl = [](float v) { return (uint32_t) std::max(0.0f, std::min(255.0f, v)); };
  return (kl(r) << 16) | (kl(g) << 8) | kl(b);
}

struct LichtStaat {
  Achtergrond bg;
};

// ch: 8 channels (any scale), nir; lux / cct < 0 = unknown; licht_pct / ir_pct; flikker text
inline void teken_licht(lv_obj_t *c, LichtStaat &s, const float *ch, float nir, float lux, float cct, bool vol,
                        float licht_pct, float ir_pct, const char *flikker, bool led) {
  // canvas 392 x 206 (IJK − / IJK + are pills below): readout 0..44, spectrum 46..146, kelvin scale 166..186
  const int W = 392, SX = 12, SW = 324, SY = 46, SH = 100;
  static const float NM[8] = {415, 445, 480, 515, 555, 590, 630, 680};
  char b[64];
  auto nm_x = [&](float nm) { return SX + (nm - 400) / 300.0f * SW; };
  Doek d(c);
  if (!begin_frame(c, s.bg)) {
    d.begin();
    d.rect(SX, SY, SW, SH, 0x0E1018, 4);
    for (int nm = 400; nm <= 700; nm += 50) {
      int x = (int) nm_x(nm);
      d.lijn(x, SY + 2, x, SY + SH - 2, 0x22283A, 1);
      snprintf(b, sizeof(b), "%d", nm);
      d.tekst(x - 20, SY + SH + 2, 40, b, F12, GRIJS, LV_TEXT_ALIGN_CENTER);
    }
    d.tekst(SX + SW - 40, SY + SH + 14, 44, "NM", F12, GRIJS, LV_TEXT_ALIGN_RIGHT);
    d.rect(SX + SW + 10, SY, W - SX - SW - 10, SH, 0x0E1018, 4);
    d.tekst(SX + SW + 10, SY + SH + 2, W - SX - SW - 10, "NIR", F12, GRIJS, LV_TEXT_ALIGN_CENTER);
    // colour temperature scale 2000..8000 K
    for (int x = 0; x < 300; x += 2)
      d.rect(46 + x, 176, 2, 10, kelvin_rgb(2000 + x * 20));
    d.tekst(0, 172, 44, "WARM", F12, OR);
    d.tekst(348, 172, 44, "KOEL", F12, BL, LV_TEXT_ALIGN_RIGHT);
    d.end();
    bewaar(c, s.bg);
  }
  d.begin();
  float mx = 1e-6f;
  for (int i = 0; i < 8; i++)
    mx = std::max(mx, ch[i]);
  // top line: lux, colour temperature, swatch
  snprintf(b, sizeof(b), vol ? "VERZADIGD" : lux >= 0 ? "≈ %.0f LUX" : "-- LUX", lux);
  d.tekst(0, 0, 170, b, F30, OR);
  if (cct > 0)
    snprintf(b, sizeof(b), "≈ %.0f K", roundf(cct / 50) * 50);
  else
    snprintf(b, sizeof(b), "-- K");
  d.tekst(170, 6, 130, b, F24, PE, LV_TEXT_ALIGN_CENTER);
  uint32_t swatch = cct > 0 ? kelvin_rgb(cct) : GRIJS;
  d.cirkel(W - 22, 20, 18, swatch);
  d.ring(W - 22, 20, 18, WIT, 1);
  if (led)
    d.tekst(W - 90, 30, 60, "LED AAN", F12, OR, LV_TEXT_ALIGN_RIGHT);
  int piek = 0;
  for (int i = 1; i < 8; i++)
    if (ch[i] > ch[piek])
      piek = i;
  // marker of the strongest colour
  float xp = nm_x(NM[piek]);
  snprintf(b, sizeof(b), "PIEK %.0f NM", NM[piek]);
  d.tekst((int) xp - 40, SY + 2, 80, b, F12, WIT, LV_TEXT_ALIGN_CENTER);
  // NIR bar relative to the strongest visible channel
  float hn = std::min(1.0f, nir / mx) * (SH - 6);
  d.rect(SX + SW + 16, SY + SH - 3 - (int) hn, W - SX - SW - 22, (int) hn, 0x884444, 3);
  // colour temperature marker
  if (cct > 0) {
    float x = 46 + std::max(0.0f, std::min(300.0f, (cct - 2000) / 20));
    d.drie(x, 174, x - 5, 166, x + 5, 166, WIT);
  }
  snprintf(b, sizeof(b), "LICHT %.0f %% · IR %.0f %% · FLIKKER %s", licht_pct, ir_pct, flikker);
  d.tekst(0, 190, W, b, F12, PE);
  d.end();
  // rainbow fill under the curve (linear between the channel centres, falling off at the ends)
  Pixels px(c);
  if (px.p == nullptr)
    return;
  for (int x = 0; x < SW; x++) {
    float nm = 400 + x * 300.0f / SW;
    float v;
    if (nm <= NM[0])
      v = ch[0] * std::max(0.0f, (nm - 395) / (NM[0] - 395));
    else if (nm >= NM[7])
      v = ch[7] * std::max(0.0f, (705 - nm) / (705 - NM[7]));
    else {
      int i = 0;
      while (i < 6 && nm > NM[i + 1])
        i++;
      float f = (nm - NM[i]) / (NM[i + 1] - NM[i]);
      f = f * f * (3 - 2 * f);   // smooth step between channels
      v = ch[i] + (ch[i + 1] - ch[i]) * f;
    }
    int h = (int) (std::min(1.0f, v / mx) * (SH - 22));
    uint32_t k = golf_rgb(nm);
    uint16_t k1 = Pixels::k565(k);
    // lighter edge on top
    uint16_t kt = Pixels::k565(WIT);
    int ytop = SY + SH - 3 - h;
    for (int y = ytop; y < SY + SH - 3; y++)
      px.zet(SX + x, y, y < ytop + 2 ? kt : k1);
  }
  lv_obj_invalidate(c);
}

}  // namespace mt
