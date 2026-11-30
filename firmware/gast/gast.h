#pragma once
// M.A.R.S. 14 - shared helpers for the guest programs (spelbox, wachtpost, wachter, lab).
//   Pix       pixel drawing on an LVGL canvas (RGB565, buffer in PSRAM)
//   Geluid    tones on the speaker (can be muted) and switching the shared I2S bus to the microphone
//   Mic       microphone level (dBFS) and pitch (autocorrelation), filled from the microphone task
//   Houding   screen axes from the QMI8658, which side is down, shake detection
//   nvs_*     settings in an OWN NVS namespace per program (never ESPHome preferences: M.A.R.S. shares the NVS)
// Included in main.cpp via esphome: includes.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#include "esp_heap_caps.h"
#include "lvgl.h"
#include "nvs.h"

#include "esphome/components/audio/audio.h"
#include "esphome/components/microphone/microphone.h"
#include "esphome/components/output/binary_output.h"
#include "esphome/components/speaker/speaker.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"

namespace lcars {

// LCARS colours (M.A.R.S. palette; guests use lilac/blue for their frame)
constexpr uint32_t BL = 0x9999FF, LI = 0xCC99CC, PE = 0xFFCC99, OR = 0xFF9900, RD = 0xCC6666, GR = 0x66CC66,
                   GE = 0xFFCC66, WIT = 0xFFFFFF, ZW = 0x000000, DONKER = 0x2A2A38, GRIJS = 0x555566,
                   PANEEL = 0x1C1C26;
constexpr float PI_F = 3.14159265f;

inline uint16_t k565(uint32_t h) { return lv_color_to_u16(lv_color_hex(h)); }
inline uint32_t meng(uint32_t a, uint32_t b, float t) {  // colour a -> b
  t = std::max(0.0f, std::min(1.0f, t));
  auto c = [&](int s) { return (uint32_t) (((a >> s) & 255) * (1 - t) + ((b >> s) & 255) * t) & 255; };
  return (c(16) << 16) | (c(8) << 8) | c(0);
}
inline float rnd() { return (esphome::random_uint32() >> 8) * (1.0f / 16777216.0f); }
inline float rnd(float a, float b) { return a + (b - a) * rnd(); }
inline int rnd_int(int n) { return std::min(n - 1, (int) (rnd() * n)); }

inline void komma(char *b) {
  for (char *p = b; *p; p++)
    if (*p == '.')
      *p = ',';
}

// ---------------------------------------------------------------- LVGL helpers
inline void zet_tekst(lv_obj_t *l, const char *t) {
  if (l != nullptr)
    lv_label_set_text(l, t);
}
inline void zet_tekst(lv_obj_t *l, const std::string &t) { zet_tekst(l, t.c_str()); }
inline void zichtbaar(lv_obj_t *o, bool z) {
  if (o == nullptr)
    return;
  if (z)
    lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
  else
    lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}
inline void zet_kleur(lv_obj_t *o, uint32_t k) {  // background colour of a button / block
  if (o != nullptr)
    lv_obj_set_style_bg_color(o, lv_color_hex(k), LV_PART_MAIN);
}
inline void zet_tekstkleur(lv_obj_t *o, uint32_t k) {
  if (o != nullptr)
    lv_obj_set_style_text_color(o, lv_color_hex(k), LV_PART_MAIN);
}
// touch point relative to an object (canvas)
inline void tikpunt(lv_obj_t *o, int &x, int &y) {
  lv_point_t p;
  lv_indev_get_point(lv_indev_active(), &p);
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  x = p.x - a.x1;
  y = p.y - a.y1;
}

// ---------------------------------------------------------------- NVS (own namespace per program)
inline int nvs_lees(const char *ns, const char *k, int standaard) {
  nvs_handle_t h;
  int32_t v = standaard;
  if (nvs_open(ns, NVS_READONLY, &h) == ESP_OK) {
    nvs_get_i32(h, k, &v);
    nvs_close(h);
  }
  return v;
}
inline void nvs_schrijf(const char *ns, const char *k, int v) {
  nvs_handle_t h;
  if (nvs_open(ns, NVS_READWRITE, &h) == ESP_OK) {
    nvs_set_i32(h, k, v);
    nvs_commit(h);
    nvs_close(h);
  }
}

// screen brightness and volume as set in M.A.R.S. (written by M.A.R.S. just before it starts a guest)
inline float mars_helder() {
  static int p = nvs_lees("mars_gast", "helder", 75);  // read once: only M.A.R.S. changes it
  return std::max(5, std::min(100, p)) / 100.0f;
}
inline float mars_volume() {  // same scale as M.A.R.S. (mars_audio::set_volume_level), step 1..10
  static int n0 = nvs_lees("mars_gast", "volume", 2);
  int n = std::max(1, std::min(10, n0));
  float db = -33.0f + 4.0f * n;
  return (191.0f + 2.0f * db) / 255.0f;
}

// ---------------------------------------------------------------- pixels of a canvas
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
  void zet(int x, int y, uint16_t k) {
    if ((unsigned) x < (unsigned) this->w && (unsigned) y < (unsigned) this->h)
      this->p[y * this->s + x] = k;
  }
  uint16_t lees(int x, int y) const {
    if ((unsigned) x < (unsigned) this->w && (unsigned) y < (unsigned) this->h)
      return this->p[y * this->s + x];
    return 0;
  }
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
  // rounded rectangle (LCARS pill when r = bh/2)
  void pil(int x, int y, int bw, int bh, int r, uint16_t k) {
    r = std::min(r, std::min(bw, bh) / 2);
    for (int j = 0; j < bh; j++) {
      int in = 0;
      int dy = j < r ? r - j : (j >= bh - r ? j - (bh - r - 1) : 0);
      if (dy > 0)
        in = r - (int) lroundf(sqrtf((float) (r * r - dy * dy)));
      this->hlijn(x + in, x + bw - 1 - in, y + j, k);
    }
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
  // arc from angle a0 to a1 (radians, 0 = right, counter-clockwise = up), thickness d
  void boog(float cx, float cy, float r, float d, float a0, float a1, uint16_t k) {
    if (a1 < a0)
      std::swap(a0, a1);
    int n = std::max(4, (int) ((a1 - a0) * r));
    for (int i = 0; i <= n; i++) {
      float a = a0 + (a1 - a0) * i / n;
      this->schijf(cx + cosf(a) * (r - d / 2), cy - sinf(a) * (r - d / 2), d / 2, k);
    }
  }
  void lijn(float x1, float y1, float x2, float y2, float r, uint16_t k) {
    float dx = x2 - x1, dy = y2 - y1;
    int n = std::max(1, (int) std::max(fabsf(dx), fabsf(dy)));
    for (int i = 0; i <= n; i++) {
      float x = x1 + dx * i / n, y = y1 + dy * i / n;
      if (r <= 0.6f)
        this->zet((int) lroundf(x), (int) lroundf(y), k);
      else
        this->schijf(x, y, r, k);
    }
  }
  void kader(int d, uint16_t k) {
    this->blok(0, 0, this->w, d, k);
    this->blok(0, this->h - d, this->w, d, k);
    this->blok(0, 0, d, this->h, k);
    this->blok(this->w - d, 0, d, this->h, k);
  }
};

// static background: draw once, then copy it in at the start of every frame
struct Achtergrond {
  uint16_t *kopie = nullptr;
  int sleutel = -1;  // which drawing the copy holds
  bool begin(Pix &px, int s) {
    if (this->sleutel != s || this->kopie == nullptr)
      return false;
    for (int y = 0; y < px.h; y++)
      memcpy(px.p + y * px.s, this->kopie + y * px.w, px.w * 2);
    return true;
  }
  void bewaar(Pix &px, int s) {
    if (this->kopie == nullptr)
      this->kopie = (uint16_t *) heap_caps_malloc((size_t) px.w * px.h * 2, MALLOC_CAP_SPIRAM);
    if (this->kopie == nullptr)
      return;
    for (int y = 0; y < px.h; y++)
      memcpy(this->kopie + y * px.w, px.p + y * px.s, px.w * 2);
    this->sleutel = s;
  }
};

// 7-segment style digits drawn with pills (large clocks / counters without a huge font)
inline void segment_cijfer(Pix &px, int x, int y, int w, int h, int t, int cijfer, uint16_t aan, uint16_t uit) {
  static const uint8_t SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  uint8_t s = (cijfer >= 0 && cijfer <= 9) ? SEG[cijfer] : 0x40;
  int hm = h / 2;
  // the unlit segments first, then the lit ones on top (an unlit middle bar must never cut into a lit one)
  for (int pass = 0; pass < 2; pass++) {
    auto teken = [&](int bit) { return (((s >> bit) & 1) != 0) == (pass == 1); };
    uint16_t k = pass == 1 ? aan : uit;
    if (teken(0)) px.pil(x + t / 2, y, w - t, t, t / 2, k);                      // a
    if (teken(1)) px.pil(x + w - t, y + t / 2, t, hm - t / 2, t / 2, k);         // b
    if (teken(2)) px.pil(x + w - t, y + hm, t, hm - t / 2, t / 2, k);            // c
    if (teken(3)) px.pil(x + t / 2, y + h - t, w - t, t, t / 2, k);              // d
    if (teken(4)) px.pil(x, y + hm, t, hm - t / 2, t / 2, k);                    // e
    if (teken(5)) px.pil(x, y + t / 2, t, hm - t / 2, t / 2, k);                 // f
    if (teken(6)) px.pil(x + t / 2, y + hm - t / 2, w - t, t, t / 2, k);         // g
  }
}

// ---------------------------------------------------------------- sound
struct Toon {
  float hz;  // 0 = silence
  int ms;
};

class Geluid {
 public:
  static constexpr int SR = 48000;
  static constexpr size_t MAX = SR * 8 / 10;  // 0.8 s per call
  float amp = 3200.0f;                        // about -20 dBFS, like the M.A.R.S. clicks

