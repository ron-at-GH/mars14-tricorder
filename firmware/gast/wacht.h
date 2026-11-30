#pragma once
// M.A.R.S. 14 - GAST 2: WACHTPOST (desk / bedside clock).
//   KLOK      big LCARS clock (RTC), date, moon phase; inside climate (SHT45), CO2 (SCD40), air pressure +
//             own weather outlook from the 3-hour pressure trend (DPS310), sunrise/sunset for Geleen
//   TIMER     cube timer: lay M.A.R.S. on its left side = 5 min, right side = 10 min, upside down = 25 min,
//             upright again = pause; or set it with the buttons
//   WEKKER    alarm time, every day or weekdays; shake = snooze 5 min, STOP button
//   WEER      pressure + CO2 graphs (6/12/24 h), history on the micro-SD (/sd/MARS14/WACHT.CSV) so it
//             survives a trip back to M.A.R.S.
//   INSTEL    brightness, night mode (23-7: dim red, face down = screen off), hourly chime, sound
// Settings in the own NVS namespace "mars_wacht". Helpers: gast.h.

#include "gast.h"

#include <ctime>
#include <sys/stat.h>

#include "esphome/components/light/light_state.h"
#include "esphome/components/mars_sd/mars_sd.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/time/real_time_clock.h"

namespace wacht {
using namespace lcars;

inline int nvs_lees(const char *k, int d) { return lcars::nvs_lees("mars_wacht", k, d); }
inline void nvs_schrijf(const char *k, int v) { lcars::nvs_schrijf("mars_wacht", k, v); }

constexpr float LAT = 50.97f, LON = 5.83f;  // Geleen
constexpr int N_MONSTER = 288;              // 24 h of 5-minute samples

struct Ui {
  lv_obj_t *klok = nullptr, *timer = nullptr, *wekker = nullptr, *weer = nullptr;
  lv_obj_t *datum = nullptr, *tA = nullptr, *tB = nullptr, *tC = nullptr, *tD = nullptr, *kB = nullptr, *kC = nullptr;
  lv_obj_t *t_start = nullptr, *t_kubus = nullptr, *t_info = nullptr;
  lv_obj_t *w_aan = nullptr, *w_dagen = nullptr, *w_info = nullptr;
  lv_obj_t *weer_tekst = nullptr, *weer_tekst2 = nullptr, *weer_bereik = nullptr, *weer_schaal[4] = {};
  lv_obj_t *i_helder = nullptr, *i_nacht = nullptr, *i_uur = nullptr, *i_geluid = nullptr;
  lv_obj_t *al_ov = nullptr, *al_titel = nullptr, *al_tekst = nullptr;
  lv_obj_t *sec_balk = nullptr;  // seconds bar on the clock: an LVGL bar (small redraw, smooth at 20 Hz)
};

struct Monster {
  uint32_t t = 0;  // epoch
  float p = NAN, co2 = NAN, temp = NAN, rv = NAN;
};

class Post {
 public:
  Geluid &geluid = lcars::geluid();  // shared by all modes

  void koppel(const Ui &u, esphome::time::RealTimeClock *rtc, esphome::sensor::Sensor *temp,
              esphome::sensor::Sensor *rv, esphome::sensor::Sensor *co2, esphome::sensor::Sensor *druk,
              esphome::light::LightState *licht, esphome::mars_sd::MarsSd *sd, esphome::speaker::Speaker *spk,
              esphome::output::BinaryOutput *pa) {
    this->ui_ = u;
    this->rtc_ = rtc;
    this->temp_ = temp;
    this->rv_ = rv;
    this->co2_ = co2;
    this->druk_ = druk;
    this->licht_ = licht;
    this->sd_ = sd;
    this->geluid.koppel(spk, pa);
    this->w_uur_ = nvs_lees("w_uur", 7);
    this->w_min_ = nvs_lees("w_min", 0);
    this->w_aan_ = nvs_lees("w_aan", 0) != 0;
    this->w_werkdag_ = nvs_lees("w_werk", 0) != 0;
    this->helder_ = nvs_lees("helder5", 0);  // 0 = as in M.A.R.S. (new key: the old one meant 75 %)
    this->nacht_ = nvs_lees("nacht", 1) != 0;
    this->uurslag_ = nvs_lees("uur", 0) != 0;
    this->t_duur_ = nvs_lees("t_duur", 300);
    this->kubus_ = nvs_lees("kubus", 1) != 0;
    this->t_rest_ = this->t_duur_;
    this->laad_geschiedenis_ = true;
    this->labels_();
  }

  // ---- pages ----
  // p = -1: another mode is on screen (WACHTPOST then only keeps time, alarm, timer and samples)
  void pagina(int p) {
    this->pagina_ = p;
    this->wakker_tot_ = esphome::millis() + 30000;
    this->teken_nu_ = true;
    this->laatste_helder_ = -1;  // take over the backlight again
    this->labels_();
  }

