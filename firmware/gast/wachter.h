#pragma once
// M.A.R.S. 14 - GAST 3: WACHTER (guard). Lay M.A.R.S. down, arm it, leave the room.
//   LASER     the laser beam as a trip wire across a doorway: ALARM, or TELLER (counts passages)
//   BEWEGING  someone moves M.A.R.S. (on your bag / laptop)
//   WARMTE    a warm body enters the view of the thermal camera
// After arming: 10 s to walk away, then the baselines are learned. Every event goes into a list and into
// /sd/MARS14/WACHTER.CSV with date and time. Sound: STIL / PIEP / SIRENE (siren until the PIN is entered).
// Disarm with the 4-digit PIN (default 1414, change it in the menu). Settings in NVS "mars_wachter".

#include "gast.h"

#include <deque>
#include <sys/stat.h>

#include "esphome/components/light/light_state.h"
#include "esphome/components/mars_sd/mars_sd.h"
#include "esphome/components/mlx90640/mlx90640.h"
#include "esphome/components/time/real_time_clock.h"
#include "esphome/components/vl53l1x/vl53l1x.h"

namespace wachter {
using namespace lcars;

inline int nvs_lees(const char *k, int d) { return lcars::nvs_lees("mars_wachter", k, d); }
inline void nvs_schrijf(const char *k, int v) { lcars::nvs_schrijf("mars_wachter", k, v); }

enum Toestand : uint8_t { UIT = 0, AFTELLEN, LEREN, ACTIEF };
enum Soort : uint8_t { S_LASER = 0, S_BEWEGING, S_WARMTE, S_DOORGANG };
inline const char *const SOORT_NAAM[4] = {"LASERSTRAAL", "BEWEGING", "WARMTE", "DOORGANG"};
constexpr int GRAF = 132;  // samples per graph

struct Ui {
  lv_obj_t *m_laser = nullptr, *m_bew = nullptr, *m_warmte = nullptr, *m_geluid = nullptr, *m_info = nullptr;
  lv_obj_t *a_doek = nullptr, *a_titel = nullptr, *a_status = nullptr, *a_rij[3] = {}, *a_waarde[3] = {};
  lv_obj_t *log[10] = {}, *log_info = nullptr;
  lv_obj_t *pin_ov = nullptr, *pin_titel = nullptr, *pin_code = nullptr;
};

struct Gebeurtenis {
  std::string tijd;
  Soort soort;
  std::string waarde;
};

class Wachter {
 public:
  Geluid &geluid = lcars::geluid();  // shared by all modes; PIEP/SIRENE sound even when the beeps are muted

  void koppel(const Ui &u, esphome::time::RealTimeClock *rtc, esphome::vl53l1x::VL53L1XComponent *laser,
              esphome::mlx90640::MLX90640Component *mlx, esphome::light::LightState *licht,
              esphome::mars_sd::MarsSd *sd, esphome::speaker::Speaker *spk, esphome::output::BinaryOutput *pa) {
    this->ui_ = u;
    this->rtc_ = rtc;
    this->laser_ = laser;
    this->mlx_ = mlx;
    this->licht_ = licht;
    this->sd_ = sd;
    this->geluid.koppel(spk, pa);
    this->m_laser_ = nvs_lees("laser", 1);
    this->m_bew_ = nvs_lees("bew", 1) != 0;
    this->m_warmte_ = nvs_lees("warmte", 0) != 0;
    this->m_geluid_ = nvs_lees("geluid", 1);
    this->pin_ = nvs_lees("pin", 1414);
    this->menu_labels_();
  }
  bool actief() const { return this->toestand_ != UIT; }
  bool gebruikt_laser() const { return this->toestand_ != UIT && this->m_laser_ > 0; }
  bool gebruikt_warmte() const { return this->toestand_ != UIT && this->m_warmte_; }

