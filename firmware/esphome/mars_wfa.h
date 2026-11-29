#pragma once
// M.A.R.S. 14 - 4.15 WIFI-ANALYSE.
// A background task scans the 2.4 GHz band (all channels, or one channel fast while hunting a network) and keeps
// the result; the page draws it as channel hills, a radar, a list, or a signal meter for one access point.
// The scan runs in its own task so the screen keeps moving (a full scan takes about 1.5 s). ESPHome's own wifi
// component also reacts to "scan done" and logs a harmless warning when we already took the records.

#include <algorithm>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esphome/core/hal.h"
#include "mars_teken.h"

namespace wfa {

struct Ap {
  char ssid[33];
  uint8_t bssid[6];
  int8_t rssi;
  uint8_t ch;    // primary channel
  int8_t ch2;    // 0 = 20 MHz, +1 = HT40 above, -1 = HT40 below
  uint8_t auth;
  uint8_t std;   // 6 = wifi 6 (ax), 4 = wifi 4 (n), 3 = g, 2 = b
  float rssi_f;  // smoothed signal
  uint32_t gezien;   // millis() of the last scan that saw it
};
constexpr uint32_t VERGEET_MS = 20000;   // a transmitter stays on screen this long after it was last seen
constexpr uint32_t OUD_MS = 7000;        // after this it is drawn faded / grey

struct Scanner {
  std::mutex mu;
  std::vector<Ap> aps;
  uint32_t tel = 0;                 // finished scans
  volatile bool actief = false;     // page open: keep scanning
  volatile bool loopt = false;      // task alive
  volatile uint8_t kanaal = 0;      // 0 = all channels, else only this one (fast, for ZOEKEN)
  volatile bool pauze = false;
};
inline Scanner &S() {
  static Scanner s;
  return s;
}

inline void taak(void *) {
  auto &s = S();
  while (s.actief) {
    if (s.pauze) {
      vTaskDelay(pdMS_TO_TICKS(200));
      continue;
    }
    wifi_scan_config_t cfg = {};
    cfg.show_hidden = true;
    cfg.channel = s.kanaal;
    cfg.scan_type = WIFI_SCAN_TYPE_ACTIVE;
    cfg.scan_time.active.min = 60;
    cfg.scan_time.active.max = 120;
    uint8_t kan = s.kanaal;
    if (esp_wifi_scan_start(&cfg, true) == ESP_OK) {
      uint16_t n = 0;
      esp_wifi_scan_get_ap_num(&n);
      if (n > 40)
        n = 40;
      std::vector<wifi_ap_record_t> rec(n);
      std::vector<Ap> v;
      if (n > 0 && esp_wifi_scan_get_ap_records(&n, rec.data()) == ESP_OK) {
        v.reserve(n);
        for (uint16_t i = 0; i < n; i++) {
          Ap a{};
          memcpy(a.ssid, rec[i].ssid, 32);
          a.ssid[32] = 0;
          memcpy(a.bssid, rec[i].bssid, 6);
          a.rssi = rec[i].rssi;
          a.ch = rec[i].primary;
          a.ch2 = rec[i].second == WIFI_SECOND_CHAN_ABOVE ? 1 : rec[i].second == WIFI_SECOND_CHAN_BELOW ? -1 : 0;
          a.auth = (uint8_t) rec[i].authmode;
          a.std = rec[i].phy_11ax ? 6 : rec[i].phy_11n ? 4 : rec[i].phy_11g ? 3 : 2;
          a.rssi_f = a.rssi;
          a.gezien = esphome::millis();
          v.push_back(a);
        }
      }
      // merge instead of replace: a scan often misses a few (weak) transmitters, and an empty result usually
      // means ESPHome took the records first -> ignore it. Signal is smoothed; unseen transmitters age out.
      if (!v.empty()) {
        std::lock_guard<std::mutex> l(s.mu);
        uint32_t nu = esphome::millis();
        for (auto &a : v) {
          bool gevonden = false;
          for (auto &b : s.aps)
            if (memcmp(a.bssid, b.bssid, 6) == 0) {
              float f = b.rssi_f + 0.4f * (a.rssi - b.rssi_f);
              b = a;
              b.rssi_f = f;
              b.rssi = (int8_t) lroundf(f);
              gevonden = true;
            }
          if (!gevonden)
            s.aps.push_back(a);
        }
        s.aps.erase(std::remove_if(s.aps.begin(), s.aps.end(),
                                   [nu](const Ap &a) { return nu - a.gezien > VERGEET_MS; }),
                    s.aps.end());
        (void) kan;
        s.tel++;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(s.kanaal ? 150 : 2000));
  }
  s.loopt = false;
  vTaskDelete(nullptr);
}

inline void start() {
  auto &s = S();
  s.actief = true;
  if (!s.loopt) {
    s.loopt = true;
    if (xTaskCreate(taak, "mars_wfa", 4096, nullptr, 4, nullptr) != pdPASS)
      s.loopt = false;
  }
}
inline void stop() { S().actief = false; }

// ---------------------------------------------------------------- page state
constexpr int HN = 60;
struct Hist {
  uint8_t bssid[6];
  int8_t r[HN];
  int kop = 0, n = 0;
};
struct Staat {
  std::vector<Ap> aps;           // sorted, strongest first
  std::vector<Hist> hist;
  uint32_t tel = 0xFFFFFFFF;
  uint8_t verbonden[6] = {};
  bool heeft_verbonden = false;
  uint8_t keuze[6] = {};
  bool heeft_keuze = false;
  float zwaai = 0;               // radar sweep angle
  float naald = -100;
  int vorige_modus = -1;
  mt::Achtergrond bg[4];
};
inline Staat &ST() {
  static Staat s;
  return s;
}

inline uint32_t kleur(const char *ssid) {
  static const uint32_t pal[8] = {mt::OR, mt::LI, mt::BL, mt::PE, 0x66CCCC, mt::GROEN, 0xDDDD55, mt::RD};
  uint32_t h = 5381;
  for (const char *p = ssid; *p; p++)
    h = h * 33 + (uint8_t) *p;
  return pal[h % 8];
}
inline const char *auth_t(uint8_t a) {
  switch (a) {
    case WIFI_AUTH_OPEN: return "OPEN";
    case WIFI_AUTH_WEP: return "WEP";
    case WIFI_AUTH_WPA_PSK: return "WPA";
    case WIFI_AUTH_WPA2_PSK: return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/2";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2-E";
    case WIFI_AUTH_WPA3_PSK: return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/3";
    case WIFI_AUTH_OWE: return "OWE";
    default: return "?";
  }
}
inline const char *naam(const Ap &a) { return a.ssid[0] ? a.ssid : "(VERBORGEN)"; }
inline bool oud(const Ap &a) { return esphome::millis() - a.gezien > OUD_MS; }
inline bool zelfde(const uint8_t *a, const uint8_t *b) { return memcmp(a, b, 6) == 0; }
inline float afstand_m(int rssi) { return powf(10.0f, (-40.0f - rssi) / 27.0f); }   // log-distance, n = 2.7

// take a new scan result (returns true when there was one)
inline bool bijwerken() {
  auto &st = ST();
  auto &s = S();
  wifi_ap_record_t info;
  st.heeft_verbonden = esp_wifi_sta_get_ap_info(&info) == ESP_OK;
  if (st.heeft_verbonden)
    memcpy(st.verbonden, info.bssid, 6);
  {
    std::lock_guard<std::mutex> l(s.mu);
    if (s.tel == st.tel)
      return false;
    st.tel = s.tel;
    st.aps = s.aps;
  }
  std::sort(st.aps.begin(), st.aps.end(), [](const Ap &a, const Ap &b) { return a.rssi > b.rssi; });
  for (auto &a : st.aps) {
    Hist *h = nullptr;
    for (auto &x : st.hist)
      if (zelfde(x.bssid, a.bssid))
        h = &x;
    if (h == nullptr && st.hist.size() < 48) {
      st.hist.push_back(Hist{});
      h = &st.hist.back();
      memcpy(h->bssid, a.bssid, 6);
    }
    if (h != nullptr) {
      h->r[h->kop] = a.rssi;
      h->kop = (h->kop + 1) % HN;
      h->n = std::min(HN, h->n + 1);
    }
  }
  return true;
}

inline const Ap *gekozen() {
  auto &st = ST();
  const uint8_t *z = st.heeft_keuze ? st.keuze : st.heeft_verbonden ? st.verbonden : nullptr;
  if (z == nullptr)
    return st.aps.empty() ? nullptr : &st.aps[0];
  for (auto &a : st.aps)
    if (zelfde(a.bssid, z))
      return &a;
  return nullptr;
}

// ---------------------------------------------------------------- drawing
using mt::Doek;

inline void teken_kanalen(lv_obj_t *c) {
  auto &st = ST();
  const int W = 392;
  auto X = [](float ch) { return 30.0f + (ch + 1) * 356.0f / 16.0f; };
  auto Y = [](float r) { return 196.0f - (std::max(-100.0f, std::min(-20.0f, r)) + 100) / 80.0f * 182.0f; };
  char b[64];
  Doek d(c);
  if (!mt::begin_frame(c, st.bg[0])) {
    d.begin();
    for (int r = -90; r <= -30; r += 20) {
      d.lijn(30, Y(r), W - 6, Y(r), 0x22283A, 1);
      snprintf(b, sizeof(b), "%d", r);
      d.tekst(0, (int) Y(r) - 8, 28, b, mt::F12, mt::GRIJS, LV_TEXT_ALIGN_RIGHT);
    }
    d.lijn(30, 196, W - 6, 196, mt::GRIJS, 1);
    for (int ch = 1; ch <= 13; ch++) {
      snprintf(b, sizeof(b), "%d", ch);
      d.tekst((int) X(ch) - 12, 199, 24, b, mt::F12, ch == 1 || ch == 6 || ch == 11 ? mt::PE : mt::GRIJS,
              LV_TEXT_ALIGN_CENTER);
    }
    d.tekst(0, 0, 60, "DBM", mt::F12, mt::GRIJS);
    d.end();
    mt::bewaar(c, st.bg[0]);
  }
  d.begin();
  // hills: weakest first so the strong ones are drawn on top
  for (int i = (int) st.aps.size() - 1; i >= 0; i--) {
    const Ap &a = st.aps[i];
    float mid = a.ch + a.ch2 * 2.0f, half = a.ch2 ? 4.0f : 2.0f;
    uint32_t k = oud(a) ? mt::GRIJS : kleur(a.ssid);
    bool hier = st.heeft_verbonden && zelfde(a.bssid, st.verbonden);
    float px = 0, py = 0;
    for (int j = 0; j <= 16; j++) {
      float t = -1 + j / 8.0f;   // -1..1
      float x = X(mid + t * half), y = 196 - (196 - Y(a.rssi)) * (1 - t * t);
      if (j > 0) {
        d.drie(px, py, x, y, x, 196, k, 28);
        d.drie(px, py, px, 196, x, 196, k, 28);
        d.lijn(px, py, x, y, hier ? mt::WIT : k, hier ? 3 : 2);
      }
      px = x;
      py = y;
    }
  }
  // labels of the strongest 8 at their peaks
  for (size_t i = 0; i < st.aps.size() && i < 8; i++) {
    const Ap &a = st.aps[i];
    float mid = a.ch + a.ch2 * 2.0f;
    char t[20];
    snprintf(t, sizeof(t), "%.12s", naam(a));
    d.tekst((int) X(mid) - 50, (int) Y(a.rssi) - 16, 100, t, mt::F12, oud(a) ? mt::GRIJS : kleur(a.ssid),
            LV_TEXT_ALIGN_CENTER);
  }
  // congestion on the non-overlapping channels 1 / 6 / 11 and advice
  float druk[3] = {0, 0, 0};
  const int kan[3] = {1, 6, 11};
  for (auto &a : st.aps) {
    float p = powf(10.0f, a.rssi / 10.0f);   // mW
    for (int k = 0; k < 3; k++) {
      float dch = fabsf((a.ch + a.ch2 * 2.0f) - kan[k]);
      float span = a.ch2 ? 6.0f : 4.0f;
      if (dch < span)
        druk[k] += p * (1 - dch / span);
    }
  }
  int beste = 0;
  for (int k = 1; k < 3; k++)
    if (druk[k] < druk[beste])
      beste = k;
  d.rect(0, 216, W, 36, mt::PANEEL, 6);
  d.tekst(6, 218, 80, "DRUKTE", mt::F12, mt::PE);
  for (int k = 0; k < 3; k++) {
    float db = druk[k] > 0 ? 10 * log10f(druk[k]) : -100;
    int w = (int) (std::max(0.0f, std::min(1.0f, (db + 95) / 60)) * 56);
    int x = 60 + k * 90;
    snprintf(b, sizeof(b), "K%d", kan[k]);
    d.tekst(x, 232, 24, b, mt::F12, k == beste ? mt::GROEN : mt::PE);
    d.rect(x + 24, 236, 58, 10, 0x0E1018, 3);
    d.rect(x + 25, 237, std::max(2, w), 8, k == beste ? mt::GROEN : w > 40 ? mt::RD : mt::OR, 3);
  }
  snprintf(b, sizeof(b), "ADVIES: KANAAL %d", kan[beste]);
  d.tekst(W - 130, 226, 124, b, mt::F15, mt::GROEN, LV_TEXT_ALIGN_RIGHT);
  snprintf(b, sizeof(b), "%d NETWERKEN", (int) st.aps.size());
  d.tekst(W - 130, 0, 124, b, mt::F12, mt::PE, LV_TEXT_ALIGN_RIGHT);
  d.end();
  lv_obj_invalidate(c);
}

inline float hoek_van(const uint8_t *bssid) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < 6; i++)
    h = (h ^ bssid[i]) * 16777619u;
  return (float) (h % 360);
}