  // ---- buttons ----
  void timer_start() {
    if (this->t_loopt_) {
      this->t_loopt_ = false;
    } else {
      if (this->t_rest_ <= 0)
        this->t_rest_ = this->t_duur_;
      this->t_loopt_ = true;
      this->geluid.speel({{1320, 60}});
    }
    this->labels_();
  }
  void timer_plus(int s) {
    this->t_duur_ = std::max(60, std::min(180 * 60, this->t_duur_ + s));
    if (!this->t_loopt_)
      this->t_rest_ = this->t_duur_;
    else
      this->t_rest_ = std::max(1.0f, this->t_rest_ + s);
    nvs_schrijf("t_duur", this->t_duur_);
    this->geluid.speel({{1500, 25}});
    this->teken_nu_ = true;
  }
  void timer_kubus() {
    this->kubus_ = !this->kubus_;
    nvs_schrijf("kubus", this->kubus_);
    this->labels_();
  }
  void wekker_aan() {
    this->w_aan_ = !this->w_aan_;
    nvs_schrijf("w_aan", this->w_aan_);
    this->geluid.speel({{this->w_aan_ ? 1568.0f : 784.0f, 60}});
    this->labels_();
    this->teken_nu_ = true;
  }
  void wekker_dagen() {
    this->w_werkdag_ = !this->w_werkdag_;
    nvs_schrijf("w_werk", this->w_werkdag_);
    this->labels_();
  }
  void wekker_test() { this->bel_(false, 4); }
  void wekker_tik(int x, int y) {  // tap above/below the digits: + / -
    bool plus = y < 92;
    if (x < 198) {
      this->w_uur_ = (this->w_uur_ + (plus ? 1 : 23)) % 24;
    } else if (x < 288) {
      this->w_min_ = (this->w_min_ + (plus ? 10 : 50)) % 60;
    } else {
      this->w_min_ = (this->w_min_ + (plus ? 1 : 59)) % 60;
    }
    nvs_schrijf("w_uur", this->w_uur_);
    nvs_schrijf("w_min", this->w_min_);
    this->geluid.speel({{plus ? 1500.0f : 1100.0f, 25}});
    this->teken_nu_ = true;
    this->labels_();
  }
  void weer_bereik() {
    this->bereik_ = this->bereik_ == 6 ? 12 : (this->bereik_ == 12 ? 24 : 6);
    this->teken_nu_ = true;
    this->labels_();
  }
  void instel_helder() {
    this->helder_ = (this->helder_ + 1) % 5;
    nvs_schrijf("helder5", this->helder_);
    this->labels_();
  }
  void instel_nacht() {
    this->nacht_ = !this->nacht_;
    nvs_schrijf("nacht", this->nacht_);
    this->labels_();
  }
  void instel_uur() {
    this->uurslag_ = !this->uurslag_;
    nvs_schrijf("uur", this->uurslag_);
    this->labels_();
  }
  void instel_geluid() {
    lcars::wissel_geluid();
    this->labels_();
  }
  void alarm_stop() {
    if (!this->belt_)
      return;
    this->belt_ = false;
    this->sluimer_ = 0;
    this->geluid.altijd_ = false;
    this->geluid.zet(this->geluid.aan());
    zichtbaar(this->ui_.al_ov, false);
  }

  // every 50 ms
  void stap(float ax, float ay, float az) {
    uint32_t nu_ms = esphome::millis();
    float dt = std::min(0.2f, (nu_ms - this->t_vorig_) / 1000.0f);
    this->t_vorig_ = nu_ms;
    bool geschud = this->hd_.stap(ax, ay, az, dt);
    // picked up / moved / touched = awake for 30 s
    if (fabsf(this->hd_.a - 1) > 0.12f || lv_display_get_inactive_time(nullptr) < 500)
      this->wakker_tot_ = nu_ms + 30000;

    esphome::ESPTime nu = this->rtc_->now();
    bool tijd_ok = nu.is_valid() && nu.year >= 2025;
    if (this->laad_geschiedenis_ && tijd_ok) {
      this->laad_geschiedenis_ = false;
      this->laad_();
    }

    // ---- timer ----
    if (this->t_loopt_) {
      this->t_rest_ -= dt;
      if (this->t_rest_ <= 0) {
        this->t_rest_ = 0;
        this->t_loopt_ = false;
        this->labels_();
        this->bel_(true, 0);
      }
    }
    if (this->kubus_ && this->pagina_ == 1)
      this->kubus_stap_(dt);

    // ---- alarm ----
    if (this->belt_) {
      this->bel_t_ -= dt;
      if (this->bel_t_ <= 0) {
        this->geluid.speel({{880, 120}, {0, 80}, {880, 120}, {0, 80}, {1175, 260}}, true);
        this->bel_t_ = 1.3f;
      }
      this->bel_duur_ += dt;
      if (geschud && !this->bel_test_) {  // snooze
        this->alarm_stop();
        this->sluimer_ = (tijd_ok ? nu.timestamp : 0) + 5 * 60;
        this->geluid.speel({{660, 80}, {494, 120}}, true);
      } else if (this->bel_max_ > 0 && this->bel_duur_ > this->bel_max_) {
        this->alarm_stop();
      } else if (this->bel_duur_ > 600) {
        this->alarm_stop();
      }
    }
    if (tijd_ok && nu.second != this->laatste_sec_) {
      this->laatste_sec_ = nu.second;
      this->sec_ms_ = nu_ms;  // start of this second: the bar fills smoothly from here
      this->elke_seconde_(nu);
    }
    if (this->pagina_ == 0 && this->ui_.sec_balk != nullptr && tijd_ok) {
      float frac = std::min(0.999f, (nu_ms - this->sec_ms_) / 1000.0f);
      int v = (int) ((nu.second + frac) * 10);
      if (v != this->balk_waarde_) {
        this->balk_waarde_ = v;
        lv_bar_set_value(this->ui_.sec_balk, v, LV_ANIM_OFF);
      }
    }

    // ---- brightness ----
    this->licht_stap_(nu, tijd_ok, nu_ms);

    // ---- drawing ----
    this->teken_t_ -= dt;
    float interval = this->pagina_ == 0 ? 0.5f : (this->pagina_ == 1 ? 0.1f : 5.0f);  // clock: the bar moves on its own
    if (this->teken_nu_ || this->teken_t_ <= 0) {
      this->teken_nu_ = false;
      this->teken_t_ = interval;
      this->teken_(nu, tijd_ok);
    }
  }