  // ---- menu ----
  void wissel_laser() {
    this->m_laser_ = (this->m_laser_ + 1) % 3;
    nvs_schrijf("laser", this->m_laser_);
    this->menu_labels_();
  }
  void wissel_bew() {
    this->m_bew_ = !this->m_bew_;
    nvs_schrijf("bew", this->m_bew_);
    this->menu_labels_();
  }
  void wissel_warmte() {
    this->m_warmte_ = !this->m_warmte_;
    nvs_schrijf("warmte", this->m_warmte_);
    this->menu_labels_();
  }
  void wissel_geluid() {
    this->m_geluid_ = (this->m_geluid_ + 1) % 3;
    nvs_schrijf("geluid", this->m_geluid_);
    this->menu_labels_();
    if (this->m_geluid_ > 0)
      this->geluid.speel({{1320, 50}});
  }
  // returns false when nothing is switched on
  bool inschakelen() {
    if (this->m_laser_ == 0 && !this->m_bew_ && !this->m_warmte_) {
      zet_tekst(this->ui_.m_info, "KIES EERST WAT IK MOET BEWAKEN.");
      this->geluid.speel({{330, 150}});
      return false;
    }
    this->toestand_ = AFTELLEN;
    this->t_ = 0;
    this->n_gebeurtenis_ = 0;
    this->doorgangen_ = 0;
    this->sirene_ = false;
    this->wakker_tot_ = esphome::millis() + 20000;
    for (int i = 0; i < 3; i++) {
      this->graf_i_[i] = 0;
      for (int j = 0; j < GRAF; j++)
        this->graf_[i][j] = 0;
    }
    this->geluid.speel({{988, 60}});
    this->log_("INGESCHAKELD", "");
    return true;
  }
  // ---- PIN pad ----
  void pin_open(bool wijzigen) {
    this->pin_modus_ = wijzigen ? 1 : 0;
    this->invoer_.clear();
    zet_tekst(this->ui_.pin_titel, wijzigen ? "NIEUWE PIN (4 CIJFERS)" : "PIN OM UIT TE SCHAKELEN");
    this->pin_toon_();
    zichtbaar(this->ui_.pin_ov, true);
    this->wakker_tot_ = esphome::millis() + 30000;
  }
  void pin_dicht() { zichtbaar(this->ui_.pin_ov, false); }
  // returns true when the guard was switched off (caller shows the menu)
  bool pin_toets(int c) {  // 0..9, -1 = back, -2 = OK
    this->wakker_tot_ = esphome::millis() + 30000;
    if (c >= 0 && this->invoer_.size() < 4) {
      this->invoer_ += (char) ('0' + c);
      this->geluid.speel({{1400, 20}}, true);
    } else if (c == -1 && !this->invoer_.empty()) {
      this->invoer_.pop_back();
    } else if (c == -2) {
      if (this->invoer_.size() != 4) {
        this->geluid.speel({{330, 120}}, true);
        return false;
      }
      int v = atoi(this->invoer_.c_str());
      if (this->pin_modus_ == 1) {  // new PIN, step 1
        this->pin_nieuw_ = v;
        this->pin_modus_ = 2;
        this->invoer_.clear();
        zet_tekst(this->ui_.pin_titel, "NOG EEN KEER TER CONTROLE");
      } else if (this->pin_modus_ == 2) {
        if (v == this->pin_nieuw_) {
          this->pin_ = v;
          nvs_schrijf("pin", v);
          zet_tekst(this->ui_.m_info, "NIEUWE PIN OPGESLAGEN.");
          this->geluid.speel({{1047, 60}, {1568, 100}}, true);
        } else {
          zet_tekst(this->ui_.m_info, "DE TWEE PINS VERSCHILDEN: NIETS GEWIJZIGD.");
          this->geluid.speel({{330, 150}}, true);
        }
        this->pin_dicht();
        return false;
      } else if (v == this->pin_) {
        this->uitschakelen_();
        this->pin_dicht();
        return true;
      } else {
        this->invoer_.clear();
        zet_tekst(this->ui_.pin_titel, "ONJUISTE PIN");
        this->geluid.speel({{220, 250}}, true);
        this->log_("ONJUISTE PIN", "");
      }
    }
    this->pin_toon_();
    return false;
  }
  void log_toon() {
    char b[96];
    int n = (int) this->log_lijst_.size();
    for (int i = 0; i < 10; i++) {
      if (i < n) {
        const Gebeurtenis &g = this->log_lijst_[n - 1 - i];
        snprintf(b, sizeof(b), "%s   %s   %s", g.tijd.c_str(), g.soort == 255 ? "" : this->soort_tekst_(g.soort),
                 g.waarde.c_str());
        zet_tekst(this->ui_.log[i], b);
      } else {
        zet_tekst(this->ui_.log[i], i == 0 ? "NOG GEEN GEBEURTENISSEN" : "");
      }
    }
    zet_tekst(this->ui_.log_info, this->sd_ != nullptr && this->sd_->ok()
                                      ? "ALLES STAAT OOK IN /MARS14/WACHTER.CSV OP DE MICRO-SD"
                                      : "GEEN MICRO-SD: ALLEEN DEZE LIJST (WEG NA UITZETTEN)");
  }