  // one shared instance for all modes (lcars::geluid()); every mode may call koppel, nothing is overwritten by null
  void koppel(esphome::speaker::Speaker *s, esphome::output::BinaryOutput *pa,
              esphome::microphone::Microphone *m = nullptr) {
    if (s != nullptr)
      this->spk_ = s;
    if (pa != nullptr)
      this->pa_ = pa;
    if (m != nullptr)
      this->mic_ = m;
  }
  // beeps on / muted (alarms play anyway: speel(..., true))
  void zet(bool aan) {
    this->aan_ = aan;
    if (!this->mic_modus_)
      this->spreker_();
  }
  bool aan() const { return this->aan_; }
  // the I2S bus is shared: microphone on = speaker off (and back)
  void mic_modus(bool m) {
    if (m == this->mic_modus_)
      return;
    this->mic_modus_ = m;
    if (m) {
      if (this->pa_ != nullptr)
        this->pa_->turn_off();
      if (this->spk_ != nullptr && this->gestart_) {
        this->spk_->stop();
        this->gestart_ = false;
      }
      if (this->mic_ != nullptr)
        this->mic_->start();
    } else {
      if (this->mic_ != nullptr)
        this->mic_->stop();
      this->spreker_();
    }
  }
  bool mic_modus() const { return this->mic_modus_; }
  void speel(std::initializer_list<Toon> tonen, bool ook_stil = false) {
    this->speel(std::vector<Toon>(tonen), ook_stil);
  }
  void speel(const std::vector<Toon> &tonen, bool ook_stil = false) {
    if ((!this->aan_ && !ook_stil) || this->spk_ == nullptr || this->mic_modus_)
      return;
    if (!this->gestart_)
      this->spreker_();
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
          v = this->amp * env * sinf(2.0f * PI_F * t.hz * i / SR);
        }
        this->buf_[2 * n] = this->buf_[2 * n + 1] = (int16_t) v;
      }
    }
    this->spk_->play((const uint8_t *) this->buf_, n * 4, 0);
  }

 protected:
  // the speaker keeps running (silence when nothing plays) and the amplifier stays on: no start-up delay, and
  // alarms sound even when the beeps are muted
  void spreker_() {
    if (this->spk_ != nullptr && !this->gestart_) {
      this->spk_->set_audio_stream_info(esphome::audio::AudioStreamInfo(16, 2, SR));
      this->spk_->set_volume(mars_volume());  // the volume step of M.A.R.S.
      this->spk_->start();
      this->gestart_ = true;
    }
    if (this->pa_ != nullptr)
      this->pa_->turn_on();
  }
  esphome::speaker::Speaker *spk_{nullptr};
  esphome::output::BinaryOutput *pa_{nullptr};
  esphome::microphone::Microphone *mic_{nullptr};
  bool aan_{true}, gestart_{false}, mic_modus_{false};

 public:
  bool altijd_{false};  // alarms: amplifier on even when the beeps are muted

 protected:
  int16_t *buf_{nullptr};
};