 protected:
  Ui ui_;
  esphome::time::RealTimeClock *rtc_ = nullptr;
  esphome::sensor::Sensor *temp_ = nullptr, *rv_ = nullptr, *co2_ = nullptr, *druk_ = nullptr;
  esphome::light::LightState *licht_ = nullptr;
  esphome::mars_sd::MarsSd *sd_ = nullptr;
  Houding hd_;
  Achtergrond achter_;
  int pagina_ = 0;
  uint32_t t_vorig_ = 0, wakker_tot_ = 30000;
  float teken_t_ = 0;
  bool teken_nu_ = true;
  int laatste_sec_ = -1, laatste_min_ = -1;
  // settings
  int w_uur_ = 7, w_min_ = 0, helder_ = 0, t_duur_ = 300, bereik_ = 12;
  bool w_aan_ = false, w_werkdag_ = false, nacht_ = true, uurslag_ = false, kubus_ = true;
  // timer
  float t_rest_ = 300;
  bool t_loopt_ = false;
  Stand k_stand_ = ONBEKEND, k_kandidaat_ = ONBEKEND;
  float k_stabiel_ = 0;
  // alarm
  bool belt_ = false, bel_test_ = false;
  float bel_t_ = 0, bel_duur_ = 0, bel_max_ = 0;
  uint32_t sluimer_ = 0;
  int gebeld_min_ = -1;
  // samples
  Monster mon_[N_MONSTER];
  int mon_n_ = 0, mon_i_ = 0;
  uint32_t mon_laatst_ = 0;
  bool laad_geschiedenis_ = false;
  float laatste_helder_ = -1;

  static float waarde_(esphome::sensor::Sensor *s) { return s != nullptr && s->has_state() ? s->state : NAN; }

  // ---------------------------------------------------------------- labels (text widgets)
  void labels_() {
    char b[192];
    zet_tekst(this->ui_.t_start, this->t_loopt_ ? "PAUZE" : "START");
    zet_tekst(this->ui_.t_kubus, this->kubus_ ? "KUBUS\nAAN" : "KUBUS\nUIT");
    zet_tekst(this->ui_.t_info, this->kubus_ ? "KUBUS: LINKERZIJKANT OMLAAG = 5 MIN  ·  RECHTERZIJKANT = 10 MIN\n"
                                               "OP ZIJN KOP = 25 MIN  ·  WEER RECHTOP = PAUZE"
                                             : "KUBUS UIT: ZET DE TIJD MET +/- EN START");
    zet_tekst(this->ui_.w_aan, this->w_aan_ ? "WEKKER\nAAN" : "WEKKER\nUIT");
    zet_tekst(this->ui_.w_dagen, this->w_werkdag_ ? "MA-VR" : "ELKE\nDAG");
    snprintf(b, sizeof(b), "%s  ·  %s\nTIK BOVEN DE CIJFERS = OMHOOG, ONDER = OMLAAG. SCHUDDEN = 5 MIN SLUIMEREN.",
             this->w_aan_ ? "DE WEKKER STAAT AAN" : "DE WEKKER STAAT UIT",
             this->w_werkdag_ ? "MAANDAG T/M VRIJDAG" : "ELKE DAG");
    zet_tekst(this->ui_.w_info, b);
    snprintf(b, sizeof(b), "BEREIK\n%d UUR", this->bereik_);
    zet_tekst(this->ui_.weer_bereik, b);
    static const char *const HELDER[5] = {"", "20 %", "45 %", "75 %", "100 %"};
    if (this->helder_ == 0)
      snprintf(b, sizeof(b), "HELDERHEID: M.A.R.S. (%d %%)", (int) lroundf(mars_helder() * 100));
    else
      snprintf(b, sizeof(b), "HELDERHEID: %s", HELDER[this->helder_ % 5]);
    zet_tekst(this->ui_.i_helder, b);
    zet_tekst(this->ui_.i_nacht, this->nacht_ ? "NACHTSTAND 23-7 UUR: AAN" : "NACHTSTAND: UIT");
    zet_tekst(this->ui_.i_uur, this->uurslag_ ? "UURSLAG: AAN" : "UURSLAG: UIT");
    zet_tekst(this->ui_.i_geluid, this->geluid.aan() ? "PIEPJES: AAN" : "PIEPJES: STIL (WEKKER KLINKT WEL)");
  }