inline void teken_radar(lv_obj_t *c) {
  auto &st = ST();
  const int CX = 120, CY = 126, R = 118;
  auto straal = [](int r) { return std::max(8.0f, std::min(1.0f, (-25.0f - r) / 70.0f) * 112.0f); };
  char b[64];
  Doek d(c);
  if (!mt::begin_frame(c, st.bg[1])) {
    d.begin();
    d.cirkel(CX, CY, R, 0x0A120E);
    for (int r = -85; r <= -40; r += 15)
      d.ring(CX, CY, (int) straal(r), 0x1E3A2A, 1);
    d.ring(CX, CY, R, mt::GROEN, 2);
    d.lijn(CX - R, CY, CX + R, CY, 0x1E3A2A, 1);
    d.lijn(CX, CY - R, CX, CY + R, 0x1E3A2A, 1);
    for (int r = -85; r <= -40; r += 15) {
      snprintf(b, sizeof(b), "%d", r);
      d.tekst(CX + 2, CY - (int) straal(r) - 1, 30, b, mt::F12, 0x2E6A4A);
    }
    d.rect(248, 0, 144, 252, mt::PANEEL, 8);
    d.end();
    mt::bewaar(c, st.bg[1]);
  }
  d.begin();
  // sweep with a fading trail
  st.zwaai = fmodf(st.zwaai + 9.0f, 360.0f);
  for (int i = 0; i < 10; i++)
    d.straal(CX, CY, 0, R - 2, st.zwaai - i * 3.0f, mt::GROEN, 3, false, (lv_opa_t) (200 - i * 19));
  for (auto &a : st.aps) {
    float ang = hoek_van(a.bssid), r = straal(a.rssi);
    float sinds = fmodf(st.zwaai - ang + 720.0f, 360.0f);   // degrees since the sweep passed
    lv_opa_t op = (lv_opa_t) std::max(60.0f, 255 - sinds * 0.6f);
    if (oud(a))
      op = 50;
    uint32_t k = kleur(a.ssid);
    bool hier = st.heeft_verbonden && zelfde(a.bssid, st.verbonden);
    int x = (int) Doek::px(CX, r, ang), y = (int) Doek::py(CY, r, ang);
    d.cirkel(x, y, hier ? 6 : 4, k, op);
    if (hier)
      d.ring(x, y, 9, mt::WIT, 1);
    if (sinds < 90 || hier) {
      char t[16];
      snprintf(t, sizeof(t), "%.10s", naam(a));
      d.tekst(x + 8, y - 8, 90, t, mt::F12, k, LV_TEXT_ALIGN_LEFT, op);
    }
  }
  // side panel
  int open = 0;
  for (auto &a : st.aps)
    if (a.auth == WIFI_AUTH_OPEN)
      open++;
  snprintf(b, sizeof(b), "%d", (int) st.aps.size());
  d.tekst(256, 4, 130, b, mt::F44, mt::GROEN);
  d.tekst(256, 54, 130, "ZENDERS IN DE BUURT", mt::F12, mt::PE);
  snprintf(b, sizeof(b), "%d OPEN", open);
  d.tekst(256, 74, 130, b, mt::F15, open ? mt::OR : mt::GRIJS);
  // mesh: same name from several transmitters
  int y = 100;
  d.tekst(256, y, 130, "MESH / MEERDERE ZENDERS", mt::F12, mt::PE);
  y += 16;
  std::vector<std::string> gezien;
  for (auto &a : st.aps) {
    if (!a.ssid[0] || y > 200)
      continue;
    std::string n(a.ssid);
    if (std::find(gezien.begin(), gezien.end(), n) != gezien.end())
      continue;
    gezien.push_back(n);
    int cnt = 0;
    for (auto &x : st.aps)
      if (n == x.ssid)
        cnt++;
    if (cnt > 1) {
      snprintf(b, sizeof(b), "%.12s X%d", a.ssid, cnt);
      d.tekst(256, y, 130, b, mt::F15, kleur(a.ssid));
      y += 20;
    }
  }
  if (!st.aps.empty()) {
    snprintf(b, sizeof(b), "STERKST %d DBM", st.aps[0].rssi);
    d.tekst(256, 210, 130, b, mt::F12, mt::GRIJS);
    snprintf(b, sizeof(b), "%.16s", naam(st.aps[0]));
    d.tekst(256, 226, 130, b, mt::F15, kleur(st.aps[0].ssid));
  }
  d.end();
  lv_obj_invalidate(c);
}