// ---------------------------------------------------------------- microphone: level + pitch
class Mic {
 public:
  static constexpr int SR16 = 16000;  // 48 kHz decimated by 3
  static constexpr int N = 2048;      // ring for the pitch (128 ms)

  void koppel(esphome::microphone::Microphone *m) {
    if (m == nullptr || this->gekoppeld_)
      return;
    this->gekoppeld_ = true;
    this->ring_ = (float *) heap_caps_calloc(N, sizeof(float), MALLOC_CAP_SPIRAM);
    m->add_data_callback([this](const std::vector<uint8_t> &data) { this->data_(data); });
  }
  float niveau_db() const { return this->db_.load(); }  // RMS of the last block, dBFS (silence ~ -70)
  // pitch in Hz of the last 128 ms (0 = no clear tone)
  float toonhoogte() {
    if (this->ring_ == nullptr)
      return 0;
    static float x[N];
    int w = this->schrijf_.load();
    for (int i = 0; i < N; i++)
      x[i] = this->ring_[(w + i) % N];
    // remove the DC offset of the microphone, then check there is enough signal
    float gem = 0;
    for (int i = 0; i < N; i++)
      gem += x[i];
    gem /= N;
    float e = 0;
    for (int i = 0; i < N; i++) {
      x[i] -= gem;
      e += x[i] * x[i];
    }
    if (e < N * 2e-6f)
      return 0;
    // YIN (de Cheveigné & Kawahara): difference function, cumulative mean normalised, first dip below 0.15.
    // Plain autocorrelation is always highest at the shortest lag for a smooth (voice) signal: that gave 1000 Hz.
    const int lo = SR16 / 1000, hi = SR16 / 70, M = N - hi;
    static float d[SR16 / 70 + 2];
    d[0] = 1;
    float som = 0;
    int tau = -1;
    for (int t = 1; t <= hi; t++) {
      float s = 0;
      for (int i = 0; i < M; i++) {
        float v = x[i] - x[i + t];
        s += v * v;
      }
      som += s;
      d[t] = som > 0 ? s * t / som : 1;
      if (tau < 0 && t >= lo + 1 && d[t - 1] < 0.15f && d[t] >= d[t - 1])
        tau = t - 1;  // local minimum after dropping below the threshold
    }
    if (tau < 0) {  // no clear dip: take the global minimum if it is good enough
      float best = 1;
      for (int t = lo; t <= hi; t++)
        if (d[t] < best) {
          best = d[t];
          tau = t;
        }
      if (best > 0.3f)
        return 0;
    }
    // parabolic interpolation around the dip
    float t = tau;
    if (tau > 1 && tau < hi) {
      float a = d[tau - 1], b = d[tau], c = d[tau + 1], noemer = a - 2 * b + c;
      if (fabsf(noemer) > 1e-9f)
        t = tau + 0.5f * (a - c) / noemer;
    }
    return (float) SR16 / t;
  }