  // ---------------------------------------------------------------- alarm / timer sound
  void bel_(bool timer, float max_s) {
    this->belt_ = true;
    this->bel_test_ = max_s > 0;
    this->bel_t_ = 0;
    this->bel_duur_ = 0;
    this->bel_max_ = max_s;
    this->geluid.altijd_ = true;  // also when the beeps are muted
    this->geluid.zet(this->geluid.aan());
    this->wakker_tot_ = esphome::millis() + 600000;
    zet_tekst(this->ui_.al_titel, timer ? "TIMER KLAAR" : "GOEDEMORGEN");
    zet_tekst(this->ui_.al_tekst, timer ? "TIK STOP" : "TIK STOP  ·  SCHUD = 5 MINUTEN SLUIMEREN");
    zichtbaar(this->ui_.al_ov, true);
  }
  void kubus_stap_(float dt) {
    Stand s = this->hd_.stand(0.85f);
    if (s != this->k_kandidaat_) {
      this->k_kandidaat_ = s;
      this->k_stabiel_ = 0;
      return;
    }
    this->k_stabiel_ += dt;
    if (this->k_stabiel_ < 1.0f || s == this->k_stand_)
      return;
    this->k_stand_ = s;
    int duur = s == LINKS_OMLAAG ? 300 : (s == RECHTS_OMLAAG ? 600 : (s == OP_KOP ? 1500 : 0));
    if (duur > 0) {
      this->t_duur_ = duur;
      this->t_rest_ = duur;
      this->t_loopt_ = true;
      this->geluid.speel({{1047, 60}, {1319, 60}, {1568, 90}});
      this->labels_();
    } else if (s == RECHTOP && this->t_loopt_) {
      this->t_loopt_ = false;
      this->geluid.speel({{784, 80}});
      this->labels_();
    }
  }
  void elke_seconde_(const esphome::ESPTime &nu) {
    if (nu.minute != this->laatste_min_) {
      this->laatste_min_ = nu.minute;
      // alarm
      bool dag_ok = !this->w_werkdag_ || (nu.day_of_week >= 2 && nu.day_of_week <= 6);  // 1 = sunday
      int sleutel = nu.hour * 60 + nu.minute;
      if (this->w_aan_ && dag_ok && nu.hour == this->w_uur_ && nu.minute == this->w_min_ &&
          this->gebeld_min_ != sleutel) {
        this->gebeld_min_ = sleutel;
        this->bel_(false, 0);
      }
      // hourly chime (not at night)
      if (this->uurslag_ && nu.minute == 0 && !this->is_nacht_(nu))
        this->geluid.speel({{1319, 90}, {0, 60}, {988, 160}});
      // sample every 5 minutes
      if (nu.minute % 5 == 0)
        this->monster_(nu);
    }
    if (this->sluimer_ != 0 && nu.timestamp >= (time_t) this->sluimer_) {
      this->sluimer_ = 0;
      this->bel_(false, 0);
    }
    if (this->mon_n_ == 0 && esphome::millis() > 20000)
      this->monster_(nu);  // first point soon after the start
  }
  bool is_nacht_(const esphome::ESPTime &nu) const {
    return this->nacht_ && nu.is_valid() && (nu.hour >= 23 || nu.hour < 7);
  }
  void licht_stap_(const esphome::ESPTime &nu, bool tijd_ok, uint32_t nu_ms) {
    if (this->pagina_ < 0 && !this->belt_)
      return;  // another mode owns the backlight
    static const float HELDER[5] = {0, 0.2f, 0.45f, 0.75f, 1.0f};
    float b = this->helder_ == 0 ? mars_helder() : HELDER[this->helder_ % 5];
    bool wakker = nu_ms < this->wakker_tot_;
    if (tijd_ok && this->is_nacht_(nu) && !wakker)
      b = 0.06f;
    if (this->nacht_ && this->hd_.stand(0.85f) == PLAT_OMLAAG && !this->belt_)
      b = 0;  // face down: screen off
    if (this->belt_)
      b = 1.0f;
    if (fabsf(b - this->laatste_helder_) < 0.001f || this->licht_ == nullptr)
      return;
    this->laatste_helder_ = b;
    auto c = this->licht_->make_call();
    c.set_state(b > 0);
    if (b > 0)
      c.set_brightness(b);
    c.set_transition_length(0);
    c.perform();
    this->teken_nu_ = true;  // night colours
  }

