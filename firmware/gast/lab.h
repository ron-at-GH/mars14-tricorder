#pragma once
// M.A.R.S. 14 - GAST 4: LAB (experiments with the senses of M.A.R.S.).
//   0 DRAAIMETER     gyroscope: turning speed (°/s, RPM), max, number of turns (desk chair, turntable)
//   1 SLINGER        hang M.A.R.S. on a cord: period T from the gyroscope, g = 4·pi²·L/T² (length adjustable)
//   2 TOONTREFFER    M.A.R.S. plays a note, you sing it back; 5 rounds, score by how close (cents)
//   3 KLAPMETER      microphone level, peak hold, clap counter, loudest clap ever
//   4 WARMTEPORTRET  thermal camera as art: 5 palettes, freeze, save as BMP (/sd/MARS14/KUNSTnnn.BMP)
// Settings + records in the own NVS namespace "mars_lab". Helpers: gast.h.

#include "gast.h"

#include "esphome/components/mars_sd/mars_sd.h"
#include "esphome/components/mlx90640/mlx90640.h"

namespace lab {
using namespace lcars;

inline int nvs_lees(const char *k, int d) { return lcars::nvs_lees("mars_lab", k, d); }
inline void nvs_schrijf(const char *k, int v) { lcars::nvs_schrijf("mars_lab", k, v); }

enum Proef : uint8_t { DRAAI = 0, SLINGER, TOON, KLAP, PORTRET, N_PROEF };
inline const char *const NAAM[N_PROEF] = {"DRAAIMETER", "SLINGER", "TOONTREFFER", "KLAPMETER", "WARMTEPORTRET"};
inline const char *const UITLEG[N_PROEF] = {
    "LEG M.A.R.S. PLAT OP EEN BUREAUSTOEL OF DRAAITAFEL EN DRAAI. NUL = OPNIEUW TELLEN.",
    "HANG M.A.R.S. AAN EEN KOORD EN LAAT HEM RUSTIG SLINGEREN. STEL DE KOORDLENGTE IN (OPHANGPUNT TOT MIDDEN).",
    "M.A.R.S. SPEELT EEN TOON. ZING OF NEURIE HEM NA (EEN OCTAAF HOGER OF LAGER MAG). 5 RONDES.",
    "KLAP, ROEP OF FLUIT: M.A.R.S. MEET HET GELUID (ONGEKALIBREERD) EN TELT DE KLAPPEN.",
    "RICHT OP IETS WARMS. TIK OP HET BEELD = BEVRIEZEN. BEWAAR = BMP OP DE MICRO-SD."};
inline const char *const PALET_NAAM[5] = {"IJZER", "REGENBOOG", "LCARS", "NACHTZICHT", "GRIJS"};
constexpr int SIG = 200;  // samples in the graphs

struct Ui {
  lv_obj_t *doek = nullptr, *titel = nullptr, *hud = nullptr, *k1 = nullptr, *k2 = nullptr, *info = nullptr,
           *groot = nullptr, *rec_toon = nullptr, *rec_klap = nullptr;
};

class Lab {
 public:
  Geluid geluid;
  Mic mic;

  void koppel(const Ui &u, esphome::mlx90640::MLX90640Component *mlx, esphome::mars_sd::MarsSd *sd,
              esphome::speaker::Speaker *spk, esphome::output::BinaryOutput *pa,
              esphome::microphone::Microphone *m) {
    this->ui_ = u;
    this->mlx_ = mlx;
    this->sd_ = sd;
    this->geluid.koppel(spk, pa, m);
    this->geluid.zet(true);
    this->mic.koppel(m);
    this->lengte_cm_ = nvs_lees("lengte", 50);
    this->palet_ = nvs_lees("palet", 0) % 5;
    this->menu_toon();
  }
  int proef() const { return this->proef_; }