constexpr int LY0 = 20, LRH = 25;   // list: first row y, row height
inline void teken_lijst(lv_obj_t *c) {
  auto &st = ST();
  const int W = 392;
  char b[64];
  lv_canvas_fill_bg(c, mt::C(mt::ZW), LV_OPA_COVER);
  Doek d(c);
  d.begin();
  d.tekst(4, 0, 150, "NETWERK", mt::F12, mt::PE);
  d.tekst(156, 0, 30, "KAN", mt::F12, mt::PE);
  d.tekst(190, 0, 110, "SIGNAAL", mt::F12, mt::PE);
  d.tekst(300, 0, 92, "BEVEILIGING", mt::F12, mt::PE);
  for (size_t i = 0; i < st.aps.size() && i < 9; i++) {
    const Ap &a = st.aps[i];
    int y = LY0 + (int) i * LRH;
    bool hier = st.heeft_verbonden && zelfde(a.bssid, st.verbonden);
    bool kies = st.heeft_keuze && zelfde(a.bssid, st.keuze);
    uint32_t k = oud(a) ? mt::GRIJS : kleur(a.ssid);
    d.rect(0, y, W, LRH - 3, kies ? mt::DONKER : i % 2 ? 0x101018 : 0x14141E, 5);
    if (kies)
      d.rand(0, y, W, LRH - 3, mt::OR, 1, 5);
    d.rect(4, y + 5, 5, LRH - 13, k, 2);
    snprintf(b, sizeof(b), "%.15s", naam(a));
    d.tekst(14, y + 2, 140, b, mt::F15, hier ? mt::WIT : k);
    if (hier)
      d.tekst(110, y + 6, 44, "HIER", mt::F12, mt::GROEN, LV_TEXT_ALIGN_RIGHT);
    snprintf(b, sizeof(b), "%d%s", a.ch, a.ch2 ? "+" : "");
    d.tekst(156, y + 2, 30, b, mt::F15, mt::PE);
    int w = (int) (std::max(0.0f, std::min(1.0f, (a.rssi + 95) / 60.0f)) * 70);
    uint32_t ks = oud(a) ? mt::GRIJS : a.rssi > -60 ? mt::GROEN : a.rssi > -72 ? 0xDDDD55 : a.rssi > -82 ? mt::OR : mt::RD;
    d.rect(190, y + 7, 72, 9, 0x0A0A10, 3);
    d.rect(191, y + 8, std::max(2, w), 7, ks, 3);
    snprintf(b, sizeof(b), "%d", a.rssi);
    d.tekst(264, y + 2, 34, b, mt::F15, ks);
    snprintf(b, sizeof(b), "%s · W%d", auth_t(a.auth), a.std == 6 ? 6 : a.std == 4 ? 4 : a.std);
    d.tekst(300, y + 4, 90, b, mt::F12, a.auth == WIFI_AUTH_OPEN ? mt::OR : mt::GRIJS);
  }
  if (st.aps.empty())
    d.tekst(0, 100, W, "ZOEKEN ...", mt::F24, mt::GRIJS, LV_TEXT_ALIGN_CENTER);
  else {
    snprintf(b, sizeof(b), "%d NETWERKEN · STERKSTE 9 · TIK EEN NETWERK OM HET TE ZOEKEN", (int) st.aps.size());
    d.tekst(0, 238, W, b, mt::F12, mt::GRIJS);
  }
  d.end();
  lv_obj_invalidate(c);
}