  // ---------------------------------------------------------------- samples + SD history
  void monster_(const esphome::ESPTime &nu) {
    if (!nu.is_valid() || (uint32_t) nu.timestamp - this->mon_laatst_ < 240)
      return;
    Monster m;
    m.t = nu.timestamp;
    m.p = waarde_(this->druk_);
    m.co2 = waarde_(this->co2_);
    m.temp = waarde_(this->temp_);
    m.rv = waarde_(this->rv_);
    if (std::isnan(m.p) && std::isnan(m.co2))
      return;
    this->mon_laatst_ = m.t;
    this->voeg_toe_(m);
    if (this->sd_ != nullptr && this->sd_->ok()) {
      std::string pad = this->sd_->map() + "/WACHT.CSV";
      struct stat st;
      if (stat(pad.c_str(), &st) == 0 && st.st_size > 400000)
        rename(pad.c_str(), (this->sd_->map() + "/WACHT.OLD").c_str());  // keep the file small
      bool nieuw = stat(pad.c_str(), &st) != 0;
      FILE *f = fopen(pad.c_str(), "a");
      if (f != nullptr) {
        if (nieuw)
          fprintf(f, "epoch,luchtdruk_hpa,co2_ppm,temp_c,rv_pct\n");
        fprintf(f, "%lu,%.2f,%.0f,%.2f,%.1f\n", (unsigned long) m.t, m.p, m.co2, m.temp, m.rv);
        fclose(f);
      }
    }
    if (this->pagina_ == 3)
      this->teken_nu_ = true;
  }
  void voeg_toe_(const Monster &m) {
    this->mon_[this->mon_i_] = m;
    this->mon_i_ = (this->mon_i_ + 1) % N_MONSTER;
    this->mon_n_ = std::min(N_MONSTER, this->mon_n_ + 1);
  }
  void laad_() {
    if (this->sd_ == nullptr || !this->sd_->ok())
      return;
    FILE *f = fopen((this->sd_->map() + "/WACHT.CSV").c_str(), "r");
    if (f == nullptr)
      return;
    uint32_t grens = (uint32_t) this->rtc_->now().timestamp - 24 * 3600;
    char r[96];
    while (fgets(r, sizeof(r), f) != nullptr) {
      Monster m;
      unsigned long t;
      if (sscanf(r, "%lu,%f,%f,%f,%f", &t, &m.p, &m.co2, &m.temp, &m.rv) == 5 && t > grens) {
        m.t = t;
        this->voeg_toe_(m);
        this->mon_laatst_ = m.t;
      }
    }
    fclose(f);
    this->teken_nu_ = true;
  }
  // value ~ hours ago (NAN if none)
  float druk_geleden_(uint32_t nu, float uren) const {
    float best = NAN;
    uint32_t bd = 1800;
    for (int i = 0; i < this->mon_n_; i++) {
      const Monster &m = this->mon_[i];
      uint32_t d = (uint32_t) labs((long) (nu - (uint32_t) (uren * 3600)) - (long) m.t);
      if (d < bd && !std::isnan(m.p)) {
        bd = d;
        best = m.p;
      }
    }
    return best;
  }
  std::string verwachting_(float p, float dp3) const {
    if (std::isnan(p))
      return "GEEN LUCHTDRUK";
    if (std::isnan(dp3))
      return p > 1022 ? "HOGEDRUK: VAAK DROOG" : (p < 1000 ? "LAGEDRUK: WISSELVALLIG" : "TREND VOLGT (3 UUR)");
    if (dp3 < -3.5f)
      return "SNEL DALEND: STORM?";
    if (dp3 < -1.6f)
      return "DALEND: REGEN/WIND";
    if (dp3 < -0.5f)
      return "LICHT DALEND: BEWOLKT";
    if (dp3 > 1.6f)
      return "STIJGEND: OPKLARING";
    if (dp3 > 0.5f)
      return "LICHT STIJGEND: BETER";
    return p > 1020 ? "STABIEL: DROOG" : (p < 1005 ? "STABIEL: GRIJS" : "STABIEL");
  }

