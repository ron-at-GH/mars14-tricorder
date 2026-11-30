#pragma once
// M.A.R.S. 14 - SPELLETJESBOX (guest program, guest mode step 2).
// Four own games on one LVGL canvas (RGB565, buffer in PSRAM), drawn pixel by pixel every frame:
//   0 SONDE         tilt: roll a probe to glowing measuring points, avoid wandering red interference
//   1 STROOMKANAAL  tilt left/right: stay inside a winding energy channel that gets narrower and faster
//   2 REACTORBALANS tilt left/right: keep a drifting reactor needle in the green field
//   3 SIGNAALJACHT  touch: tap interference signals away before they reach the core
// Records and the sound setting live in their own NVS namespace "mars_spel" (never ESPHome preferences, so
// nothing can collide with M.A.R.S., which shares the NVS partition). Sound: ES8311 speaker, can be muted.
// Included in main.cpp via esphome: includes (spelbox.yaml).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>

#include "esp_heap_caps.h"
#include "lvgl.h"
#include "nvs.h"

#include "esphome/components/audio/audio.h"
#include "esphome/components/output/binary_output.h"
#include "esphome/components/speaker/speaker.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"

namespace spel {

// LCARS colours (as M.A.R.S.; the guest frame itself is lilac/blue)
constexpr uint32_t BL = 0x9999FF, LI = 0xCC99CC, PE = 0xFFCC99, OR = 0xFF9900, RD = 0xCC6666, GR = 0x66CC66,
                   GE = 0xFFCC66, WIT = 0xFFFFFF, ZW = 0x000000, DONKER = 0x2A2A38;
constexpr float PI_F = 3.14159265f;

inline uint16_t k565(uint32_t h) { return lv_color_to_u16(lv_color_hex(h)); }
inline float rnd() { return (esphome::random_uint32() >> 8) * (1.0f / 16777216.0f); }
inline float rnd(float a, float b) { return a + (b - a) * rnd(); }

// ---------------------------------------------------------------- NVS (own namespace)
inline int nvs_lees(const char *k, int standaard) {
  nvs_handle_t h;
  int32_t v = standaard;
  if (nvs_open("mars_spel", NVS_READONLY, &h) == ESP_OK) {
    nvs_get_i32(h, k, &v);
    nvs_close(h);
  }
  return v;
}
inline void nvs_schrijf(const char *k, int v) {
  nvs_handle_t h;
  if (nvs_open("mars_spel", NVS_READWRITE, &h) == ESP_OK) {
    nvs_set_i32(h, k, v);
    nvs_commit(h);
    nvs_close(h);
  }
}

// ---------------------------------------------------------------- pixels of the canvas
struct Pix {
  uint16_t *p = nullptr;
  int s = 0, w = 0, h = 0;
  explicit Pix(lv_obj_t *c) {
    if (c == nullptr)
      return;
    lv_draw_buf_t *db = lv_canvas_get_draw_buf(c);
    if (db == nullptr)
      return;
    this->p = (uint16_t *) db->data;
    this->s = db->header.stride / 2;
    this->w = db->header.w;
    this->h = db->header.h;
  }
  bool ok() const { return this->p != nullptr; }
  void hlijn(int x0, int x1, int y, uint16_t k) {
    if (y < 0 || y >= this->h)
      return;
    if (x0 > x1)
      std::swap(x0, x1);
    x0 = std::max(x0, 0);
    x1 = std::min(x1, this->w - 1);
    uint16_t *r = this->p + y * this->s;
    for (int x = x0; x <= x1; x++)
      r[x] = k;
  }
  void vul(uint16_t k) {
    for (int y = 0; y < this->h; y++)
      this->hlijn(0, this->w - 1, y, k);
  }
  void blok(int x, int y, int bw, int bh, uint16_t k) {
    for (int j = y; j < y + bh; j++)
      this->hlijn(x, x + bw - 1, j, k);
  }
  void schijf(float cx, float cy, float r, uint16_t k) {
    int y0 = (int) floorf(cy - r), y1 = (int) ceilf(cy + r);
    for (int y = y0; y <= y1; y++) {
      float dy = y - cy, q = r * r - dy * dy;
      if (q < 0)
        continue;
      float dx = sqrtf(q);
      this->hlijn((int) lroundf(cx - dx), (int) lroundf(cx + dx), y, k);
    }
  }
  void ring(float cx, float cy, float r, float d, uint16_t k) {
    float ri = std::max(0.0f, r - d);
    int y0 = (int) floorf(cy - r), y1 = (int) ceilf(cy + r);
    for (int y = y0; y <= y1; y++) {
      float dy = y - cy, qo = r * r - dy * dy;
      if (qo < 0)
        continue;
      float xo = sqrtf(qo), qi = ri * ri - dy * dy;
      if (qi <= 0) {
        this->hlijn((int) lroundf(cx - xo), (int) lroundf(cx + xo), y, k);
      } else {
        float xi = sqrtf(qi);
        this->hlijn((int) lroundf(cx - xo), (int) lroundf(cx - xi), y, k);
        this->hlijn((int) lroundf(cx + xi), (int) lroundf(cx + xo), y, k);
      }
    }
  }
  void lijn(float x1, float y1, float x2, float y2, float r, uint16_t k) {
    float dx = x2 - x1, dy = y2 - y1;
    int n = std::max(1, (int) std::max(fabsf(dx), fabsf(dy)));
    for (int i = 0; i <= n; i++)
      this->schijf(x1 + dx * i / n, y1 + dy * i / n, r, k);
  }
  void kader(int d, uint16_t k) {
    this->blok(0, 0, this->w, d, k);
    this->blok(0, this->h - d, this->w, d, k);
    this->blok(0, 0, d, this->h, k);
    this->blok(this->w - d, 0, d, this->h, k);
  }
};

// ---------------------------------------------------------------- sound (speaker keeps running, PA on = sound)
struct Toon {
  float hz;  // 0 = silence
  int ms;
};

class Geluid {
 public:
  static constexpr int SR = 48000;
  static constexpr size_t MAX = SR * 6 / 10;  // 0.6 s per call
  static constexpr float AMP = 3200.0f;       // about -20 dBFS, like the M.A.R.S. clicks