 protected:
  void data_(const std::vector<uint8_t> &data) {
    const int16_t *s = (const int16_t *) data.data();
    size_t frames = data.size() / 4;  // stereo 16-bit: same signal on L and R
    if (frames == 0)
      return;
    double som = 0;
    for (size_t i = 0; i < frames; i++) {
      float v = s[2 * i] / 32768.0f;
      som += v * v;
      this->acc_ += v;
      if (++this->dec_ == 3) {
        if (this->ring_ != nullptr) {
          int w = this->schrijf_.load();
          this->ring_[w] = this->acc_ / 3;
          this->schrijf_.store((w + 1) % N);
        }
        this->acc_ = 0;
        this->dec_ = 0;
      }
    }
    float rms = sqrtf((float) (som / frames));
    this->db_.store(20.0f * log10f(rms + 1e-6f));
  }
  bool gekoppeld_ = false;
  float *ring_ = nullptr;
  std::atomic<int> schrijf_{0};
  std::atomic<float> db_{-90.0f};
  float acc_ = 0;
  int dec_ = 0;
};

// one speaker / microphone for all modes; the mute setting is shared (NVS "mars_modi")
inline Geluid &geluid() {
  static Geluid g;
  return g;
}
inline Mic &mic() {
  static Mic m;
  return m;
}
inline void geluid_laden() { geluid().zet(nvs_lees("mars_modi", "geluid", 1) != 0); }
inline bool wissel_geluid() {
  bool aan = !geluid().aan();
  geluid().zet(aan);
  nvs_schrijf("mars_modi", "geluid", aan ? 1 : 0);
  geluid().speel({{1320, 40}, {1760, 60}});
  return aan;
}

// ---------------------------------------------------------------- how M.A.R.S. is held
// screen axes (measured 19-11): a_r = to the right, a_u = to the top of the screen, a_o = out of the screen
enum Stand : uint8_t { PLAT_OMHOOG = 0, PLAT_OMLAAG, RECHTOP, OP_KOP, LINKS_OMLAAG, RECHTS_OMLAAG, ONBEKEND };
inline const char *const STAND_NAAM[] = {"SCHERM OMHOOG", "SCHERM OMLAAG", "RECHTOP", "OP ZIJN KOP",
                                         "LINKERKANT OMLAAG", "RECHTERKANT OMLAAG", "SCHUIN"};