  // ---------------------------------------------------------------- sun + moon
  // NOAA sunrise equation; returns minutes after midnight UTC (or -1 when the sun does not rise/set)
  static void zon_(int jaar, int maand, int dag, float &op_utc, float &onder_utc) {
    int n1 = 275 * maand / 9, n2 = (maand + 9) / 12, n3 = 1 + (jaar - 4 * (jaar / 4) + 2) / 3;
    int N = n1 - n2 * n3 + dag - 30;
    auto bereken = [&](bool opkomst) {
      float lh = LON / 15.0f, t = N + ((opkomst ? 6.0f : 18.0f) - lh) / 24.0f;
      float M = 0.9856f * t - 3.289f;
      float L = M + 1.916f * sinf(M * 0.0174533f) + 0.020f * sinf(2 * M * 0.0174533f) + 282.634f;
      L = fmodf(L + 360, 360);
      float RA = atan2f(0.91764f * sinf(L * 0.0174533f), cosf(L * 0.0174533f)) * 57.29578f;
      RA = fmodf(RA + 360, 360);
      RA += floorf(L / 90) * 90 - floorf(RA / 90) * 90;
      RA /= 15;
      float sd = 0.39782f * sinf(L * 0.0174533f), cd = cosf(asinf(sd));
      float ch = (cosf(90.833f * 0.0174533f) - sd * sinf(LAT * 0.0174533f)) / (cd * cosf(LAT * 0.0174533f));
      if (ch > 1 || ch < -1)
        return -1.0f;
      float H = opkomst ? 360 - acosf(ch) * 57.29578f : acosf(ch) * 57.29578f;
      H /= 15;
      float T = H + RA - 0.06571f * t - 6.622f;
      float UT = fmodf(T - lh + 48, 24);
      return UT * 60;
    };
    op_utc = bereken(true);
    onder_utc = bereken(false);
  }
  // moon age 0..1 (0 = new, 0.5 = full)
  static float maan_(uint32_t epoch) {
    double dagen = (epoch - 947182440.0) / 86400.0;  // new moon 2000-01-06 18:14 UTC
    double f = fmod(dagen / 29.530588853, 1.0);
    return (float) (f < 0 ? f + 1 : f);
  }
  static void teken_maan_(Pix &px, float cx, float cy, float r, float leeftijd, uint16_t licht, uint16_t donker) {
    float k = cosf(2 * PI_F * leeftijd);
    for (int yy = (int) -r; yy <= (int) r; yy++) {
      float yn = yy / r, w = sqrtf(std::max(0.0f, 1 - yn * yn));
      for (int xx = (int) -r; xx <= (int) r; xx++) {
        float xn = xx / r;
        if (xn * xn + yn * yn > 1)
          continue;
        bool lit = leeftijd < 0.5f ? xn > k * w : xn < -k * w;
        px.zet((int) cx + xx, (int) cy + yy, lit ? licht : donker);
      }
    }
  }