inline void teken_zoeken(lv_obj_t *c) {
  auto &st = ST();
  const int W = 392, CX = 112, CY = 128, R = 104;
  auto hoek = [](float r) { return 180.0f + (std::max(-100.0f, std::min(-30.0f, r)) + 100) / 70.0f * 180.0f; };
  char b[64];
  Doek d(c);
  if (!mt::begin_frame(c, st.bg[3])) {
    d.begin();
    d.boog(CX, CY, R - 6, 12, hoek(-100), hoek(-82), mt::RD);
    d.boog(CX, CY, R - 6, 12, hoek(-82), hoek(-72), mt::OR);
    d.boog(CX, CY, R - 6, 12, hoek(-72), hoek(-60), 0xDDDD55);
    d.boog(CX, CY, R - 6, 12, hoek(-60), hoek(-30), mt::GROEN);
    for (int r = -100; r <= -30; r += 5) {
      bool groot = r % 10 == 0;
      d.straal(CX, CY, R + 2, R + (groot ? 12 : 6), hoek(r), groot ? mt::PE : mt::GRIJS, groot ? 2 : 1);
      if (groot && r % 20 == 0) {
        snprintf(b, sizeof(b), "%d", r);
        d.midden((int) Doek::px(CX, R + 22, hoek(r)), (int) Doek::py(CY, R + 22, hoek(r)), b, mt::F12, mt::GRIJS);
      }
    }
    d.rect(0, 176, W, 76, mt::PANEEL, 8);
    d.end();
    mt::bewaar(c, st.bg[3]);
  }
  d.begin();
  const Ap *a = gekozen();
  if (a == nullptr) {
    d.tekst(232, 20, 160, "ZOEKEN ...", mt::F24, mt::GRIJS);
    d.end();
    lv_obj_invalidate(c);
    return;
  }
  st.naald += 0.35f * (a->rssi - st.naald);
  uint32_t k = a->rssi > -60 ? mt::GROEN : a->rssi > -72 ? 0xDDDD55 : a->rssi > -82 ? mt::OR : mt::RD;
  float ang = hoek(st.naald);
  d.straal(CX, CY, 14, R - 4, ang, mt::WIT, 3, true);
  d.cirkel(CX, CY, 12, k);
  d.cirkel(CX, CY, 4, mt::ZW);
  snprintf(b, sizeof(b), "%d", a->rssi);
  d.tekst(CX - 90, CY + 2, 180, b, mt::F44, k, LV_TEXT_ALIGN_CENTER);
  d.tekst(CX + 36, CY + 26, 40, "DBM", mt::F12, mt::PE);
  // name and details
  snprintf(b, sizeof(b), "%.16s", naam(*a));
  d.tekst(232, 0, 160, b, mt::F24, kleur(a->ssid));
  snprintf(b, sizeof(b), "%02X:%02X:%02X:%02X:%02X:%02X", a->bssid[0], a->bssid[1], a->bssid[2], a->bssid[3],
           a->bssid[4], a->bssid[5]);
  d.tekst(232, 30, 160, b, mt::F12, mt::GRIJS);
  snprintf(b, sizeof(b), "KANAAL %d%s · %s · WIFI %d", a->ch, a->ch2 ? " (40 MHZ)" : "", auth_t(a->auth),
           a->std == 6 ? 6 : a->std == 4 ? 4 : a->std);
  d.tekst(232, 46, 160, b, mt::F12, mt::PE);
  const char *kw = a->rssi > -60 ? "UITSTEKEND" : a->rssi > -72 ? "GOED" : a->rssi > -82 ? "MATIG" : "ZWAK";
  d.tekst(232, 66, 160, kw, mt::F24, k);
  float m = afstand_m(a->rssi);
  snprintf(b, sizeof(b), m < 10 ? "≈ %.1f M (SCHATTING)" : "≈ %.0f M (SCHATTING)", m);
  mt::komma(b);
  d.tekst(232, 96, 160, b, mt::F15, mt::LI);
  // warmer / colder: last 3 vs the 3 before
  Hist *h = nullptr;
  for (auto &x : st.hist)
    if (zelfde(x.bssid, a->bssid))
      h = &x;
  if (h != nullptr && h->n >= 6) {
    float nu = 0, toen = 0;
    for (int i = 1; i <= 3; i++) {
      nu += h->r[(h->kop - i + HN) % HN];
      toen += h->r[(h->kop - i - 3 + HN) % HN];
    }
    float dif = (nu - toen) / 3;
    const char *t = dif > 1.5f ? "WARMER" : dif < -1.5f ? "KOUDER" : "GELIJK";
    d.tekst(232, 118, 160, t, mt::F30, dif > 1.5f ? mt::GROEN : dif < -1.5f ? mt::BL : mt::GRIJS);
  }
  if (st.heeft_verbonden && zelfde(a->bssid, st.verbonden))
    d.tekst(232, 154, 160, "VERBONDEN MET DEZE ZENDER", mt::F12, mt::GROEN);
  // history of this transmitter
  d.tekst(6, 178, 200, "SIGNAAL LAATSTE METINGEN", mt::F12, mt::PE);
  if (h != nullptr && h->n >= 2) {
    float px = -1, py = 0;
    for (int i = 0; i < h->n; i++) {
      int r = h->r[(h->kop - h->n + i + HN) % HN];
      float x = 8 + (W - 16) * i / (float) (HN - 1);
      float y = 246 - (std::max(-100, std::min(-30, r)) + 100) / 70.0f * 52;
      if (px >= 0)
        d.lijn(px, py, x, y, k, 2);
      px = x;
      py = y;
    }
  }
  d.end();
  lv_obj_invalidate(c);
}