  void menu_toon() {
    this->actief_ = false;
    this->geluid.mic_modus(false);
    char b[48];
    int r = nvs_lees("rec_toon", 0);
    snprintf(b, sizeof(b), r ? "RECORD %d PUNTEN" : "NOG GEEN RECORD", r);
    zet_tekst(this->ui_.rec_toon, b);
    r = nvs_lees("rec_klap", 0);
    snprintf(b, sizeof(b), r ? "RECORD %d DB" : "NOG GEEN RECORD", r);
    zet_tekst(this->ui_.rec_klap, b);
  }
  void kies(int p) {
    this->proef_ = (Proef) std::max(0, std::min(N_PROEF - 1, p));
    this->actief_ = true;
    this->t_vorig_ = esphome::millis();
    zet_tekst(this->ui_.titel, NAAM[this->proef_]);
    zet_tekst(this->ui_.groot, "");
    zet_tekst(this->ui_.info, UITLEG[this->proef_]);
    for (float &v : this->sig_)
      v = 0;
    this->sig_i_ = 0;
    this->geluid.mic_modus(this->proef_ == KLAP);
    switch (this->proef_) {
      case DRAAI:
        this->draai_nul();
        break;
      case SLINGER:
        this->n_per_ = 0;
        this->t_kruis_ = 0;
        break;
      case TOON:
        this->toon_fase_ = 0;
        this->ronde_ = 0;
        this->totaal_ = 0;
        break;
      case KLAP:
        this->piek_ = -90;
        this->klappen_ = 0;
        break;
      default:
        this->bevroren_ = false;
        break;
    }
    this->knoppen_();
  }
  void knop1() {
    switch (this->proef_) {
      case DRAAI: this->draai_nul(); break;
      case SLINGER: this->lengte_(+5); break;
      case TOON: this->toon_start_(); break;
      case KLAP:
        this->piek_ = -90;
        this->klappen_ = 0;
        break;
      default:
        this->palet_ = (this->palet_ + 1) % 5;
        nvs_schrijf("palet", this->palet_);
        this->lut_klaar_ = -1;
        break;
    }
    this->knoppen_();
  }
  void knop2() {
    switch (this->proef_) {
      case SLINGER: this->lengte_(-5); break;
      case TOON:
        if (this->toon_fase_ != 0 && this->toon_fase_ != 1) {
          this->geluid.mic_modus(false);
          this->speel_ref_();
          this->toon_fase_ = 1;
          this->fase_t_ = 0;
        }
        break;
      case PORTRET: this->bewaar_(); break;
      default: break;
    }
    this->knoppen_();
  }
  void tik(int, int) {
    if (this->proef_ == PORTRET) {
      this->bevroren_ = !this->bevroren_;
      this->knoppen_();
    }
  }
  void draai_nul() {
    this->hoek_ = 0;
    this->max_ = 0;
    this->hele_ = 0;
  }

  // every 30 ms
  void stap(float ax, float ay, float az, float gx, float gy, float gz) {
    if (!this->actief_)
      return;
    uint32_t nu = esphome::millis();
    float dt = std::min(0.1f, (nu - this->t_vorig_) / 1000.0f);
    this->t_vorig_ = nu;
    if (std::isnan(gx) || std::isnan(ax))
      gx = gy = gz = 0, ax = ay = 0, az = 1;
    switch (this->proef_) {
      case DRAAI: this->stap_draai_(dt, ax, ay, az, gx, gy, gz); break;
      case SLINGER: this->stap_slinger_(dt, gx, gy, gz); break;
      case TOON: this->stap_toon_(dt); break;
      case KLAP: this->stap_klap_(dt); break;
      default: break;
    }
    this->teken_t_ -= dt;
    if (this->teken_t_ <= 0) {
      this->teken_t_ = this->proef_ == PORTRET ? 0.25f : 0.06f;
      this->teken_();
    }
  }

 protected:
  Ui ui_;
  esphome::mlx90640::MLX90640Component *mlx_ = nullptr;
  esphome::mars_sd::MarsSd *sd_ = nullptr;
  Proef proef_ = DRAAI;
  bool actief_ = false;
  uint32_t t_vorig_ = 0;
  float teken_t_ = 0;
  float sig_[SIG] = {};
  int sig_i_ = 0;
  // DRAAIMETER
  float hoek_ = 0, max_ = 0, w_ = 0;
  int hele_ = 0;
  // SLINGER
  int lengte_cm_ = 50, n_per_ = 0, as_ = 2;
  float per_[6] = {}, t_kruis_ = 0, s_vorig_ = 0, var_[3] = {0, 0, 0}, ampl_ = 0, s_f_ = 0;
  // TOONTREFFER
  int toon_fase_ = 0, ronde_ = 0, totaal_ = 0, n_meet_ = 0, n_raak_ = 0;
  float ref_hz_ = 220, fase_t_ = 0, cent_ = NAN, hz_ = 0, meet_t_ = 0;
  // KLAPMETER
  float piek_ = -90, niveau_ = -90, vorig_db_ = -90, klap_koel_ = 0;
  int klappen_ = 0;
  // WARMTEPORTRET
  int palet_ = 0, lut_klaar_ = -1;
  uint16_t lut_[256] = {};
  bool bevroren_ = false;
  float lo_ = 20, hi_ = 30;
  std::string melding_;
  float melding_t_ = 0;