  void koppel(esphome::speaker::Speaker *s, esphome::output::BinaryOutput *pa) {
    this->spk_ = s;
    this->pa_ = pa;
  }
  void zet(bool aan) {
    this->aan_ = aan;
    if (aan && this->spk_ != nullptr && !this->gestart_) {
      this->spk_->set_audio_stream_info(esphome::audio::AudioStreamInfo(16, 2, SR));
      this->spk_->set_volume(0.678f);  // ES8311 reg 0x32 = 173 = -9 dB (M.A.R.S. volume step 2)
      this->spk_->start();
      this->gestart_ = true;
    }
    if (this->pa_ != nullptr) {
      if (aan)
        this->pa_->turn_on();
      else
        this->pa_->turn_off();
    }
  }
  bool aan() const { return this->aan_; }
  void speel(std::initializer_list<Toon> tonen) {
    if (!this->aan_ || this->spk_ == nullptr)
      return;
    if (this->buf_ == nullptr)
      this->buf_ = (int16_t *) heap_caps_malloc(MAX * 2 * sizeof(int16_t), MALLOC_CAP_SPIRAM);
    if (this->buf_ == nullptr)
      return;
    size_t n = 0;
    const float fade = SR * 0.004f;  // 4 ms fade in/out: no clicks from the edges
    for (const Toon &t : tonen) {
      int m = SR * t.ms / 1000;
      for (int i = 0; i < m && n < MAX; i++, n++) {
        float v = 0;
        if (t.hz > 0) {
          float env = std::min(1.0f, std::min((float) i, (float) (m - i)) / fade);
          v = AMP * env * sinf(2.0f * PI_F * t.hz * i / SR);
        }
        this->buf_[2 * n] = this->buf_[2 * n + 1] = (int16_t) v;
      }
    }
    this->spk_->play((const uint8_t *) this->buf_, n * 4, 0);
  }