class Houding {
 public:
  float r = 0, u = 0, o = 1;  // filtered gravity in screen axes (g)
  float a = 1;                // |a| unfiltered
  bool schudt = false;        // shaking right now
  float schud_kracht = 0;     // peak |a|-1 of the current/last shake

  // call every 20..40 ms; returns true once when a shake has just ended (>= 0.25 s of shaking)
  bool stap(float ax, float ay, float az, float dt) {
    if (std::isnan(ax) || std::isnan(ay) || std::isnan(az))
      return false;
    float ar = ax, au = -ay, ao = -az;
    this->a = sqrtf(ar * ar + au * au + ao * ao);
    float f = std::min(1.0f, dt * 6.0f);
    this->r += (ar - this->r) * f;
    this->u += (au - this->u) * f;
    this->o += (ao - this->o) * f;
    float d = fabsf(this->a - 1.0f);
    bool klaar = false;
    if (d > 0.55f) {
      if (!this->schudt) {
        this->schudt = true;
        this->schud_t_ = 0;
        this->schud_kracht = 0;
      }
      this->stil_t_ = 0;
      this->schud_kracht = std::max(this->schud_kracht, d);
    }
    if (this->schudt) {
      this->schud_t_ += dt;
      if (d < 0.25f)
        this->stil_t_ += dt;
      if (this->stil_t_ > 0.35f) {
        this->schudt = false;
        klaar = this->schud_t_ > 0.6f;  // incl. the 0.35 s calm: at least ~0.25 s of real shaking
      }
    }
    return klaar;
  }
  Stand stand(float drempel = 0.8f) const {
    if (this->o > drempel)
      return PLAT_OMHOOG;
    if (this->o < -drempel)
      return PLAT_OMLAAG;
    if (this->u > drempel)
      return RECHTOP;
    if (this->u < -drempel)
      return OP_KOP;
    if (this->r > drempel)
      return LINKS_OMLAAG;  // right side up
    if (this->r < -drempel)
      return RECHTS_OMLAAG;
    return ONBEKEND;
  }

 protected:
  float schud_t_ = 0, stil_t_ = 0;
};

// ---------------------------------------------------------------- Dutch date words
inline const char *const DAG[7] = {"ZONDAG", "MAANDAG", "DINSDAG", "WOENSDAG", "DONDERDAG", "VRIJDAG", "ZATERDAG"};
inline const char *const MAAND[12] = {"JANUARI", "FEBRUARI", "MAART",     "APRIL",   "MEI",      "JUNI",
                                      "JULI",    "AUGUSTUS", "SEPTEMBER", "OKTOBER", "NOVEMBER", "DECEMBER"};

// ---------------------------------------------------------------- canvas -> 24-bit BMP on the SD card
inline bool bewaar_bmp(lv_obj_t *c, const std::string &pad) {
  Pix px(c);
  if (!px.ok() || pad.empty())
    return false;
  FILE *f = fopen(pad.c_str(), "wb");
  if (f == nullptr)
    return false;
  int rij = (px.w * 3 + 3) & ~3;
  uint32_t data = (uint32_t) rij * px.h, tot = 54 + data;
  uint8_t kop[54] = {'B', 'M'};
  auto u32 = [&](int o, uint32_t v) {
    kop[o] = v;
    kop[o + 1] = v >> 8;
    kop[o + 2] = v >> 16;
    kop[o + 3] = v >> 24;
  };
  u32(2, tot);
  u32(10, 54);
  u32(14, 40);
  u32(18, px.w);
  u32(22, px.h);
  kop[26] = 1;
  kop[28] = 24;
  u32(34, data);
  fwrite(kop, 1, 54, f);
  std::vector<uint8_t> r(rij, 0);
  for (int y = px.h - 1; y >= 0; y--) {
    for (int x = 0; x < px.w; x++) {
      lv_color_t k = lv_color_make(0, 0, 0);
      uint16_t v = px.p[y * px.s + x];
      // RGB565 -> 888
      k.red = ((v >> 11) & 31) * 255 / 31;
      k.green = ((v >> 5) & 63) * 255 / 63;
      k.blue = (v & 31) * 255 / 31;
      r[x * 3] = k.blue;
      r[x * 3 + 1] = k.green;
      r[x * 3 + 2] = k.red;
    }
    fwrite(r.data(), 1, rij, f);
  }
  fclose(f);
  return true;
}

}  // namespace lcars