  void sig_zet_(float v) {
    this->sig_[this->sig_i_] = v;
    this->sig_i_ = (this->sig_i_ + 1) % SIG;
  }
  void knoppen_() {
    const char *k1 = "", *k2 = "";
    char b[32];
    switch (this->proef_) {
      case DRAAI: k1 = "NUL"; break;
      case SLINGER:
        k1 = "L +5 CM";
        k2 = "L -5 CM";
        break;
      case TOON:
        k1 = this->toon_fase_ == 0 ? "START" : "OPNIEUW";
        k2 = "HERHAAL\nTOON";
        break;
      case KLAP: k1 = "NUL"; break;
      default:
        snprintf(b, sizeof(b), "PALET\n%s", PALET_NAAM[this->palet_]);
        k1 = b;
        k2 = "BEWAAR";
        break;
    }
    zet_tekst(this->ui_.k1, k1);
    zet_tekst(this->ui_.k2, k2);
  }
  void hud_(const char *t) { zet_tekst(this->ui_.hud, t); }

  // ---------------------------------------------------------------- DRAAIMETER
  void stap_draai_(float dt, float ax, float ay, float az, float gx, float gy, float gz) {
    float g = sqrtf(ax * ax + ay * ay + az * az);
    if (g < 0.3f)
      g = 1;
    float w = (gx * ax + gy * ay + gz * az) / g;  // rotation about the vertical, °/s (sign: direction)
    this->w_ += (w - this->w_) * std::min(1.0f, dt * 8);
    if (fabsf(this->w_) < 1.5f)
      w = 0;  // gyro drift at rest
    this->hoek_ += w * dt;
    this->max_ = std::max(this->max_, fabsf(this->w_));
    int hele = (int) (fabsf(this->hoek_) / 360);
    if (hele != this->hele_) {
      this->hele_ = hele;
      this->geluid.speel({{1568, 30}});
    }
    this->sig_zet_(this->w_);
    char b[96];
    snprintf(b, sizeof(b), "%.0f °/S", fabsf(this->w_));
    zet_tekst(this->ui_.groot, b);
    snprintf(b, sizeof(b), "%.1f RPM  ·  MAX %.0f °/S\n%.2f OMWENTELINGEN %s", fabsf(this->w_) / 6, this->max_,
             fabsf(this->hoek_) / 360, this->hoek_ >= 0 ? "LINKSOM" : "RECHTSOM");
    komma(b);
    zet_tekst(this->ui_.info, b);
    this->hud_("GYROSCOOP");
  }