 protected:
  esphome::speaker::Speaker *spk_{nullptr};
  esphome::output::BinaryOutput *pa_{nullptr};
  bool aan_{true};
  bool gestart_{false};
  int16_t *buf_{nullptr};
};

// ---------------------------------------------------------------- the game box
enum Fase : uint8_t { KLAAR = 0, AFTEL, BEZIG, AF };
constexpr int N = 4;
inline const char *const NAAM[N] = {"SONDE", "STROOMKANAAL", "REACTORBALANS", "SIGNAALJACHT"};
inline const char *const KORT[N] = {"SONDE", "KANAAL", "REACTOR", "SIGNAAL"};
inline const char *const UITLEG[N] = {
    "KANTEL M.A.R.S. EN LAAT DE SONDE ROLLEN.\nVANG DE OPLICHTENDE MEETPUNTEN EN ONTWIJK DE RODE "
    "STORINGEN.\nEEN BOTSING KOST 5 SECONDEN. JE HEBT 60 SECONDEN.",
    "KANTEL LINKS EN RECHTS EN BLIJF IN HET ENERGIEKANAAL.\nHET KANAAL WORDT STEEDS SMALLER EN SNELLER.\n"
    "WAND GERAAKT = EINDE.",
    "DE REACTORNAALD DRIJFT WEG. KANTEL LINKS EN RECHTS OM HEM IN HET GROENE VELD TE HOUDEN.\n"
    "IN HET RODE VELD LOOPT DE LAST OP. LAST VOL = NOODSTOP.",
    "TIK DE RODE SIGNALEN WEG VOORDAT ZE DE KERN RAKEN.\nDE KERN HEEFT DRIE SCHILDEN.\n"
    "HET WORDT STEEDS DRUKKER."};
inline const char *const SLEUTEL[N] = {"rec0", "rec1", "rec2", "rec3"};
inline const bool KANTEL[N] = {true, true, true, false};

struct Ui {
  lv_obj_t *doek = nullptr, *hud = nullptr, *titel = nullptr, *ov = nullptr, *ov_titel = nullptr,
           *ov_tekst = nullptr, *start_t = nullptr, *geluid_m = nullptr, *geluid_s = nullptr;
  lv_obj_t *rec[N] = {nullptr, nullptr, nullptr, nullptr};
};

struct Obj {
  float x = 0, y = 0, vx = 0, vy = 0, r = 0;
  bool aan = false;
};
struct Effect {
  float x = 0, y = 0, t = 1;
  uint32_t k = 0;
};

inline void zet_tekst(lv_obj_t *l, const char *t) {
  if (l != nullptr)
    lv_label_set_text(l, t);
}
inline void zichtbaar(lv_obj_t *o, bool z) {
  if (o == nullptr)
    return;
  if (z)
    lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
  else
    lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

class Box {
 public:
  Geluid geluid;
  bool actief = false;  // the game page is on screen

  // ---- set-up (on_boot) ----
  void koppel(const Ui &u, esphome::speaker::Speaker *spk, esphome::output::BinaryOutput *pa) {
    this->ui_ = u;
    Pix px(u.doek);
    this->W = px.w;
    this->H = px.h;
    for (int i = 0; i < N; i++)
      this->rec_[i] = nvs_lees(SLEUTEL[i], 0);
    this->geluid.koppel(spk, pa);
    this->geluid.zet(nvs_lees("geluid", 1) != 0);
    this->toon_geluid_();
    this->menu_toon();
  }

  // ---- menu ----
  void menu_toon() {
    this->actief = false;
    this->fase_ = KLAAR;
    char b[40];
    for (int i = 0; i < N; i++) {
      snprintf(b, sizeof(b), "RECORD %s", this->record_tekst_(i, this->rec_[i]).c_str());
      zet_tekst(this->ui_.rec[i], b);
    }
  }
  void wissel_geluid() {
    bool aan = !this->geluid.aan();
    this->geluid.zet(aan);
    nvs_schrijf("geluid", aan ? 1 : 0);
    this->toon_geluid_();
    this->geluid.speel({{1320, 40}, {1760, 60}});
  }
  void klik() { this->geluid.speel({{1800, 30}}); }

  // ---- game page ----
  void kies(int i) {
    this->spel_ = std::max(0, std::min(N - 1, i));
    this->klaar_zetten_();
  }
  void pagina_open() {
    this->actief = true;
    this->t_vorig_ = esphome::millis();
  }
  void start_knop() {
    if (this->fase_ == KLAAR || this->fase_ == AF) {
      this->nieuw_spel_();
      this->fase_ = AFTEL;
      this->t_fase_ = esphome::millis();
      this->tel_ = 4;
      this->som_r_ = this->som_u_ = 0;
      this->n_nul_ = 0;
      zichtbaar(this->ui_.ov, true);
      zet_tekst(this->ui_.ov_tekst, KANTEL[this->spel_]
                                        ? "HOUD M.A.R.S. STIL IN JE SPEELHOUDING.\nDIE HOUDING TELT ALS RECHT."
                                        : "MAAK JE KLAAR.");
      zet_tekst(this->ui_.start_t, "STOP");
    } else {
      this->klaar_zetten_();  // STOP: back to the start screen, no score
    }
  }

  // every frame (interval 30 ms): ax/ay/az = QMI8658 in g
  void stap(float ax, float ay, float az) {
    if (!this->actief)
      return;
    uint32_t nu = esphome::millis();
    float dt = (nu - this->t_vorig_) / 1000.0f;
    this->t_vorig_ = nu;
    dt = std::max(0.0f, std::min(dt, 0.06f));
    // screen axes (measured 19-11): a_r = to the right, a_u = to the top of the screen
    float a_r = std::isnan(ax) ? 0 : ax, a_u = std::isnan(ay) ? 0 : -ay;

    if (this->fase_ == AFTEL) {
      float t = (nu - this->t_fase_) / 1000.0f;
      int tel = 3 - (int) t;
      if (t >= 1.5f) {  // average the hold during the last 1.5 s: that becomes "level"
        this->som_r_ += a_r;
        this->som_u_ += a_u;
        this->n_nul_++;
      }
      if (tel != this->tel_ && tel > 0) {
        char b[4];
        snprintf(b, sizeof(b), "%d", tel);
        zet_tekst(this->ui_.ov_titel, b);
        this->geluid.speel({{880, 60}});
      }
      this->tel_ = tel;
      if (t >= 3.0f) {
        this->nul_r_ = this->n_nul_ ? this->som_r_ / this->n_nul_ : a_r;
        this->nul_u_ = this->n_nul_ ? this->som_u_ / this->n_nul_ : a_u;
        this->gx_ = this->gy_ = 0;
        this->t_spel_ = 0;
        this->fase_ = BEZIG;
        zichtbaar(this->ui_.ov, false);
        this->geluid.speel({{1320, 140}});
      }
      return;
    }
    if (this->fase_ != BEZIG)
      return;

    // tilt -> where things roll (screen x right, y down), in g relative to the hold at the start
    float rx = -(a_r - this->nul_r_), ry = a_u - this->nul_u_;
    float f = std::min(1.0f, dt * 15.0f);
    this->gx_ += (rx - this->gx_) * f;
    this->gy_ += (ry - this->gy_) * f;
    this->t_spel_ += dt;

    switch (this->spel_) {
      case 0: this->stap_sonde_(dt); break;
      case 1: this->stap_kanaal_(dt); break;
      case 2: this->stap_reactor_(dt); break;
      default: this->stap_signaal_(dt); break;
    }
    this->teken_();
    this->hud_();
  }

  // touch on the canvas (canvas coordinates)
  void tik(int x, int y) {
    if (this->fase_ != BEZIG || this->spel_ != 3)
      return;
    int best = -1;
    float bd = 1e9f;
    for (int i = 0; i < MAXSIG; i++) {
      Obj &s = this->sig_[i];
      if (!s.aan)
        continue;
      float d = hypotf(s.x - x, s.y - y);
      if (d < s.r + 20 && d < bd) {
        bd = d;
        best = i;
      }
    }
    if (best >= 0) {
      Obj &s = this->sig_[best];
      s.aan = false;
      this->punten_++;
      this->effect_(s.x, s.y, GR);
      this->geluid.speel({{1760, 30}, {2349, 45}});
    } else {
      this->effect_(x, y, 0x555566);
    }
  }

 protected:
  static constexpr int MAXSTOR = 8, MAXSIG = 16, MAXEFF = 8, RING = 512;

  Ui ui_;
  int W = 0, H = 0;
  int spel_ = 0;
  Fase fase_ = KLAAR;
  int rec_[N] = {0, 0, 0, 0};
  uint32_t t_vorig_ = 0, t_fase_ = 0;
  int tel_ = 4;
  float som_r_ = 0, som_u_ = 0, nul_r_ = 0, nul_u_ = 0;
  int n_nul_ = 0;
  float gx_ = 0, gy_ = 0, t_spel_ = 0;
  std::string hud_tekst_;
  uint16_t *achter_ = nullptr;  // static background of the current game (PSRAM copy)
  int achter_spel_ = -1;

  // SONDE
  Obj sonde_, punt_, stor_[MAXSTOR];
  int n_stor_ = 0, punten_ = 0;
  float tijd_over_ = 60, flits_ = 0;
  // STROOMKANAAL
  float cen_[RING], hw_[RING];
  long gen_s_ = -1, mijl_ = 0;
  float c_ = 0, cv_ = 0, d_ = 0, bx_ = 0, bvx_ = 0;
  // REACTORBALANS
  float p_ = 0, v_ = 0, f1_ = 0, f2_ = 0, kick_ = 0, groen_ = 0, last_ = 0, rood_piep_ = 0;
  // SIGNAALJACHT
  Obj sig_[MAXSIG];
  Effect eff_[MAXEFF];
  float spawn_ = 1;
  int schild_ = 3;

  // ---------------------------------------------------------------- common
  std::string record_tekst_(int spel, int v) const {
    char b[24];
    if (spel == 1)
      snprintf(b, sizeof(b), "%d M", v);
    else if (spel == 2)
      snprintf(b, sizeof(b), "%d,%d S", v / 10, v % 10);
    else
      snprintf(b, sizeof(b), "%d", v);
    return b;
  }
  int score_() const {
    switch (this->spel_) {
      case 0: return this->punten_;
      case 1: return (int) (this->d_ / 10);
      case 2: return (int) (this->groen_ * 10);
      default: return this->punten_;
    }
  }
  void toon_geluid_() {
    const char *t = this->geluid.aan() ? "GELUID\nAAN" : "GELUID\nSTIL";
    zet_tekst(this->ui_.geluid_m, t);
    zet_tekst(this->ui_.geluid_s, t);
  }
  void nieuw_spel_() {
    switch (this->spel_) {
      case 0: this->start_sonde_(); break;
      case 1: this->start_kanaal_(); break;
      case 2: this->start_reactor_(); break;
      default: this->start_signaal_(); break;
    }
    this->t_spel_ = 0;
    this->gx_ = this->gy_ = 0;
  }
  void klaar_zetten_() {
    this->fase_ = KLAAR;
    this->nieuw_spel_();
    this->teken_();
    this->hud_();
    zet_tekst(this->ui_.titel, KORT[this->spel_]);
    zet_tekst(this->ui_.ov_titel, NAAM[this->spel_]);
    std::string t = std::string(UITLEG[this->spel_]) + "\n\nRECORD: " +
                    this->record_tekst_(this->spel_, this->rec_[this->spel_]) + "  ·  TIK OP START";
    zet_tekst(this->ui_.ov_tekst, t.c_str());
    zichtbaar(this->ui_.ov, true);
    zet_tekst(this->ui_.start_t, "START");
  }
  void einde_(const char *kop) {
    this->fase_ = AF;
    this->teken_();
    this->hud_();
    int sc = this->score_();
    bool nieuw = sc > this->rec_[this->spel_];
    if (nieuw) {
      this->rec_[this->spel_] = sc;
      nvs_schrijf(SLEUTEL[this->spel_], sc);
    }
    zet_tekst(this->ui_.ov_titel, kop);
    std::string t = "SCORE: " + this->record_tekst_(this->spel_, sc) + "\n" +
                    (nieuw ? std::string("NIEUW RECORD!")
                           : "RECORD: " + this->record_tekst_(this->spel_, this->rec_[this->spel_])) +
                    "\n\nSTART = NOG EEN KEER  ·  MENU = ANDER SPEL";
    zet_tekst(this->ui_.ov_tekst, t.c_str());
    zichtbaar(this->ui_.ov, true);
    zet_tekst(this->ui_.start_t, "START");
    if (nieuw)
      this->geluid.speel({{784, 90}, {988, 90}, {1175, 90}, {1568, 220}});
    else
      this->geluid.speel({{660, 120}, {494, 120}, {330, 260}});
  }
  void hud_() {
    char b[48];
    switch (this->spel_) {
      case 0:
        snprintf(b, sizeof(b), "PUNTEN %d  ·  TIJD %d", this->punten_, (int) ceilf(this->tijd_over_));
        break;
      case 1:
        snprintf(b, sizeof(b), "AFSTAND %d M", (int) (this->d_ / 10));
        break;
      case 2: {
        int g = (int) (this->groen_ * 10);
        snprintf(b, sizeof(b), "GROEN %d,%d S  ·  LAST %d %%", g / 10, g % 10, (int) (this->last_ * 100));
        break;
      }
      default:
        snprintf(b, sizeof(b), "PUNTEN %d  ·  SCHILDEN %d", this->punten_, std::max(0, this->schild_));
        break;
    }
    if (this->hud_tekst_ != b) {
      this->hud_tekst_ = b;
      zet_tekst(this->ui_.hud, b);
    }
  }
  // static background: draw once per game, then copy it in at the start of every frame
  bool begin_(Pix &px) {
    if (this->achter_spel_ == this->spel_ && this->achter_ != nullptr) {
      for (int y = 0; y < px.h; y++)
        memcpy(px.p + y * px.s, this->achter_ + y * px.w, px.w * 2);
      return true;
    }
    return false;
  }
  void bewaar_(Pix &px) {
    if (this->achter_ == nullptr)
      this->achter_ = (uint16_t *) heap_caps_malloc((size_t) px.w * px.h * 2, MALLOC_CAP_SPIRAM);
    if (this->achter_ == nullptr)
      return;
    for (int y = 0; y < px.h; y++)
      memcpy(this->achter_ + y * px.w, px.p + y * px.s, px.w * 2);
    this->achter_spel_ = this->spel_;
  }
  void teken_() {
    Pix px(this->ui_.doek);
    if (!px.ok())
      return;
    switch (this->spel_) {
      case 0: this->teken_sonde_(px); break;
      case 1: this->teken_kanaal_(px); break;
      case 2: this->teken_reactor_(px); break;
      default: this->teken_signaal_(px); break;
    }
    lv_obj_invalidate(this->ui_.doek);
  }
  static void bots_wand_(Obj &o, float e, int w, int h) {
    if (o.x < o.r) {
      o.x = o.r;
      o.vx = fabsf(o.vx) * e;
    }
    if (o.x > w - o.r) {
      o.x = w - o.r;
      o.vx = -fabsf(o.vx) * e;
    }
    if (o.y < o.r) {
      o.y = o.r;
      o.vy = fabsf(o.vy) * e;
    }
    if (o.y > h - o.r) {
      o.y = h - o.r;
      o.vy = -fabsf(o.vy) * e;
    }
  }

  // ---------------------------------------------------------------- 0 SONDE
  void start_sonde_() {
    this->sonde_ = Obj{this->W / 2.0f, this->H / 2.0f, 0, 0, 9, true};
    this->punten_ = 0;
    this->tijd_over_ = 60;
    this->flits_ = 0;
    this->n_stor_ = 0;
    for (Obj &s : this->stor_)
      s.aan = false;
    this->nieuw_punt_();
  }
  void nieuw_punt_() {
    for (int i = 0; i < 30; i++) {
      this->punt_.x = rnd(20, this->W - 20);
      this->punt_.y = rnd(20, this->H - 20);
      if (hypotf(this->punt_.x - this->sonde_.x, this->punt_.y - this->sonde_.y) > 100)
        break;
    }
    this->punt_.r = 7;
    this->punt_.aan = true;
  }
  void nieuwe_storing_(Obj &s) {
    for (int i = 0; i < 30; i++) {
      int kant = (int) (rnd() * 4);
      s.x = kant == 0 ? 14 : kant == 1 ? this->W - 14 : rnd(14, this->W - 14);
      s.y = kant == 2 ? 14 : kant == 3 ? this->H - 14 : rnd(14, this->H - 14);
      if (hypotf(s.x - this->sonde_.x, s.y - this->sonde_.y) > 140)
        break;
    }
    float a = rnd(0, 2 * PI_F), v = 45 + 6 * this->n_stor_ + this->punten_;
    s.vx = cosf(a) * v;
    s.vy = sinf(a) * v;
    s.r = rnd(9, 13);
    s.aan = true;
  }
  void stap_sonde_(float dt) {
    Obj &b = this->sonde_;
    const float K = 650 * std::min(1.8f, 1 + 0.04f * this->punten_);  // px/s² per g, more grip as the score grows
    b.vx += this->gx_ * K * dt;
    b.vy += this->gy_ * K * dt;
    float dmp = 1 - 0.8f * dt;
    b.vx *= dmp;
    b.vy *= dmp;
    b.x += b.vx * dt;
    b.y += b.vy * dt;
    bots_wand_(b, 0.45f, this->W, this->H);
    if (hypotf(b.x - this->punt_.x, b.y - this->punt_.y) < b.r + this->punt_.r + 2) {
      this->punten_++;
      this->geluid.speel({{1568, 35}, {2093, 60}});
      this->nieuw_punt_();
      if (this->punten_ % 4 == 0 && this->n_stor_ < MAXSTOR)
        this->nieuwe_storing_(this->stor_[this->n_stor_++]);
    }
    for (int i = 0; i < this->n_stor_; i++) {
      Obj &s = this->stor_[i];
      s.x += s.vx * dt;
      s.y += s.vy * dt;
      bots_wand_(s, 1.0f, this->W, this->H);
      if (hypotf(s.x - b.x, s.y - b.y) < s.r + b.r) {
        this->tijd_over_ -= 5;
        this->flits_ = 0.35f;
        this->geluid.speel({{247, 80}, {175, 160}});
        this->nieuwe_storing_(s);
      }
    }
    if (this->punten_ == 0 && this->n_stor_ == 0 && this->t_spel_ > 8 && this->n_stor_ < MAXSTOR)
      this->nieuwe_storing_(this->stor_[this->n_stor_++]);  // nobody idles forever
    this->tijd_over_ -= dt;
    this->flits_ -= dt;
    if (this->tijd_over_ <= 0) {
      this->tijd_over_ = 0;
      this->einde_("TIJD OM");
    }
  }
  void teken_sonde_(Pix &px) {
    if (!this->begin_(px)) {
      px.vul(k565(ZW));
      uint16_t rk = k565(DONKER);
      for (int x = 0; x < px.w; x += 33)
        px.blok(x, 0, 1, px.h, rk);
      for (int y = 0; y < px.h; y += 33)
        px.hlijn(0, px.w - 1, y, rk);
      for (int x = 0; x < px.w; x += 33)
        for (int y = 0; y < px.h; y += 33)
          px.blok(x - 1, y - 1, 3, 3, k565(0x55557A));
      this->bewaar_(px);
    }
    float puls = 0.5f + 0.5f * sinf(esphome::millis() / 1000.0f * 6.0f);
    px.ring(this->punt_.x, this->punt_.y, 9 + 4 * puls, 2, k565(PE));
    px.schijf(this->punt_.x, this->punt_.y, 4, k565(OR));
    for (int i = 0; i < this->n_stor_; i++) {
      Obj &s = this->stor_[i];
      px.ring(s.x, s.y, s.r + 3 + 2 * puls, 1.5f, k565(0x803838));
      px.schijf(s.x, s.y, s.r, k565(RD));
      px.schijf(s.x, s.y, s.r * 0.45f, k565(0x502020));
    }
    px.schijf(this->sonde_.x, this->sonde_.y, this->sonde_.r, k565(BL));
    px.schijf(this->sonde_.x - 3, this->sonde_.y - 3, 3, k565(WIT));
    int tb = (int) (px.w * std::max(0.0f, this->tijd_over_) / 60.0f);  // time bar along the bottom
    px.blok(0, px.h - 3, tb, 3, k565(LI));
    if (this->flits_ > 0)
      px.kader(5, k565(RD));
  }

  // ---------------------------------------------------------------- 1 STROOMKANAAL
  void start_kanaal_() {
    this->d_ = 0;
    this->gen_s_ = -1;
    this->mijl_ = 0;
    this->c_ = this->W / 2.0f;
    this->cv_ = 0;
    this->bx_ = this->W / 2.0f;
    this->bvx_ = 0;
    this->gen_tot_(this->H + 4);
  }
  void gen_tot_(long s_max) {
    while (this->gen_s_ < s_max) {
      long s = ++this->gen_s_;
      float hw = std::max(26.0f, 85.0f - s / 80.0f);  // half width: 170 px wide at the start, 52 at the end
      if (s > 150) {                                  // straight run-up, then it starts to wind
        this->cv_ += rnd(-0.08f, 0.08f);
        this->cv_ *= 0.99f;
        this->cv_ = std::max(-1.1f, std::min(1.1f, this->cv_));
        this->c_ += this->cv_;
        if (this->c_ < hw + 6) {
          this->c_ = hw + 6;
          this->cv_ = fabsf(this->cv_);
        }
        if (this->c_ > this->W - hw - 6) {
          this->c_ = this->W - hw - 6;
          this->cv_ = -fabsf(this->cv_);
        }
      }
      this->cen_[s & (RING - 1)] = this->c_;
      this->hw_[s & (RING - 1)] = hw;
    }
  }
  void stap_kanaal_(float dt) {
    float v = std::min(210.0f, 55.0f + this->d_ / 30.0f);  // px/s
    this->d_ += v * dt;
    this->gen_tot_((long) this->d_ + this->H + 2);
    float doel = this->gx_ * 750.0f * std::min(1.8f, 1 + this->d_ / 4000.0f);  // more grip as it gets faster
    this->bvx_ += (doel - this->bvx_) * std::min(1.0f, dt * 10.0f);
    this->bx_ += this->bvx_ * dt;
    const float R = 8;
    this->bx_ = std::max(R, std::min(this->W - R, this->bx_));
    long sb = (long) this->d_ + 39;  // probe at screen row H - 40
    for (int dy = -5; dy <= 5; dy += 5) {
      long s = sb - dy;
      float koorde = sqrtf(R * R - dy * dy);
      float c = this->cen_[s & (RING - 1)], h = this->hw_[s & (RING - 1)];
      if (this->bx_ - koorde < c - h || this->bx_ + koorde > c + h) {
        this->einde_("WAND GERAAKT");
        return;
      }
    }
    long m = (long) (this->d_ / 1000);  // every 100 m a little signal
    if (m != this->mijl_) {
      this->mijl_ = m;
      this->geluid.speel({{1175, 40}, {1568, 50}});
    }
  }
  void teken_kanaal_(Pix &px) {
    long d0 = (long) this->d_;
    uint16_t wand1 = k565(0x1E1E48), wand2 = k565(0x262660), rk = k565(BL), stroom = k565(0x4A3060),
             zw = k565(ZW);
    for (int y = 0; y < px.h; y++) {
      long s = d0 + (px.h - 1 - y);
      float c = this->cen_[s & (RING - 1)], h = this->hw_[s & (RING - 1)];
      int L = (int) lroundf(c - h), R = (int) lroundf(c + h);
      uint16_t wk = ((s >> 4) & 1) ? wand1 : wand2;
      bool streep = (s % 48) < 2;
      uint16_t *r = px.p + y * px.s;
      for (int x = 0; x < px.w; x++) {
        uint16_t k;
        if (x < L - 3 || x > R + 3)
          k = wk;
        else if (x < L || x > R)
          k = rk;
        else
          k = (streep && ((x / 6) & 1)) ? stroom : zw;
        r[x] = k;
      }
    }
    float by = px.h - 40;
    px.schijf(this->bx_, by + 12, 3 + rnd(0, 1.5f), k565(LI));  // exhaust
    px.schijf(this->bx_, by, 8, k565(PE));
    px.schijf(this->bx_ - 2.5f, by - 2.5f, 2.5f, k565(WIT));
  }

  // ---------------------------------------------------------------- 2 REACTORBALANS
  void start_reactor_() {
    this->p_ = 0;
    this->v_ = 0;
    this->f1_ = rnd(0, 2 * PI_F);
    this->f2_ = rnd(0, 2 * PI_F);
    this->kick_ = 0;
    this->groen_ = 0;
    this->last_ = 0;
    this->rood_piep_ = 0;
  }
  void stap_reactor_(float dt) {
    float t = this->t_spel_;
    float A = std::min(1.4f, 0.35f + t * 0.012f);  // drift grows wilder over time
    if (rnd() < dt * 0.12f * (1 + t / 40))
      this->kick_ += (rnd() < 0.5f ? -1 : 1) * A * 1.6f;
    this->kick_ *= (1 - 1.5f * dt);
    float drift = A * (0.6f * sinf(0.9f * t + this->f1_) + 0.4f * sinf(2.3f * t + this->f2_)) + this->kick_;
    this->v_ += (drift + this->gx_ * 4.0f * std::min(2.0f, 1 + t / 60)) * dt;  // more grip as the drift grows
    this->v_ *= (1 - 1.2f * dt);
    this->p_ += this->v_ * dt;
    if (this->p_ > 1) {
      this->p_ = 1;
      this->v_ = 0;
    }
    if (this->p_ < -1) {
      this->p_ = -1;
      this->v_ = 0;
    }
    float a = fabsf(this->p_);
    if (a < 0.3f)
      this->groen_ += dt;
    if (a > 0.75f) {
      this->last_ += dt * (a >= 0.999f ? 0.9f : 0.45f);
      this->rood_piep_ -= dt;
      if (this->rood_piep_ <= 0) {
        this->geluid.speel({{660, 50}});
        this->rood_piep_ = 0.45f;
      }
    } else {
      this->last_ = std::max(0.0f, this->last_ - dt * 0.12f);
      this->rood_piep_ = 0;
    }
    if (this->last_ >= 1) {
      this->last_ = 1;
      this->einde_("NOODSTOP");
    }
  }
  void teken_reactor_(Pix &px) {
    float cx = px.w / 2.0f, cy = px.h - 30.0f;
    const float R1 = 185, R0 = 135;
    if (!this->begin_(px)) {
      px.vul(k565(ZW));
      uint16_t kg = k565(GR), ky = k565(GE), kr = k565(RD), kz = k565(ZW), kl = k565(LI);
      for (int y = 0; y <= (int) cy; y++) {
        for (int x = 0; x < px.w; x++) {
          float dx = x - cx, dy = cy - y, r = sqrtf(dx * dx + dy * dy);
          if (r > R1 || r < R0 - 8)
            continue;
          if (r < R0 - 4) {
            if (r >= R0 - 8 && r < R0 - 6)
              px.p[y * px.s + x] = kl;  // thin inner line
            continue;
          }
          if (r < R0)
            continue;
          float ang = atan2f(dy, dx);    // 0 (right) .. pi (left)
          float p = 1 - 2 * ang / PI_F;    // -1 left .. +1 right
          float q = (p + 1) * 10;        // ticks every 0.1
          if (q - floorf(q) < 0.06f) {
            px.p[y * px.s + x] = kz;
            continue;
          }
          float a = fabsf(p);
          px.p[y * px.s + x] = a < 0.3f ? kg : a < 0.75f ? ky : kr;
        }
      }
      this->bewaar_(px);
    }
    float th = PI_F * (1 - (this->p_ + 1) / 2);
    float ex = cx + cosf(th) * (R1 + 6), ey = cy - sinf(th) * (R1 + 6);
    px.lijn(cx, cy, ex, ey, 2.5f, k565(WIT));
    px.schijf(cx, cy, 14, k565(LI));
    px.schijf(cx, cy, 6, k565(ZW));
    // load bar along the bottom
    int bw = px.w - 16, vul = (int) (bw * this->last_);
    px.blok(8, px.h - 9, bw, 7, k565(DONKER));
    px.blok(8, px.h - 9, vul, 7, k565(this->last_ > 0.6f ? RD : GE));
  }

  // ---------------------------------------------------------------- 3 SIGNAALJACHT
  void start_signaal_() {
    for (Obj &s : this->sig_)
      s.aan = false;
    for (Effect &e : this->eff_)
      e.t = 1;
    this->spawn_ = 1.0f;
    this->schild_ = 3;
    this->punten_ = 0;
  }
  void effect_(float x, float y, uint32_t k) {
    Effect *e = &this->eff_[0];
    for (Effect &f : this->eff_)
      if (f.t > e->t)
        e = &f;  // reuse the oldest
    *e = Effect{x, y, 0, k};
  }
  void stap_signaal_(float dt) {
    float t = this->t_spel_, kx = this->W / 2.0f, ky = this->H / 2.0f;
    this->spawn_ -= dt;
    if (this->spawn_ <= 0) {
      this->spawn_ = std::max(0.45f, 1.6f - t * 0.02f);
      for (Obj &s : this->sig_) {
        if (s.aan)
          continue;
        float a = rnd(0, 2 * PI_F);
        s.x = kx + cosf(a) * (kx + 6);
        s.y = ky + sinf(a) * (ky + 6);
        float v = std::min(120.0f, 35.0f + t * 1.2f) * rnd(0.85f, 1.15f);
        float d = hypotf(kx - s.x, ky - s.y);
        s.vx = (kx - s.x) / d * v;
        s.vy = (ky - s.y) / d * v;
        s.r = 10;
        s.aan = true;
        break;
      }
    }
    for (Obj &s : this->sig_) {
      if (!s.aan)
        continue;
      s.x += s.vx * dt;
      s.y += s.vy * dt;
      if (hypotf(s.x - kx, s.y - ky) < 18 + 12 + s.r) {
        s.aan = false;
        this->schild_--;
        this->effect_(s.x, s.y, RD);
        this->geluid.speel({{220, 90}, {165, 160}});
        if (this->schild_ <= 0) {
          this->einde_("KERN GERAAKT");
          return;
        }
      }
    }
    for (Effect &e : this->eff_)
      if (e.t < 1)
        e.t += dt;
  }
  void teken_signaal_(Pix &px) {
    float kx = px.w / 2.0f, ky = px.h / 2.0f;
    if (!this->begin_(px)) {
      px.vul(k565(ZW));
      uint16_t dk = k565(DONKER);
      px.hlijn(0, px.w - 1, (int) ky, dk);
      px.blok((int) kx, 0, 1, px.h, dk);
      for (float r : {60.0f, 110.0f, 160.0f, 210.0f})
        px.ring(kx, ky, r, 1.2f, dk);
      this->bewaar_(px);
    }
    float puls = 0.5f + 0.5f * sinf(esphome::millis() / 1000.0f * 5.0f);
    for (int i = 0; i < this->schild_; i++)
      px.ring(kx, ky, 24 + i * 5, 2, k565(LI));
    px.schijf(kx, ky, 15 + puls * 2, k565(BL));
    px.schijf(kx, ky, 6, k565(WIT));
    for (Obj &s : this->sig_) {
      if (!s.aan)
        continue;
      px.ring(s.x, s.y, s.r + 3 + 2 * puls, 1.5f, k565(OR));
      px.schijf(s.x, s.y, s.r, k565(RD));
    }
    for (Effect &e : this->eff_) {
      if (e.t >= 0.3f)
        continue;
      px.ring(e.x, e.y, 6 + e.t * 90, 2.5f, k565(e.k));
    }
  }
};

inline Box &box() {
  static Box b;
  return b;
}

}  // namespace spel