  // ---------------------------------------------------------------- drawing
  void teken_(const esphome::ESPTime &nu, bool tijd_ok) {
    lv_obj_t *c = nullptr;
    switch (this->pagina_) {
      case 0: c = this->ui_.klok; break;
      case 1: c = this->ui_.timer; break;
      case 2: c = this->ui_.wekker; break;
      case 3: c = this->ui_.weer; break;
      default: return;
    }
    Pix px(c);
    if (!px.ok())
      return;
    switch (this->pagina_) {
      case 0: this->teken_klok_(px, nu, tijd_ok); break;
      case 1: this->teken_timer_(px); break;
      case 2: this->teken_wekker_(px); break;
      default: this->teken_weer_(px, nu, tijd_ok); break;
    }
    lv_obj_invalidate(c);
  }
  void vier_cijfers_(Pix &px, int y, int h, int a, int b, bool dubbelepunt, uint16_t aan, uint16_t uit) {
    const int w = 64, t = 14, xs[4] = {44, 120, 212, 288};
    int v[4] = {a / 10, a % 10, b / 10, b % 10};
    if (a < 0)
      v[0] = v[1] = -1;
    if (b < 0)
      v[2] = v[3] = -1;
    for (int i = 0; i < 4; i++)
      segment_cijfer(px, xs[i], y, w, h, t, v[i], aan, uit);
    uint16_t dk = dubbelepunt ? aan : uit;
    px.schijf(198, y + h * 0.32f, 7, dk);
    px.schijf(198, y + h * 0.68f, 7, dk);
  }
  void teken_klok_(Pix &px, const esphome::ESPTime &nu, bool tijd_ok) {
    bool nacht = tijd_ok && this->is_nacht_(nu) && esphome::millis() >= this->wakker_tot_;
    uint32_t hoofd = nacht ? 0x992222 : PE, zwak = nacht ? 0x1A0808 : 0x221E1A;
    int sleutel = nacht ? 1 : 0;
    if (!this->achter_.begin(px, sleutel)) {
      px.vul(k565(ZW));
      // tile caps (row 1: binnen / CO2, row 2: luchtdruk / zon)
      uint32_t kap[4] = {nacht ? 0x662222 : PE, 0, nacht ? 0x662222 : BL, nacht ? 0x662222 : LI};
      for (int i = 0; i < 4; i++) {
        if (i == 1)
          continue;
        px.pil((i % 2) * 204, 166 + (i / 2) * 44, 10, 40, 5, k565(kap[i]));
      }
      this->achter_.bewaar(px, sleutel);
    }
    float sec = tijd_ok ? nu.second + (esphome::millis() % 1000) / 1000.0f : 0;
    this->vier_cijfers_(px, 4, 112, tijd_ok ? nu.hour : -1, tijd_ok ? nu.minute : -1, !tijd_ok || nu.second % 2 == 0,
                        k565(hoofd), k565(zwak));
    // seconds bar (own LVGL widget, moved every 50 ms in stap()); only its colours follow day/night here
    if (this->ui_.sec_balk != nullptr && sleutel != this->balk_kleur_) {
      this->balk_kleur_ = sleutel;
      lv_obj_set_style_bg_color(this->ui_.sec_balk, lv_color_hex(nacht ? 0x1A0808 : DONKER), LV_PART_MAIN);
      lv_obj_set_style_bg_color(this->ui_.sec_balk, lv_color_hex(nacht ? 0x662222 : LI), LV_PART_INDICATOR);
    }
    (void) sec;
    // CO2 cap colour
    float co2 = waarde_(this->co2_);
    uint32_t ck = std::isnan(co2) ? GRIJS : (co2 < 800 ? GR : (co2 < 1200 ? GE : RD));
    px.pil(204, 166, 10, 40, 5, k565(nacht ? 0x662222 : ck));
    // moon
    if (tijd_ok)
      teken_maan_(px, 372, 147, 13, maan_(nu.timestamp), k565(nacht ? 0x663333 : 0xE8E0C8),
                  k565(nacht ? 0x140606 : 0x2A2A38));
    // text tiles: every second is enough
    if (nu.second != this->tekst_sec_ || !tijd_ok) {
      this->tekst_sec_ = nu.second;
      this->klok_teksten_(nu, tijd_ok, nacht);
    }
  }
  int tekst_sec_ = -1, balk_kleur_ = -1, balk_waarde_ = -1;
  uint32_t sec_ms_ = 0;
  void klok_teksten_(const esphome::ESPTime &nu, bool tijd_ok, bool nacht) {
    char b[96];
    if (tijd_ok)
      snprintf(b, sizeof(b), "%s %d %s %d", DAG[(nu.day_of_week + 6) % 7], nu.day_of_month, MAAND[nu.month - 1],
               nu.year);
    else
      snprintf(b, sizeof(b), "KLOK NIET GEZET: START M.A.R.S. EEN KEER MET WIFI");
    zet_tekst(this->ui_.datum, b);
    float t = waarde_(this->temp_), rv = waarde_(this->rv_), co2 = waarde_(this->co2_), p = waarde_(this->druk_);
    if (std::isnan(t))
      snprintf(b, sizeof(b), "--");
    else
      snprintf(b, sizeof(b), "%.1f °C  ·  %.0f %%", t, rv);
    komma(b);
    zet_tekst(this->ui_.tA, b);
    if (std::isnan(co2))
      snprintf(b, sizeof(b), "MEET...");
    else
      snprintf(b, sizeof(b), "%.0f PPM", co2);
    zet_tekst(this->ui_.tB, b);
    zet_tekst(this->ui_.kB, std::isnan(co2) ? "CO2"
                            : (co2 < 800 ? "CO2  ·  FRIS" : (co2 < 1200 ? "CO2  ·  MATIG" : "CO2  ·  RAAM OPEN!")));
    // CO2 reminder (at most every 30 min, not at night)
    if (!std::isnan(co2) && co2 >= 1200 && !nacht && esphome::millis() - this->co2_meld_ > 1800000) {
      this->co2_meld_ = esphome::millis();
      this->geluid.speel({{988, 100}, {784, 100}, {988, 160}});
    }
    float dp3 = tijd_ok ? p - this->druk_geleden_(nu.timestamp, 3) : NAN;
    if (std::isnan(p))
      snprintf(b, sizeof(b), "--");
    else
      snprintf(b, sizeof(b), "%.1f HPA", p);
    komma(b);
    zet_tekst(this->ui_.tC, b);
    zet_tekst(this->ui_.kC, "LUCHTDRUK  ·  " + this->verwachting_(p, dp3));
    if (tijd_ok) {
      float op, onder;
      zon_(nu.year, nu.month, nu.day_of_month, op, onder);
      esphome::ESPTime u = this->rtc_->utcnow();
      int off = (nu.hour - u.hour) * 60 + (nu.minute - u.minute);
      if (off > 720)
        off -= 1440;
      if (off < -720)
        off += 1440;
      int o = ((int) op + off + 1440) % 1440, n = ((int) onder + off + 1440) % 1440;
      snprintf(b, sizeof(b), "%02d:%02d  ·  %02d:%02d", o / 60, o % 60, n / 60, n % 60);
    } else {
      snprintf(b, sizeof(b), "--");
    }
    zet_tekst(this->ui_.tD, b);
    uint32_t tk = nacht ? 0x993333 : WIT;
    for (lv_obj_t *l : {this->ui_.datum, this->ui_.tA, this->ui_.tB, this->ui_.tC, this->ui_.tD})
      zet_tekstkleur(l, tk);
  }
  uint32_t co2_meld_ = 0;