  // ---------------------------------------------------------------- SLINGER
  void lengte_(int d) {
    this->lengte_cm_ = std::max(10, std::min(300, this->lengte_cm_ + d));
    nvs_schrijf("lengte", this->lengte_cm_);
  }
  void stap_slinger_(float dt, float gx, float gy, float gz) {
    float v[3] = {gx, gy, gz};
    for (int i = 0; i < 3; i++)
      this->var_[i] += (v[i] * v[i] - this->var_[i]) * std::min(1.0f, dt * 0.5f);
    int as = 0;
    for (int i = 1; i < 3; i++)
      if (this->var_[i] > this->var_[as])
        as = i;
    if (as != this->as_) {
      this->as_ = as;
      this->n_per_ = 0;
    }
    float s = v[as];
    this->s_f_ += (s - this->s_f_) * std::min(1.0f, dt * 12);
    this->ampl_ = std::max(this->ampl_ * (1 - dt * 0.3f), fabsf(this->s_f_));
    this->t_kruis_ += dt;
    if (this->s_vorig_ < 0 && this->s_f_ >= 0 && this->ampl_ > 8) {  // rising zero crossing
      if (this->t_kruis_ > 0.25f && this->t_kruis_ < 6) {
        for (int i = 5; i > 0; i--)
          this->per_[i] = this->per_[i - 1];
        this->per_[0] = this->t_kruis_;
        this->n_per_ = std::min(6, this->n_per_ + 1);
      }
      this->t_kruis_ = 0;
    }
    this->s_vorig_ = this->s_f_;
    this->sig_zet_(this->s_f_);
    char b[128];
    float L = this->lengte_cm_ / 100.0f, T_verw = 2 * PI_F * sqrtf(L / 9.81f);
    if (this->n_per_ >= 2) {
      float p[6];
      int n = this->n_per_;
      std::copy(this->per_, this->per_ + n, p);
      std::sort(p, p + n);
      float T = p[n / 2];
      float g = 4 * PI_F * PI_F * L / (T * T);
      snprintf(b, sizeof(b), "T = %.2f S", T);
      komma(b);
      zet_tekst(this->ui_.groot, b);
      snprintf(b, sizeof(b), "KOORD %d CM  ·  g = %.2f M/S²  (AARDE 9,81)\nVERWACHT T = %.2f S  ·  UITSLAG %.0f °/S",
               this->lengte_cm_, g, T_verw, this->ampl_);
    } else {
      zet_tekst(this->ui_.groot, this->ampl_ > 8 ? "METEN..." : "LAAT SLINGEREN");
      snprintf(b, sizeof(b), "KOORD %d CM  ·  VERWACHT T = %.2f S (MET g = 9,81)", this->lengte_cm_, T_verw);
    }
    komma(b);
    zet_tekst(this->ui_.info, b);
    this->hud_("GYROSCOOP");
  }