  // every 50 ms
  void stap(float ax, float ay, float az, float gx, float gy, float gz) {
    uint32_t nu = esphome::millis();
    float dt = std::min(0.2f, (nu - this->t_vorig_) / 1000.0f);
    this->t_vorig_ = nu;
    if (lv_display_get_inactive_time(nullptr) < 400)
      this->wakker_tot_ = std::max(this->wakker_tot_, nu + 20000);
    this->licht_stap_(nu);
    if (this->toestand_ == UIT)
      return;
    this->t_ += dt;
    // sensor values
    float bew = NAN;
    if (!std::isnan(ax) && !std::isnan(ay) && !std::isnan(az)) {
      if (this->toestand_ != ACTIEF) {
        this->b_ax_ = ax;
        this->b_ay_ = ay;
        this->b_az_ = az;
      }
      bew = sqrtf((ax - this->b_ax_) * (ax - this->b_ax_) + (ay - this->b_ay_) * (ay - this->b_ay_) +
                  (az - this->b_az_) * (az - this->b_az_));
      float g = sqrtf(gx * gx + gy * gy + gz * gz);
      if (!std::isnan(g) && g > 10)
        bew = std::max(bew, 0.07f);  // turning counts too
    }
    float afstand = NAN;
    if (this->laser_ != nullptr && this->laser_->ready() && this->laser_->valid())
      afstand = this->laser_->distance_mm();

    switch (this->toestand_) {
      case AFTELLEN: {
        int rest = 10 - (int) this->t_;
        if (rest != this->tel_ && rest > 0) {
          this->tel_ = rest;
          if (this->m_geluid_ > 0)
            this->geluid.speel({{rest <= 3 ? 1320.0f : 880.0f, 50}}, true);
        }
        if (this->t_ >= 10) {
          this->toestand_ = LEREN;
          this->t_ = 0;
          this->l_som_ = 0;
          this->l_n_ = 0;
          this->l_geldig_ = 0;
          this->w_basis_ok_ = false;
        }
        break;
      }
      case LEREN:
        if (!std::isnan(afstand)) {
          this->l_som_ += afstand;
          this->l_geldig_++;
        }
        this->l_n_++;
        if (this->m_warmte_)
          this->warmte_leer_();
        if (this->t_ >= 3) {
          this->basis_mm_ = this->l_geldig_ > this->l_n_ / 2 ? this->l_som_ / this->l_geldig_ : 4000;
          this->toestand_ = ACTIEF;
          this->t_ = 0;
          this->geluid.speel({{1047, 60}, {1568, 90}}, this->m_geluid_ > 0);
          this->log_("BEWAKING ACTIEF", "");
        }
        break;
      case ACTIEF:
        this->bewaak_(dt, afstand, bew);
        break;
      default:
        break;
    }
    // graphs
    this->graf_zet_(0, std::isnan(afstand) ? this->basis_mm_ : afstand);
    this->graf_zet_(1, std::isnan(bew) ? 0 : bew);
    this->graf_zet_(2, (float) this->warm_px_);
    // siren
    if (this->sirene_) {
      this->sir_t_ -= dt;
      if (this->sir_t_ <= 0) {
        this->geluid.speel({{740, 180}, {988, 180}, {740, 180}, {988, 180}}, true);
        this->sir_t_ = 0.72f;
      }
    }
    this->teken_t_ -= dt;
    if (this->teken_t_ <= 0) {
      this->teken_t_ = 0.2f;
      this->teken_();
    }
  }

 protected:
  Ui ui_;
  esphome::time::RealTimeClock *rtc_ = nullptr;
  esphome::vl53l1x::VL53L1XComponent *laser_ = nullptr;
  esphome::mlx90640::MLX90640Component *mlx_ = nullptr;
  esphome::light::LightState *licht_ = nullptr;
  esphome::mars_sd::MarsSd *sd_ = nullptr;
  Toestand toestand_ = UIT;
  int m_laser_ = 1, m_geluid_ = 1, pin_ = 1414, pin_modus_ = 0, pin_nieuw_ = 0, tel_ = 0;
  bool m_bew_ = true, m_warmte_ = false, sirene_ = false;
  std::string invoer_;
  uint32_t t_vorig_ = 0, wakker_tot_ = 20000;
  float t_ = 0, teken_t_ = 0, sir_t_ = 0, laatste_helder_ = -1;
  // baselines
  float b_ax_ = 0, b_ay_ = 0, b_az_ = 1, basis_mm_ = 4000, l_som_ = 0;
  int l_n_ = 0, l_geldig_ = 0;
  float *w_basis_ = nullptr;
  bool w_basis_ok_ = false;
  int warm_px_ = 0;
  uint32_t w_laatst_ms_ = 0;
  // detection state
  bool onderbroken_ = false;
  int laser_teller_ = 0;
  float vrij_t_ = 0, koel_[3] = {0, 0, 0}, bew_t_ = 0;
  int doorgangen_ = 0, n_gebeurtenis_ = 0;
  float graf_[3][GRAF] = {};
  int graf_i_[3] = {0, 0, 0};
  std::deque<Gebeurtenis> log_lijst_;
  std::string laatste_;