  void teken_timer_(Pix &px) {
    px.vul(k565(ZW));
    float cx = px.w / 2.0f, cy = 108;
    float f = this->t_duur_ > 0 ? std::max(0.0f, this->t_rest_) / this->t_duur_ : 0;
    uint32_t k = this->t_rest_ < 60 ? RD : (this->t_loopt_ ? BL : LI);
    px.ring(cx, cy, 104, 14, k565(DONKER));
    if (f > 0)
      px.boog(cx, cy, 104, 14, PI_F / 2 - 2 * PI_F * f, PI_F / 2, k565(k));
    int s = (int) ceilf(std::max(0.0f, this->t_rest_));
    int mm = std::min(99, s / 60), ss = s % 60;
    const int w = 34, h = 60, t = 8, xs[4] = {112, 152, 210, 250};
    int v[4] = {mm / 10, mm % 10, ss / 10, ss % 10};
    uint16_t aan = k565(this->t_loopt_ ? PE : WIT), uit = k565(0x221E1A);
    for (int i = 0; i < 4; i++)
      segment_cijfer(px, xs[i], (int) cy - h / 2, w, h, t, v[i], aan, uit);
    px.schijf(cx, cy - 12, 4, aan);
    px.schijf(cx, cy + 12, 4, aan);
  }
  void teken_wekker_(Pix &px) {
    px.vul(k565(ZW));
    uint32_t k = this->w_aan_ ? GE : GRIJS;
    // + above, - below each group
    auto plusmin = [&](int x, int w) {
      px.pil(x, 6, w, 26, 13, k565(DONKER));
      px.blok(x + w / 2 - 9, 17, 18, 4, k565(WIT));
      px.blok(x + w / 2 - 2, 10, 4, 18, k565(WIT));
      px.pil(x, 152, w, 26, 13, k565(DONKER));
      px.blok(x + w / 2 - 9, 163, 18, 4, k565(WIT));
    };
    plusmin(44, 140);
    plusmin(212, 64);
    plusmin(288, 64);
    this->vier_cijfers_(px, 38, 108, this->w_uur_, this->w_min_, true, k565(k), k565(0x221E1A));
  }
  void teken_weer_(Pix &px, const esphome::ESPTime &nu, bool tijd_ok) {
    px.vul(k565(ZW));
    uint32_t eind = tijd_ok ? (uint32_t) nu.timestamp : 0, begin = eind - this->bereik_ * 3600;
    auto grafiek = [&](int y0, int gh, int veld, uint32_t kleur, float min_bereik, int schaal_i, const char *eenheid,
                       int dec) {
      float lo = 1e9f, hi = -1e9f;
      for (int i = 0; i < this->mon_n_; i++) {
        const Monster &m = this->mon_[i];
        float v = veld == 0 ? m.p : m.co2;
        if (m.t < begin || std::isnan(v))
          continue;
        lo = std::min(lo, v);
        hi = std::max(hi, v);
      }
      px.blok(0, y0, px.w, gh, k565(PANEEL));
      for (int u = 1; u < this->bereik_; u++) {  // hour lines
        int x = (int) (px.w * u / (float) this->bereik_);
        px.blok(x, y0, 1, gh, k565(u % 6 == 0 ? GRIJS : DONKER));
      }
      char b[32];
      if (lo > hi) {
        zet_tekst(this->ui_.weer_schaal[schaal_i], "");
        zet_tekst(this->ui_.weer_schaal[schaal_i + 1], "NOG GEEN METINGEN");
        return;
      }
      float mid = (lo + hi) / 2, half = std::max(min_bereik / 2, (hi - lo) / 2 * 1.15f);
      lo = mid - half;
      hi = mid + half;
      snprintf(b, sizeof(b), dec ? "%.1f %s" : "%.0f %s", hi, eenheid);
      komma(b);
      zet_tekst(this->ui_.weer_schaal[schaal_i], b);
      snprintf(b, sizeof(b), dec ? "%.1f %s" : "%.0f %s", lo, eenheid);
      komma(b);
      zet_tekst(this->ui_.weer_schaal[schaal_i + 1], b);
      int vx = -1, vy = 0;
      for (int n = 0; n < this->mon_n_; n++) {
        const Monster &m = this->mon_[(this->mon_i_ - this->mon_n_ + n + N_MONSTER) % N_MONSTER];
        float v = veld == 0 ? m.p : m.co2;
        if (m.t < begin || std::isnan(v))
          continue;
        int x = (int) ((m.t - begin) / (float) (eind - begin) * (px.w - 1));
        int y = y0 + gh - 1 - (int) ((v - lo) / (hi - lo) * (gh - 1));
        if (vx >= 0 && x - vx < 40)
          px.lijn(vx, vy, x, y, 1.2f, k565(kleur));
        else
          px.schijf(x, y, 1.5f, k565(kleur));
        vx = x;
        vy = y;
      }
    };
    grafiek(0, 104, 0, BL, 4, 0, "HPA", 1);
    grafiek(116, 84, 1, GR, 300, 2, "PPM", 0);
    float p = waarde_(this->druk_);
    float dp3 = tijd_ok ? p - this->druk_geleden_(nu.timestamp, 3) : NAN;
    char b[120];
    zet_tekst(this->ui_.weer_tekst, this->verwachting_(p, dp3));
    if (std::isnan(dp3))
      snprintf(b, sizeof(b), "TREND OVER 3 UUR: NOG TE WEINIG METINGEN (ELKE 5 MIN EEN NIEUWE)");
    else
      snprintf(b, sizeof(b), "LUCHTDRUK %+.1f HPA IN 3 UUR", dp3);
    komma(b);
    zet_tekst(this->ui_.weer_tekst2, b);
  }
};

inline Post &post() {
  static Post p;
  return p;
}

}  // namespace wacht
