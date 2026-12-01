#pragma once
// M.A.R.S. 14 - drawings for 4.3 LASERAFSTAND and 4.14 CO2-METER.
// Uses the helpers in mars_teken.h (Doek, Achtergrond, Pixels, colours, fonts).

#include "mars_teken.h"

namespace mt {

// arc without swapping: from a0 clockwise to a1 (degrees, may pass 360)
inline void boog_cw(Doek &d, int cx, int cy, int r, int w, float a0, float a1, uint32_t k, bool rond = false) {
  if (a1 - a0 < 0.3f)
    return;
  lv_draw_arc_dsc_t ds;
  lv_draw_arc_dsc_init(&ds);
  ds.center.x = cx;
  ds.center.y = cy;
  ds.radius = r;
  ds.width = w;
  ds.start_angle = fmodf(a0, 360.0f);
  ds.end_angle = fmodf(a1, 360.0f);
  ds.color = C(k);
  ds.rounded = rond;
  lv_draw_arc(&d.layer, &ds);
}

// ================================================================ 4.3 LASERAFSTAND
// Side view to scale: M.A.R.S., a pulsing beam, the measuring cone of the sensor (27 degrees) and the target with
// the size of the measuring spot. Big distance, speed (approaching / moving away), and per mode: AFSTAND (graph
// of the last 10 s), OPPERVLAK (L x B), INHOUD (L x B x H), PYTHAGORAS (height from a slanted and a level measurement).
constexpr int LA_N = 100;
struct LaserStaat {
  Achtergrond bg;
  float hist[LA_N] = {};
  int kop = 0;
  float mm = NAN;
  bool ok = false;
  float v = 0;   // speed in m/s, + = moving away
  float vorig = NAN;
  uint32_t t_vorig = 0;
  float fase = 0;
  // GEMIDDELD: the last LA_GEM valid measurements
  float ring[25] = {};
  int rn = 0, rk = 0;
  bool gem = false;
  float gem_mm = NAN, gem_sd = 0;
};
inline LaserStaat LASER;   // shared: drawing, and MEET takes the average from here

// reference point: the driver is calibrated from the case FRONT (laser hole, 28-11); the case is 148 mm long
constexpr float LA_ACHTER_MM = 148.0f;              // from the back
inline float laser_vanaf(float voor_mm, bool achter) {
  if (std::isnan(voor_mm)) return voor_mm;
  return achter ? voor_mm + LA_ACHTER_MM : voor_mm;
}

inline void laser_meet(LaserStaat &s, float mm, bool ok, uint32_t nu) {
  s.mm = mm;
  s.ok = ok;
  if (ok) {
    s.ring[s.rk] = mm;
    s.rk = (s.rk + 1) % 25;
    s.rn = std::min(25, s.rn + 1);
    float som = 0, kw = 0;
    for (int i = 0; i < s.rn; i++)
      som += s.ring[i];
    s.gem_mm = som / s.rn;
    for (int i = 0; i < s.rn; i++)
      kw += (s.ring[i] - s.gem_mm) * (s.ring[i] - s.gem_mm);
    s.gem_sd = sqrtf(kw / s.rn);
  }
  s.hist[s.kop] = ok ? mm : NAN;
  s.kop = (s.kop + 1) % LA_N;
  if (ok && !std::isnan(s.vorig) && nu > s.t_vorig) {
    float v = (mm - s.vorig) / (float) (nu - s.t_vorig);   // mm per ms = m per s
    s.v += 0.3f * (v - s.v);
  } else if (!ok) {
    s.v *= 0.8f;
  }
  if (ok) {
    s.vorig = mm;
    s.t_vorig = nu;
  }
}

inline void meter_tekst(char *b, size_t n, float mm) {
  snprintf(b, n, "%.3f", mm / 1000.0f);
  komma(b);
}

inline void teken_laser(lv_obj_t *c, LaserStaat &s, int modus, bool houd, const float *vak, int n_vak, float mn,
                        float mx, float hz, bool precies, const char *status, bool kapot, bool smal = false,
                        float sig = 0, float amb = 0, bool achter = false) {
  const int W = 392, BY = 42, X0L = 30, X1L = 380;
  const float PX = (X1L - X0L) / 4000.0f;   // px per mm, 4 m wide
  char b[64];
  Doek d(c);
  if (!begin_frame(c, s.bg)) {
    d.begin();
    d.rect(0, 0, W, 96, 0x0B0E16, 6);
    // scale 0..4 m
    for (int i = 0; i <= 8; i++) {
      int x = X0L + (int) (i * 500 * PX);
      d.lijn(x, 84, x, i % 2 ? 88 : 92, i % 2 ? GRIJS : PE, 1);
      if (i % 2 == 0 && i > 0) {
        snprintf(b, sizeof(b), "%d M", i / 2);
        d.tekst(x - 30, 76, 28, b, F12, GRIJS, LV_TEXT_ALIGN_RIGHT);
      }
    }
    // M.A.R.S. itself
    d.rect(2, 26, 24, 32, OR, 6);
    d.cirkel(24, BY, 5, ZW);
    d.cirkel(24, BY, 3, RD);
    // canvas 392 x 206: side view 0..96, readout 96..160, mode panel 162..206 (PRECIES / BUNDEL are pills below)
    d.rect(0, 162, W, 44, PANEEL, 8);
    d.end();
    bewaar(c, s.bg);
  }
  d.begin();
  // reference point: bar on the front (laser, red) or back edge (yellow, stands out) of M.A.R.S. in the side view
  const uint32_t kref = achter ? 0xFFCC33 : RD;
  d.rect(achter ? 0 : 25, 22, 3, 40, kref, 1);
  d.rect(0, 66, 96, 20, kref, 10);   // pill: tap the side view to switch
  d.tekst(0, 69, 96, achter ? "VANAF ACHTER" : "VANAF VOOR", F12, ZW, LV_TEXT_ALIGN_CENTER);
  bool ok = s.ok && !kapot;
  float mm = std::isnan(s.mm) ? 0 : s.mm;
  float tx = X0L + std::min(mm, 4000.0f) * PX;
  // measuring cone (half angle 13.5 degrees) and spot size
  if (mm > 0) {
    float half = std::min(46.0f, (tx - X0L) * (smal ? 0.13f : 0.24f));   // half cone: 13.5 deg wide, ~7.5 narrow
    d.drie(X0L - 4, BY, tx, BY - half, tx, BY + half, BL, 40);
    d.lijn(X0L - 4, BY, tx, BY - half, BL, 1, false, 120);
    d.lijn(X0L - 4, BY, tx, BY + half, BL, 1, false, 120);
    // target wall
    d.rect((int) tx, (int) (BY - half - 6), 5, (int) (2 * half + 12), ok ? GROEN : GRIJS, 2);
    snprintf(b, sizeof(b), "VLEK Ø %.0f CM", mm * (smal ? 0.26f : 0.48f) / 10.0f);
    if (tx > 140)
      d.tekst((int) tx - 128, 2, 120, b, F12, PE, LV_TEXT_ALIGN_RIGHT);
    else
      d.tekst((int) tx + 10, 2, 120, b, F12, PE);
  }
  // pulsing beam: dots running from M.A.R.S. to the target
  if (!houd && mm > 0) {
    s.fase = fmodf(s.fase + 9.0f, 24.0f);
    d.lijn(X0L - 4, BY, tx, BY, RD, 1);
    for (float x = X0L + s.fase; x < tx; x += 24)
      d.cirkel((int) x, BY, 2, RD);
  }
  // big readout
  if (kapot) {
    d.tekst(0, 98, 240, "GEEN LASER", F44, RD);
  } else if (mm > 0) {
    bool gem = s.gem && s.rn >= 3;   // GEMIDDELD: show the average of the last valid measurements
    float toon = gem ? s.gem_mm : mm;
    meter_tekst(b, sizeof(b), toon);
    d.tekst(0, 94, 200, b, F44, (ok || gem) ? (houd ? PE : gem ? GROEN : BL) : GRIJS, LV_TEXT_ALIGN_RIGHT);
    d.tekst(204, 118, 30, "M", F24, BL);
    if (gem)
      snprintf(b, sizeof(b), "GEMIDDELD %dX · ± %.0f MM", s.rn, s.gem_sd);
    else
      snprintf(b, sizeof(b), "%.0f MM · VANAF %s", mm, achter ? "ACHTER" : "VOOR");
    komma(b);
    d.tekst(0, 142, 200, b, F15, achter && !gem ? 0xFFCC33 : 0xBBBBCC, LV_TEXT_ALIGN_RIGHT);
  } else {
    d.tekst(0, 94, 200, "--", F44, GRIJS, LV_TEXT_ALIGN_RIGHT);
  }
  // speed + status
  const char *bew = fabsf(s.v) < 0.03f ? "STIL" : s.v < 0 ? "NADERT" : "VERWIJDERT";
  uint32_t kb = fabsf(s.v) < 0.03f ? GROEN : s.v < 0 ? OR : LI;
  d.tekst(250, 96, 142, bew, F18, kb);
  if (fabsf(s.v) >= 0.03f) {
    snprintf(b, sizeof(b), "%.2f M/S", fabsf(s.v));
    komma(b);
    d.tekst(250, 116, 142, b, F15, kb);
  }
  d.tekst(250, 133, 142, houd ? "VASTGEHOUDEN" : status, F12, houd ? PE : ok ? GROEN : OR);
  // returned signal and background light (kcps): weak signal or much background = no valid distance
  snprintf(b, sizeof(b), "SIGNAAL %.0f · OMGEVING %.0f", sig, amb);
  d.tekst(250, 146, 142, b, F12, sig < 400 || amb > 2000 ? OR : GRIJS);
  (void) hz;
  (void) precies;
  // mode panel (y 162..206); the mode name is on the MODUS side button
  if (modus == 0) {
    d.tekst(8, 163, 120, "AFSTAND · 10 S", F12, OR);
    if (mn < 1e8f) {
      char a1[16], a2[16];
      meter_tekst(a1, sizeof(a1), mn);
      meter_tekst(a2, sizeof(a2), mx);
      snprintf(b, sizeof(b), "MIN %s · MAX %s M", a1, a2);
      d.tekst(160, 163, 226, b, F12, LI, LV_TEXT_ALIGN_RIGHT);
    }
    // graph of the last 10 s
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < LA_N; i++)
      if (!std::isnan(s.hist[i])) {
        lo = std::min(lo, s.hist[i]);
        hi = std::max(hi, s.hist[i]);
      }
    if (hi >= lo) {
      if (hi - lo < 20) {
        float m = (hi + lo) / 2;
        lo = m - 10;
        hi = m + 10;
      }
      float px = -1, py = 0;
      for (int i = 0; i < LA_N; i++) {
        float v = s.hist[(s.kop + i) % LA_N];
        if (std::isnan(v)) {
          px = -1;
          continue;
        }
        float x = 8 + i * (W - 16) / (float) (LA_N - 1);
        float y = 202 - (v - lo) / (hi - lo) * 24;
        if (px >= 0)
          d.lijn(px, py, x, y, BL, 2);
        px = x;
        py = y;
      }
    }
    d.end();
    lv_obj_invalidate(c);
    return;
  }
  // measurement slots
  const char *vn[4][3] = {{"", "", ""}, {"LENGTE", "BREEDTE", ""}, {"LENGTE", "BREEDTE", "HOOGTE"},
                          {"SCHUIN", "RECHT", ""}};
  int nmax = modus == 2 ? 3 : 2;
  for (int i = 0; i < nmax; i++) {
    int x = 8 + i * 84;
    bool klaar = i < n_vak;
    bool volgende = i == n_vak;
    d.rect(x, 165, 78, 38, klaar ? DONKER : 0x10141C, 8);
    if (volgende)
      d.rand(x, 165, 78, 38, OR, 2, 8);
    d.tekst(x, 166, 78, vn[modus][i], F12, volgende ? OR : PE, LV_TEXT_ALIGN_CENTER);
    if (klaar) {
      meter_tekst(b, sizeof(b), vak[i]);
      d.tekst(x, 180, 78, b, F18, WIT, LV_TEXT_ALIGN_CENTER);
    }
  }
  int rx = 8 + nmax * 84;
  if (n_vak >= nmax) {
    float a = vak[0] / 1000.0f, bb = vak[1] / 1000.0f, cc = nmax > 2 ? vak[2] / 1000.0f : 0;
    if (modus == 1)
      snprintf(b, sizeof(b), "%.2f M²", a * bb);
    else if (modus == 2) {
      float v = a * bb * cc;
      snprintf(b, sizeof(b), v < 1 ? "%.0f LITER" : "%.2f M³", v < 1 ? v * 1000 : v);
    } else
      snprintf(b, sizeof(b), a > bb ? "H = %.2f M" : "SCHUIN < RECHT?", sqrtf(std::max(0.0f, a * a - bb * bb)));
    komma(b);
    d.tekst(rx, 163, W - rx - 6, b, F24, GROEN, LV_TEXT_ALIGN_RIGHT);
    d.tekst(rx, 191, W - rx - 6, "TIK MEET VOOR OPNIEUW", F12, GRIJS, LV_TEXT_ALIGN_RIGHT);
  } else {
    snprintf(b, sizeof(b), "MIK OP DE %s", vn[modus][n_vak]);
    d.tekst(rx, 166, W - rx - 6, b, F15, PE, LV_TEXT_ALIGN_RIGHT);
    d.tekst(rx, 184, W - rx - 6, "EN TIK MEET", F15, OR, LV_TEXT_ALIGN_RIGHT);
  }
  d.end();
  lv_obj_invalidate(c);
}