// touch on the canvas (coordinates relative to the canvas); returns true when a network was picked
inline bool tik(int modus, int x, int y) {
  auto &st = ST();
  (void) x;
  if (modus != 2 || y < LY0)
    return false;
  size_t i = (size_t) ((y - LY0) / LRH);
  if (i >= st.aps.size() || i >= 9)
    return false;
  memcpy(st.keuze, st.aps[i].bssid, 6);
  st.heeft_keuze = true;
  return true;
}

// one update of the page (every 100 ms)
inline void stap(lv_obj_t *c, int modus, bool piep_aan, bool pauze, void (*piep)(float hz)) {
  auto &st = ST();
  auto &s = S();
  s.pauze = pauze;
  // ZOEKEN: scan only the channel of the chosen transmitter (fast)
  const Ap *g = modus == 3 ? gekozen() : nullptr;
  s.kanaal = g != nullptr ? g->ch : 0;
  bool nieuw = bijwerken();
  bool wissel = modus != st.vorige_modus;
  st.vorige_modus = modus;
  static uint32_t t_teken = 0;
  bool seconde = esphome::millis() - t_teken > 1000;
  if (seconde)
    t_teken = esphome::millis();
  if (modus == 0 && (nieuw || wissel || seconde))
    teken_kanalen(c);
  else if (modus == 1)
    teken_radar(c);
  else if (modus == 2 && (nieuw || wissel || seconde))
    teken_lijst(c);
  else if (modus == 3)
    teken_zoeken(c);
  // geiger tick while hunting: faster and higher the stronger the signal
  if (modus == 3 && piep_aan && g != nullptr && piep != nullptr) {
    static uint32_t t = 0;
    float f = std::max(0.0f, std::min(1.0f, (g->rssi + 95) / 60.0f));
    uint32_t iv = (uint32_t) (1400 - f * 1250);
    if (esphome::millis() - t > iv) {
      t = esphome::millis();
      piep(600 + f * 1800);
    }
  }
}

}  // namespace wfa