  // ---------------------------------------------------------------- TOONTREFFER
  static const char *noot_naam_(float hz) {
    static const char *const N[12] = {"A", "A#", "B", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#"};
    int n = (int) lroundf(12 * log2f(hz / 440.0f));
    return N[((n % 12) + 12) % 12];
  }
  void speel_ref_() { this->geluid.speel({{this->ref_hz_, 1100}}); }
  void toon_start_() {
    this->ronde_ = 0;
    this->totaal_ = 0;
    this->volgende_ronde_();
  }
  void volgende_ronde_() {
    static const float NOTEN[] = {196.0f, 220.0f, 246.9f, 261.6f, 293.7f, 329.6f, 349.2f, 392.0f};
    this->ref_hz_ = NOTEN[rnd_int(8)];
    this->ronde_++;
    this->geluid.mic_modus(false);
    this->speel_ref_();
    this->toon_fase_ = 1;
    this->fase_t_ = 0;
    this->n_meet_ = this->n_raak_ = 0;
    this->cent_ = NAN;
  }
  void stap_toon_(float dt) {
    this->fase_t_ += dt;
    char b[96];
    switch (this->toon_fase_) {
      case 0:
        zet_tekst(this->ui_.groot, "TIK START");
        this->hud_("");
        return;
      case 1:  // reference note sounds
        snprintf(b, sizeof(b), "LUISTER: %s", noot_naam_(this->ref_hz_));
        zet_tekst(this->ui_.groot, b);
        if (this->fase_t_ > 1.3f) {
          this->geluid.mic_modus(true);
          this->toon_fase_ = 2;
          this->fase_t_ = 0;
          this->meet_t_ = 0;
        }
        break;
      case 2:  // sing
        snprintf(b, sizeof(b), "ZING: %s", noot_naam_(this->ref_hz_));
        zet_tekst(this->ui_.groot, b);
        this->meet_t_ += dt;
        if (this->fase_t_ > 0.3f && this->meet_t_ >= 0.1f) {
          this->meet_t_ = 0;
          float hz = this->mic.toonhoogte();
          this->hz_ = hz;
          this->n_meet_++;
          if (hz > 0) {
            float c = 1200 * log2f(hz / this->ref_hz_);
            while (c > 600)
              c -= 1200;
            while (c < -600)
              c += 1200;
            this->cent_ = c;
            if (fabsf(c) < 30)
              this->n_raak_++;
          } else {
            this->cent_ = NAN;
          }
        }
        if (this->fase_t_ > 3.3f) {
          int punten = this->n_meet_ ? (int) (100.0f * this->n_raak_ / this->n_meet_ + 0.5f) : 0;
          this->totaal_ += punten;
          this->geluid.mic_modus(false);
          snprintf(b, sizeof(b), "RONDE %d: %d PUNTEN", this->ronde_, punten);
          zet_tekst(this->ui_.groot, b);
          this->toon_fase_ = 3;
          this->fase_t_ = 0;
        }
        break;
      default:  // result
        if (this->fase_t_ > 1.6f) {
          if (this->ronde_ < 5) {
            this->volgende_ronde_();
          } else {
            int r = nvs_lees("rec_toon", 0);
            bool nieuw = this->totaal_ > r;
            if (nieuw)
              nvs_schrijf("rec_toon", this->totaal_);
            snprintf(b, sizeof(b), "TOTAAL %d VAN 500%s", this->totaal_, nieuw ? " · RECORD!" : "");
            zet_tekst(this->ui_.groot, b);
            this->geluid.speel(nieuw ? std::vector<Toon>{{784, 90}, {988, 90}, {1175, 90}, {1568, 220}}
                                     : std::vector<Toon>{{1047, 80}, {784, 160}});
            this->toon_fase_ = 0;
            this->knoppen_();
            return;
          }
        }
        break;
    }
    snprintf(b, sizeof(b), "RONDE %d/5  ·  TOTAAL %d", this->ronde_, this->totaal_);
    this->hud_(b);
    if (this->toon_fase_ == 2 && this->hz_ > 0 && !std::isnan(this->cent_))
      snprintf(b, sizeof(b), "JIJ: %.0f HZ  ·  DOEL %.0f HZ  ·  %+.0f CENT", this->hz_, this->ref_hz_, this->cent_);
    else if (this->toon_fase_ == 2)
      snprintf(b, sizeof(b), "IK HOOR NOG GEEN DUIDELIJKE TOON...  (DOEL %.0f HZ)", this->ref_hz_);
    else
      snprintf(b, sizeof(b), "%s", UITLEG[TOON]);
    zet_tekst(this->ui_.info, b);
  }

  // ---------------------------------------------------------------- KLAPMETER
  void stap_klap_(float dt) {
    float db = this->mic.niveau_db() + 85;  // same (uncalibrated) offset as the M.A.R.S. sound meter
    this->niveau_ = std::max(db, this->niveau_ - dt * 40);  // fast attack, slow fall for the bar
    this->piek_ = std::max(this->piek_, db);
    this->klap_koel_ -= dt;
    if (db - this->vorig_db_ > 18 && db > 70 && this->klap_koel_ <= 0) {
      this->klappen_++;
      this->klap_koel_ = 0.15f;
    }
    this->vorig_db_ = db;
    int r = nvs_lees("rec_klap", 0);
    if ((int) this->piek_ > r && this->piek_ > 60)
      nvs_schrijf("rec_klap", (int) this->piek_);
    this->sig_zet_(db);
    char b[96];
    snprintf(b, sizeof(b), "%.0f DB", std::max(0.0f, db));
    zet_tekst(this->ui_.groot, b);
    snprintf(b, sizeof(b), "PIEK %.0f DB  ·  KLAPPEN %d  ·  RECORD %d DB\n(ONGEKALIBREERD, ZELFDE SCHAAL ALS 4.6)",
             this->piek_, this->klappen_, std::max(r, (int) this->piek_));
    zet_tekst(this->ui_.info, b);
    this->hud_("MICROFOON");
  }

  // ---------------------------------------------------------------- WARMTEPORTRET
  void maak_lut_() {
    for (int i = 0; i < 256; i++) {
      float t = i / 255.0f;
      uint32_t k = 0;
      switch (this->palet_) {
        case 0: {  // iron: black - purple - red - orange - yellow - white
          static const uint32_t S[6] = {0x000000, 0x400070, 0xC0103A, 0xF07010, 0xFFD020, 0xFFFFF0};
          float p = t * 5;
          int a = std::min(4, (int) p);
          k = meng(S[a], S[a + 1], p - a);
          break;
        }
        case 1: {  // rainbow (HSV 240 -> 0)
          float h = (1 - t) * 240 / 60;
          int i6 = (int) h;
          float f = h - i6;
          float r = 0, g = 0, b = 0;
          switch (i6) {
            case 0: r = 1, g = f, b = 0; break;
            case 1: r = 1 - f, g = 1, b = 0; break;
            case 2: r = 0, g = 1, b = f; break;
            default: r = 0, g = 1 - f, b = 1; break;
          }
          if (i6 >= 4)
            r = 0, g = 0, b = 1;
          k = ((uint32_t) (r * 255) << 16) | ((uint32_t) (g * 255) << 8) | (uint32_t) (b * 255);
          break;
        }
        case 2: {  // LCARS posterised
          static const uint32_t S[6] = {0x000000, 0x2A2A50, BL, LI, OR, PE};
          k = S[std::min(5, (int) (t * 6))];
          break;
        }
        case 3:  // night vision
          k = meng(0x001000, 0x60FF60, powf(t, 0.8f));
          if (t > 0.92f)
            k = meng(0x60FF60, 0xE0FFE0, (t - 0.92f) / 0.08f);
          break;
        default:
          k = meng(0x000000, 0xFFFFFF, t);
          break;
      }
      this->lut_[i] = k565(k);
    }
    this->lut_klaar_ = this->palet_;
  }
  void bewaar_() {
    if (this->sd_ == nullptr || !this->sd_->ok()) {
      this->melding_ = "GEEN MICRO-SD";
    } else {
      std::string pad = this->sd_->volgende("KUNST", "BMP");
      this->melding_ = bewaar_bmp(this->ui_.doek, pad) ? "BEWAARD: " + pad.substr(pad.rfind('/') + 1) : "OPSLAAN MISLUKT";
      this->geluid.speel({{1047, 60}, {1568, 100}});
    }
    this->melding_t_ = 4;
  }
  void teken_portret_(Pix &px) {
    if (this->mlx_ == nullptr || !this->mlx_->ready()) {
      px.vul(k565(ZW));
      zet_tekst(this->ui_.groot, this->mlx_ == nullptr ? "GEEN WARMTECAMERA" : "CAMERA START...");
      return;
    }
    zet_tekst(this->ui_.groot, "");
    if (this->lut_klaar_ != this->palet_)
      this->maak_lut_();
    if (!this->bevroren_) {
      float lo = this->mlx_->min_temp(), hi = std::max(lo + 4, this->mlx_->max_temp());
      this->lo_ += (lo - this->lo_) * 0.3f;
      this->hi_ += (hi - this->hi_) * 0.3f;
    }
    const float *t = this->mlx_->temps();
    const int iw = 288, ih = 216, x0 = (px.w - iw) / 2, y0 = 0;
    float k = 255.0f / std::max(1.0f, this->hi_ - this->lo_);
    if (!this->bevroren_ || this->eerste_) {
      this->eerste_ = false;
      px.vul(k565(ZW));
      for (int y = 0; y < ih; y++) {
        float sy = (ih - 1 - y) * 23.0f / (ih - 1);  // flipped like M.A.R.S. 4.4 (camera upside down in the case)
        int r0 = (int) sy, r1 = std::min(23, r0 + 1);
        float fy = sy - r0;
        uint16_t *rij = px.p + (y0 + y) * px.s + x0;
        for (int x = 0; x < iw; x++) {
          float sx = x * 31.0f / (iw - 1);
          int c0 = (int) sx, c1 = std::min(31, c0 + 1);
          float fx = sx - c0;
          float v = (t[r0 * 32 + c0] * (1 - fx) + t[r0 * 32 + c1] * fx) * (1 - fy) +
                    (t[r1 * 32 + c0] * (1 - fx) + t[r1 * 32 + c1] * fx) * fy;
          int i = (int) ((v - this->lo_) * k);
          rij[x] = this->lut_[std::max(0, std::min(255, i))];
        }
      }
      // palette strip on the right
      for (int y = 0; y < ih; y++)
        px.blok(px.w - 12, y0 + y, 8, 1, this->lut_[255 - y * 255 / (ih - 1)]);
    }
    char b[96];
    if (this->melding_t_ > 0) {
      this->melding_t_ -= 0.25f;
      snprintf(b, sizeof(b), "%s", this->melding_.c_str());
    } else {
      snprintf(b, sizeof(b), "%.1f .. %.1f °C  ·  %s%s", this->lo_, this->hi_, PALET_NAAM[this->palet_],
               this->bevroren_ ? "  ·  BEVROREN (TIK = LIVE)" : "  ·  TIK = BEVRIEZEN");
      komma(b);
    }
    zet_tekst(this->ui_.info, b);
    this->hud_(this->bevroren_ ? "BEVROREN" : "LIVE");
  }
  bool eerste_ = true;

  // ---------------------------------------------------------------- drawing
  void teken_() {
    Pix px(this->ui_.doek);
    if (!px.ok())
      return;
    if (this->proef_ == PORTRET) {
      this->teken_portret_(px);
      lv_obj_invalidate(this->ui_.doek);
      return;
    }
    px.vul(k565(ZW));
    if (this->proef_ == DRAAI) {
      float cx = 120, cy = 95, r = 82;
      px.ring(cx, cy, r, 3, k565(DONKER));
      for (int i = 0; i < 12; i++) {
        float a = i * PI_F / 6;
        px.lijn(cx + cosf(a) * (r - 12), cy - sinf(a) * (r - 12), cx + cosf(a) * (r - 2), cy - sinf(a) * (r - 2),
                1.2f, k565(i % 3 == 0 ? LI : GRIJS));
      }
      float a = this->hoek_ * PI_F / 180 + PI_F / 2;
      px.lijn(cx, cy, cx + cosf(a) * (r - 16), cy - sinf(a) * (r - 16), 3, k565(PE));
      px.schijf(cx, cy, 9, k565(BL));
    }
    if (this->proef_ == TOON) {
      // tuner arc -100..+100 cent, green zone ±30
      float cx = px.w / 2.0f, cy = 190, r = 110;
      px.boog(cx, cy, r, 14, PI_F * 0.15f, PI_F * 0.85f, k565(DONKER));
      float z = 30.0f / 100 * PI_F * 0.35f;
      px.boog(cx, cy, r, 14, PI_F / 2 - z, PI_F / 2 + z, k565(GR));
      if (this->toon_fase_ == 2 && !std::isnan(this->cent_)) {
        float c = std::max(-100.0f, std::min(100.0f, this->cent_));
        float a = PI_F / 2 - c / 100 * PI_F * 0.35f;
        px.lijn(cx, cy, cx + cosf(a) * (r + 6), cy - sinf(a) * (r + 6), 3, k565(fabsf(c) < 30 ? GR : OR));
      }
      px.schijf(cx, cy, 10, k565(LI));
      // round dots
      for (int i = 0; i < 5; i++)
        px.schijf(cx - 60 + i * 30, 207, 6, k565(i < this->ronde_ ? PE : DONKER));
      lv_obj_invalidate(this->ui_.doek);
      return;
    }
    // signal graph in the lower part (draai, slinger, klap)
    int y0 = this->proef_ == DRAAI ? 60 : 70, gh = px.h - y0 - 6, x0 = this->proef_ == DRAAI ? 220 : 0;
    int gw = px.w - x0;
    px.blok(x0, y0, gw, gh, k565(PANEEL));
    float lo = -1, hi = 1;
    if (this->proef_ == KLAP) {
      lo = 20;
      hi = 120;
    } else {
      float m = 10;
      for (float v : this->sig_)
        m = std::max(m, fabsf(v));
      lo = -m;
      hi = m;
      px.blok(x0, y0 + gh / 2, gw, 1, k565(DONKER));
    }
    int vx = -1, vy = 0;
    for (int i = 0; i < SIG; i++) {
      float v = this->sig_[(this->sig_i_ + i) % SIG];
      int x = x0 + i * (gw - 1) / (SIG - 1);
      int y = y0 + gh - 1 - (int) (std::max(0.0f, std::min(1.0f, (v - lo) / (hi - lo))) * (gh - 1));
      if (vx >= 0)
        px.lijn(vx, vy, x, y, 0.8f, k565(this->proef_ == KLAP ? GE : BL));
      vx = x;
      vy = y;
    }
    if (this->proef_ == KLAP) {
      int py = y0 + gh - 1 - (int) (std::max(0.0f, std::min(1.0f, (this->piek_ - lo) / (hi - lo))) * (gh - 1));
      px.blok(x0, py, gw, 2, k565(RD));
    }
    lv_obj_invalidate(this->ui_.doek);
  }
};

inline Lab &l() {
  static Lab l;
  return l;
}

}  // namespace lab