// ================================================================ 4.14 CO2-METER
// Ring gauge 400..2400 ppm with air quality zones, the value large in the middle, advice, rate of change with the
// time until 1200 ppm, and the last hour as a graph with the 800 / 1200 ppm lines.
struct Co2Staat {
  Achtergrond bg;
  float laatst = -1;
  int n_laatst = -1;
};

inline uint32_t co2_kleur(float p) { return p < 800 ? GROEN : p < 1200 ? 0xDDDD55 : p < 2000 ? OR : RD; }

inline void teken_co2(lv_obj_t *c, Co2Staat &s, float ppm, const float *hist, int n, float helling) {
  if (ppm == s.laatst && n == s.n_laatst && s.bg.klaar)
    return;
  s.laatst = ppm;
  s.n_laatst = n;
  const int W = 392, CX = 100, CY = 122, R = 96;
  auto hoek = [](float p) { return 135.0f + (std::max(400.0f, std::min(2400.0f, p)) - 400.0f) / 2000.0f * 270.0f; };
  char b[48];
  Doek d(c);
  if (!begin_frame(c, s.bg)) {
    d.begin();
    boog_cw(d, CX, CY, R - 6, 12, hoek(400), hoek(800), GROEN);
    boog_cw(d, CX, CY, R - 6, 12, hoek(800), hoek(1200), 0xDDDD55);
    boog_cw(d, CX, CY, R - 6, 12, hoek(1200), hoek(2000), OR);
    boog_cw(d, CX, CY, R - 6, 12, hoek(2000), hoek(2400), RD);
    for (int p = 400; p <= 2400; p += 100) {
      bool groot = p % 400 == 0;
      d.straal(CX, CY, R + 2, R + (groot ? 12 : 6), hoek(p), groot ? PE : GRIJS, groot ? 2 : 1);
    }
    const int lab[4] = {400, 800, 1200, 2000};
    for (int p : lab) {
      snprintf(b, sizeof(b), "%d", p);
      d.midden((int) Doek::px(CX, R + 24, hoek(p)), (int) Doek::py(CY, R + 24, hoek(p)), b, F12, GRIJS);
    }
    d.rect(212, 132, 180, 120, PANEEL, 8);
    d.tekst(220, 134, 160, "LAATSTE UUR", F12, PE);
    d.end();
    bewaar(c, s.bg);
  }
  d.begin();
  if (std::isnan(ppm)) {
    d.midden(CX, CY - 8, "--", F44, GRIJS);
    d.tekst(212, 4, 180, "SENSOR WARMT OP", F18, GRIJS);
    d.tekst(212, 30, 180, "EERSTE METING NA ±5 S", F12, GRIJS);
  } else {
    uint32_t k = co2_kleur(ppm);
    // value arc on the inside + marker
    boog_cw(d, CX, CY, R - 20, 6, hoek(400), hoek(ppm), k, true);
    float a = hoek(ppm);
    d.cirkel((int) Doek::px(CX, R - 6, a), (int) Doek::py(CY, R - 6, a), 9, WIT);
    d.cirkel((int) Doek::px(CX, R - 6, a), (int) Doek::py(CY, R - 6, a), 6, k);
    snprintf(b, sizeof(b), "%.0f", ppm);
    d.midden(CX, CY - 10, b, F44, k);
    d.midden(CX, CY + 24, "PPM CO2", F12, PE);
    const char *kw = ppm < 800 ? "FRIS" : ppm < 1200 ? "MATIG" : ppm < 2000 ? "SLECHT" : "ZEER SLECHT";
    const char *ad = ppm < 800 ? "GEEN ACTIE NODIG" : ppm < 1200 ? "VENTILEREN AANBEVOLEN" : ppm < 2000
                     ? "RAAM OF ROOSTER OPEN" : "NU VENTILEREN!";
    d.midden(CX, CY + 48, kw, F18, k);
    d.tekst(212, 0, 180, kw, F30, k);
    d.tekst(212, 38, 180, ad, F15, PE);
    // rate of change
    if (!std::isnan(helling)) {
      if (fabsf(helling) < 1.0f)
        snprintf(b, sizeof(b), "STABIEL");
      else
        snprintf(b, sizeof(b), "%+.0f PPM/MIN", helling);
      d.tekst(212, 64, 180, b, F18, fabsf(helling) < 1 ? GROEN : helling > 0 ? OR : BL);
      if (helling > 1.0f && ppm < 1200) {
        snprintf(b, sizeof(b), "1200 PPM OVER ≈ %.0f MIN", (1200 - ppm) / helling);
        d.tekst(212, 90, 180, b, F12, OR);
      } else if (helling < -1.0f && ppm > 800) {
        snprintf(b, sizeof(b), "800 PPM OVER ≈ %.0f MIN", (ppm - 800) / -helling);
        d.tekst(212, 90, 180, b, F12, BL);
      }
    } else {
      d.tekst(212, 64, 180, "TREND VOLGT", F15, GRIJS);
    }
  }
  // graph of the last hour, lines at 800 and 1200
  const int GX = 218, GY = 150, GW = 168, GH = 96;
  float lo = 400, hi = 1600;
  for (int i = 0; i < n; i++)
    if (!std::isnan(hist[i]))
      hi = std::max(hi, hist[i] + 100);
  auto gy = [&](float p) { return GY + GH - (std::max(lo, std::min(hi, p)) - lo) / (hi - lo) * GH; };
  d.lijn(GX, gy(800), GX + GW, gy(800), 0x556633, 1);
  d.lijn(GX, gy(1200), GX + GW, gy(1200), 0x665522, 1);
  float px = -1, py = 0;
  for (int i = 0; i < n; i++) {
    if (std::isnan(hist[i])) {
      px = -1;
      continue;
    }
    float x = GX + GW * i / (float) std::max(1, n - 1), y = gy(hist[i]);
    if (px >= 0)
      d.lijn(px, py, x, y, co2_kleur(hist[i]), 2);
    px = x;
    py = y;
  }
  if (n < 2)
    d.tekst(GX, GY + 40, GW, "VERZAMELEN ...", F12, GRIJS, LV_TEXT_ALIGN_CENTER);
  d.end();
  lv_obj_invalidate(c);
}

}  // namespace mt