  const char *soort_tekst_(int s) const { return s >= 0 && s < 4 ? SOORT_NAAM[s] : ""; }

  void menu_labels_() {
    static const char *const LS[3] = {"LASERSTRAAL: UIT", "LASERSTRAAL: ALARM", "LASERSTRAAL: TELLER"};
    static const char *const GS[3] = {"GELUID: STIL", "GELUID: PIEP", "GELUID: SIRENE"};
    zet_tekst(this->ui_.m_laser, LS[this->m_laser_]);
    zet_tekst(this->ui_.m_bew, this->m_bew_ ? "BEWEGING: AAN" : "BEWEGING: UIT");
    zet_tekst(this->ui_.m_warmte, this->m_warmte_ ? "WARMTE: AAN" : "WARMTE: UIT");
    zet_tekst(this->ui_.m_geluid, GS[this->m_geluid_]);
  }
  void pin_toon_() {
    std::string s;
    for (size_t i = 0; i < 4; i++)
      s += i < this->invoer_.size() ? "* " : "_ ";
    zet_tekst(this->ui_.pin_code, s);
  }
  void uitschakelen_() {
    this->toestand_ = UIT;
    this->sirene_ = false;
    this->zet_licht_(mars_helder());
    this->laatste_helder_ = -1;
    this->geluid.speel({{1568, 60}, {1047, 90}}, true);
    char b[48];
    snprintf(b, sizeof(b), "%d GEBEURTENISSEN, %d DOORGANGEN", this->n_gebeurtenis_, this->doorgangen_);
    this->log_("UITGESCHAKELD", b);
    snprintf(b, sizeof(b), "UITGESCHAKELD: %d GEBEURTENISSEN, %d DOORGANGEN", this->n_gebeurtenis_,
             this->doorgangen_);
    zet_tekst(this->ui_.m_info, b);
  }
  void licht_stap_(uint32_t nu) {
    if (this->toestand_ == UIT)
      return;  // only an armed guard owns the backlight (the mode menus set it otherwise)
    float b = mars_helder();
    if (this->toestand_ == ACTIEF && nu > this->wakker_tot_ && !this->sirene_)
      b = 0.03f;  // armed and nobody looking: nearly dark (saves the battery, does not give itself away)
    this->zet_licht_(b);
  }
  void zet_licht_(float b) {
    if (fabsf(b - this->laatste_helder_) < 0.001f || this->licht_ == nullptr)
      return;
    this->laatste_helder_ = b;
    auto c = this->licht_->make_call();
    c.set_state(true);
    c.set_brightness(b);
    c.set_transition_length(0);
    c.perform();
  }
  std::string tijd_() const {
    if (this->rtc_ == nullptr)
      return "--:--:--";
    esphome::ESPTime n = this->rtc_->now();
    if (!n.is_valid() || n.year < 2025)
      return "--:--:--";
    char b[24];
    snprintf(b, sizeof(b), "%02d:%02d:%02d", n.hour, n.minute, n.second);
    return b;
  }
  void log_(const char *wat, const std::string &waarde) {
    Gebeurtenis g{this->tijd_(), (Soort) 255, std::string(wat) + (waarde.empty() ? "" : "  ·  " + waarde)};
    this->bewaar_(g, wat);
  }
  void gebeurtenis_(Soort s, const std::string &waarde) {
    Gebeurtenis g{this->tijd_(), s, waarde};
    this->bewaar_(g, SOORT_NAAM[s]);
    this->laatste_ = g.tijd + "  " + SOORT_NAAM[s];
    if (s == S_DOORGANG) {
      this->doorgangen_++;
      if (this->m_geluid_ > 0)
        this->geluid.speel({{1568, 40}}, true);
      return;
    }
    this->n_gebeurtenis_++;
    this->wakker_tot_ = esphome::millis() + 30000;
    if (this->m_geluid_ == 1)
      this->geluid.speel({{1760, 120}, {0, 60}, {1760, 120}, {0, 60}, {1760, 120}}, true);
    else if (this->m_geluid_ == 2)
      this->sirene_ = true;
  }
  void bewaar_(const Gebeurtenis &g, const char *soort) {
    this->log_lijst_.push_back(g);
    while (this->log_lijst_.size() > 50)
      this->log_lijst_.pop_front();
    if (this->sd_ == nullptr || !this->sd_->ok())
      return;
    std::string pad = this->sd_->map() + "/WACHTER.CSV";
    struct stat st;
    bool nieuw = stat(pad.c_str(), &st) != 0;
    FILE *f = fopen(pad.c_str(), "a");
    if (f == nullptr)
      return;
    if (nieuw)
      fprintf(f, "datum,tijd,gebeurtenis,waarde\n");
    char d[16] = "--";
    if (this->rtc_ != nullptr) {
      esphome::ESPTime n = this->rtc_->now();
      if (n.is_valid())
        snprintf(d, sizeof(d), "%04d-%02d-%02d", n.year, n.month, n.day_of_month);
    }
    fprintf(f, "%s,%s,%s,%s\n", d, g.tijd.c_str(), soort, g.waarde.c_str());
    fclose(f);
  }
  void warmte_leer_() {
    if (this->mlx_ == nullptr || !this->mlx_->ready())
      return;
    if (this->w_basis_ == nullptr)
      this->w_basis_ = (float *) heap_caps_malloc(768 * sizeof(float), MALLOC_CAP_SPIRAM);
    if (this->w_basis_ == nullptr)
      return;
    const float *t = this->mlx_->temps();
    for (int i = 0; i < 768; i++)
      this->w_basis_[i] = this->w_basis_ok_ ? 0.8f * this->w_basis_[i] + 0.2f * t[i] : t[i];
    this->w_basis_ok_ = true;
  }
  void bewaak_(float dt, float afstand, float bew) {
    for (float &k : this->koel_)
      k = std::max(0.0f, k - dt);
    char b[48];
    // ---- laser trip wire ----
    if (this->m_laser_ > 0) {
      bool kort = !std::isnan(afstand) && afstand < this->basis_mm_ * 0.85f && this->basis_mm_ - afstand > 80;
      if (kort) {
        this->laser_teller_++;
        this->vrij_t_ = 0;
        if (!this->onderbroken_ && this->laser_teller_ >= 2) {
          this->onderbroken_ = true;
          snprintf(b, sizeof(b), "%.0f MM (VRIJ %.0f)", afstand, this->basis_mm_);
          if (this->m_laser_ == 2)
            this->gebeurtenis_(S_DOORGANG, b);
          else if (this->koel_[0] <= 0) {
            this->gebeurtenis_(S_LASER, b);
            this->koel_[0] = 5;
          }
        }
      } else {
        this->laser_teller_ = 0;
        this->vrij_t_ += dt;
        if (this->vrij_t_ > 0.3f)
          this->onderbroken_ = false;
      }
    }
    // ---- movement ----
    if (this->m_bew_ && !std::isnan(bew)) {
      this->bew_t_ = bew > 0.06f ? this->bew_t_ + dt : 0;
      if (this->bew_t_ >= 0.08f && this->koel_[1] <= 0) {
        snprintf(b, sizeof(b), "%.2f G", bew);
        komma(b);
        this->gebeurtenis_(S_BEWEGING, b);
        this->koel_[1] = 5;
      }
    }
    // ---- heat (one full camera image ~ every 0,5 s) ----
    if (this->m_warmte_ && this->mlx_ != nullptr && this->mlx_->ready() && this->w_basis_ok_ &&
        esphome::millis() - this->w_laatst_ms_ > 500) {
      this->w_laatst_ms_ = esphome::millis();
      const float *t = this->mlx_->temps();
      int n = 0;
      float maxd = 0;
      for (int i = 0; i < 768; i++) {
        float d = t[i] - this->w_basis_[i];
        if (d > 2.5f)
          n++;
        else
          this->w_basis_[i] = 0.97f * this->w_basis_[i] + 0.03f * t[i];  // follow slow room changes
        maxd = std::max(maxd, d);
      }
      this->warm_px_ = n;
      if (n >= 6 && this->koel_[2] <= 0) {
        snprintf(b, sizeof(b), "%d PIXELS, +%.1f °C", n, maxd);
        komma(b);
        this->gebeurtenis_(S_WARMTE, b);
        this->koel_[2] = 8;
      }
    }
  }
  void graf_zet_(int i, float v) {
    this->graf_[i][this->graf_i_[i]] = v;
    this->graf_i_[i] = (this->graf_i_[i] + 1) % GRAF;
  }

  void teken_() {
    char b[96];
    const char *titel = "WACHTER";
    uint32_t tk = LI;
    if (this->toestand_ == AFTELLEN) {
      snprintf(b, sizeof(b), "VERLAAT DE RUIMTE: NOG %d S", std::max(1, 10 - (int) this->t_));
      titel = "AFTELLEN";
    } else if (this->toestand_ == LEREN) {
      snprintf(b, sizeof(b), "IK LEER DE RUSTSITUATIE...");
      titel = "LEREN";
    } else if (this->sirene_ || (this->n_gebeurtenis_ > 0 && this->toestand_ == ACTIEF)) {
      snprintf(b, sizeof(b), "%d GEBEURTENIS%s  ·  LAATSTE %s", this->n_gebeurtenis_,
               this->n_gebeurtenis_ == 1 ? "" : "SEN", this->laatste_.c_str());
      titel = "ALARM";
      tk = RD;
    } else {
      snprintf(b, sizeof(b), "ALLES RUSTIG SINDS %s", this->log_lijst_.empty() ? "" : this->log_lijst_.back().tijd.c_str());
      titel = "BEWAKING ACTIEF";
      tk = GR;
    }
    if (this->m_laser_ == 2) {
      size_t l = strlen(b);
      snprintf(b + l, sizeof(b) - l, "  ·  DOORGANGEN: %d", this->doorgangen_);
    }
    zet_tekst(this->ui_.a_status, b);
    zet_tekst(this->ui_.a_titel, titel);
    zet_tekstkleur(this->ui_.a_titel, tk);

    Pix px(this->ui_.a_doek);
    if (!px.ok())
      return;
    px.vul(k565(ZW));
    const bool aan[3] = {this->m_laser_ > 0, this->m_bew_, this->m_warmte_};
    const char *const naam[3] = {"LASER", "BEWEGING", "WARMTE"};
    const uint32_t kl[3] = {BL, PE, RD};
    float schaal[3] = {std::max(500.0f, this->basis_mm_ * 1.2f), 0.25f, 30.0f};
    float drempel[3] = {this->basis_mm_ * 0.85f, 0.06f, 6.0f};
    for (int r = 0; r < 3; r++) {
      int y0 = r * 64, gh = 56, x0 = 92, gw = px.w - x0 - 4;
      px.pil(0, y0, 86, gh, 14, k565(aan[r] ? kl[r] : DONKER));
      zet_tekst(this->ui_.a_rij[r], naam[r]);
      px.blok(x0, y0, gw, gh, k565(PANEEL));
      if (!aan[r]) {
        zet_tekst(this->ui_.a_waarde[r], "UIT");
        continue;
      }
      int yd = y0 + gh - 1 - (int) (std::min(1.0f, drempel[r] / schaal[r]) * (gh - 1));
      for (int x = x0; x < x0 + gw; x += 6)
        px.blok(x, yd, 3, 1, k565(RD));
      int vx = -1, vy = 0;
      for (int i = 0; i < GRAF; i++) {
        float v = this->graf_[r][(this->graf_i_[r] + i) % GRAF];
        int x = x0 + i * (gw - 1) / (GRAF - 1);
        int y = y0 + gh - 1 - (int) (std::max(0.0f, std::min(1.0f, v / schaal[r])) * (gh - 1));
        if (vx >= 0)
          px.lijn(vx, vy, x, y, 0.5f, k565(kl[r]));
        vx = x;
        vy = y;
      }
      float v = this->graf_[r][(this->graf_i_[r] + GRAF - 1) % GRAF];
      if (r == 0)
        snprintf(b, sizeof(b), "%.0f MM", v);
      else if (r == 1)
        snprintf(b, sizeof(b), "%.2f G", v);
      else
        snprintf(b, sizeof(b), "%.0f WARM", v);
      komma(b);
      zet_tekst(this->ui_.a_waarde[r], b);
    }
    lv_obj_invalidate(this->ui_.a_doek);
  }
};

inline Wachter &w() {
  static Wachter x;
  return x;
}

}  // namespace wachter
