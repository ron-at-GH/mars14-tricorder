#pragma once
// M.A.R.S. 14 - SPELLETJESBOX v2 (guest program). Nine own games on one LVGL canvas (RGB565, PSRAM):
//   KANTELEN     0 SONDE, 1 STROOMKANAAL, 2 REACTORBALANS          (QMI8658, level = hold during 3-2-1)
//   AANRAKEN     3 SIGNAALJACHT
//   SCHUDDEN     4 DOBBELBAK (1-5 dice, hold by tapping), 5 ORAKEL
//   ZINTUIGEN    6 ZWEEFSONDE (blow into the microphone), 7 DUEL (two players, reaction), 8 WARMTEJACHT
//                (hide something warm, find it with the thermal camera)
// Records + settings in the own NVS namespace "mars_spel". Helpers (Pix, Geluid, Mic, Houding): gast.h.
// Games 0-3 (SONDE, STROOMKANAAL, REACTORBALANS, SIGNAALJACHT) are at the end of the class.

#include "gast.h"

#include "esphome/components/mlx90640/mlx90640.h"

namespace spel {
using namespace lcars;

inline int nvs_lees(const char *k, int d) { return lcars::nvs_lees("mars_spel", k, d); }
inline void nvs_schrijf(const char *k, int v) { lcars::nvs_schrijf("mars_spel", k, v); }

enum Fase : uint8_t { KLAAR = 0, AFTEL, BEZIG, AF };
enum SpelNr : uint8_t { SONDE = 0, KANAAL, REACTOR, SIGNAAL, DOBBEL, ORAKEL, ZWEEF, DUEL, WARMTE, TOON, N_SPEL };
constexpr int N = N_SPEL;
inline const char *const NAAM[N] = {"SONDE",  "STROOMKANAAL", "REACTORBALANS", "SIGNAALJACHT", "DOBBELBAK",
                                    "ORAKEL", "ZWEEFSONDE",   "DUEL",          "WARMTEJACHT",  "TOONTREFFER"};
inline const char *const KORT[N] = {"SONDE",      "KANAAL", "REACTOR",     "SIGNAAL",    "DOBBELBAK",
                                    "ORAKEL", "ZWEEFSONDE", "DUEL", "WARMTEJACHT", "TOONTREFFER"};
inline const char *const UITLEG[N] = {
    "KANTEL M.A.R.S. EN LAAT DE SONDE ROLLEN.\nVANG DE OPLICHTENDE MEETPUNTEN EN ONTWIJK DE RODE "
    "STORINGEN.\nEEN BOTSING KOST 5 SECONDEN. JE HEBT 60 SECONDEN.",
    "KANTEL LINKS EN RECHTS EN BLIJF IN HET ENERGIEKANAAL.\nHET KANAAL WORDT STEEDS SMALLER EN SNELLER.\n"
    "WAND GERAAKT = EINDE.",
    "DE REACTORNAALD DRIJFT WEG. KANTEL LINKS EN RECHTS OM HEM IN HET GROENE VELD TE HOUDEN.\n"
    "IN HET RODE VELD LOOPT DE LAST OP. LAST VOL = NOODSTOP.",
    "TIK DE RODE SIGNALEN WEG VOORDAT ZE DE KERN RAKEN.\nDE KERN HEEFT DRIE SCHILDEN.\n"
    "HET WORDT STEEDS DRUKKER.",
    "SCHUD M.A.R.S. EN DE STENEN ROLLEN (OF TIK WERP).\nTIK EEN STEEN AAN OM HEM VAST TE HOUDEN.\n"
    "ONDERAAN KIES JE 1 TOT 6 STENEN.",
    "STEL HARDOP EEN JA/NEE-VRAAG EN SCHUD M.A.R.S.\nDE SENSOREN ANALYSEREN EN GEVEN ANTWOORD.\n"
    "(ALLEEN VOOR DE GEZELLIGHEID.)",
    "BLAAS IN DE MICROFOON (LINKS ONDERAAN) EN DE SONDE STIJGT.\nHOUD HEM IN HET LILA VENSTER, DAT OP EN NEER "
    "BEWEEGT.\nEERST 3 TELLEN STIL: DAN MEET IK DE ACHTERGROND. 60 SECONDEN.",
    "TWEE SPELERS: LINKS EN RECHTS VAN HET SCHERM.\nWACHT TOT HET SCHERM OPLICHT EN TIK DAN OP JE EIGEN KANT.\n"
    "TE VROEG = PUNT VOOR DE ANDER. WIE EERST 5 HEEFT, WINT.",
    "DE VERSTOPPER RICHT OP IETS WARMS (KOP THEE, HAND) EN TIKT VASTLEGGEN.\nDAARNA ZOEKT DE ANDER MET "
    "ALLEEN DE WARMTEMETER EN DE PIEPJES.\nHOE SNELLER GEVONDEN, HOE BETER.",
    "M.A.R.S. SPEELT EEN TOON. ZING OF NEURIE HEM NA (EEN OCTAAF HOGER OF LAGER MAG).\nDE NAALD TOONT HOE "
    "ZUIVER JE ZINGT: GROEN = RAAK.\n5 RONDES, PER RONDE TOT 100 PUNTEN."};
inline const char *const SLEUTEL[N] = {"rec0", "rec1", "rec2", "rec3", "rec4",
                                       "rec5", "rec6", "rec7", "rec8", "rec9"};
inline const bool KANTEL[N] = {true, true, true, false, false, false, false, false, false, false};
inline const bool AFTELLEN[N] = {true, true, true, true, false, false, true, false, false, false};
inline const bool HEEFT_RECORD[N] = {true, true, true, true, false, false, true, true, true, true};
inline const bool LAGER_BETER[N] = {false, false, false, false, false, false, false, true, true, false};

inline const char *const ORAKEL_ANTWOORD[] = {
    "JA. DE SENSOREN ZIJN HET EENS.",
    "NEE. ALLE 14 ZINTUIGEN ZEGGEN NEE.",
    "KANS OP SUCCES: 87,3 %.",
    "KANS OP SUCCES: 12,4 %. PROBEER HET TOCH.",
    "HERHAAL DE SCAN LATER.",
    "DE LUCHTDRUK ZEGT: WACHT NOG EVEN.",
    "ZONDER TWIJFEL.",
    "DAT ZIT ER DIK IN.",
    "HET SIGNAAL IS TE ZWAK. VRAAG HET OPNIEUW.",
    "MIJN WARMTEBEELD TOONT TWIJFEL.",
    "BEVESTIGD.",
    "NIET TE BEPALEN: TE VEEL RUIS.",
    "JA, MAAR NIET VANDAAG.",
    "ABSOLUUT NIET.",
    "DE KOMPASNAALD WIJST NAAR JA.",
    "EERST EEN RAAM OPEN. DAN NOG EENS VRAGEN.",
    "ALLE SYSTEMEN GROEN: DOEN!",
    "ROOD ALARM. NIET DOEN.",
    "MISSCHIEN. DE DOOS DENKT NOG.",
    "DE STERREN STAAN GUNSTIG.",
    "MIJN LASER MEET: NOG TE VER WEG.",
    "JA. HET IS LOGISCH.",
    "GEEN COMMENTAAR.",
    "DE UITKOMST IS POSITIEF.",
    "VRAAG HET MORGEN NOG EENS.",
    "HET SPECTRUM KLEURT GROEN: JA.",
    "DE BEWEGINGSSENSOR AARZELT.",
    "JE WEET HET ANTWOORD AL.",
    "MEER GEGEVENS NODIG.",
    "JA. HONDERD PROCENT ZEKER.",
    "NEE, EN DAT IS MAAR GOED OOK.",
    "ZET KOFFIE. DAARNA: JA.",
};
constexpr int N_ANTWOORD = sizeof(ORAKEL_ANTWOORD) / sizeof(ORAKEL_ANTWOORD[0]);

struct Ui {
  lv_obj_t *doek = nullptr, *hud = nullptr, *titel = nullptr, *ov = nullptr, *ov_titel = nullptr,
           *ov_tekst = nullptr, *start_t = nullptr, *geluid_m = nullptr, *geluid_m2 = nullptr,
           *geluid_s = nullptr, *groot = nullptr;
  lv_obj_t *rec[N] = {};
};

struct Obj {
  float x = 0, y = 0, vx = 0, vy = 0, r = 0;
  bool aan = false;
};
struct Effect {
  float x = 0, y = 0, t = 1;
  uint32_t k = 0;
};
struct Steen {
  float x = 0, y = 0, vx = 0, vy = 0, a = 0, va = 0, wissel = 0;
  int oog = 1;
  bool vast = false, rolt = false;
};

class Box {
 public:
  Geluid &geluid = lcars::geluid();  // shared by all modes
  Mic &mic = lcars::mic();
  bool actief = false;  // the game page is on screen

  // ---- set-up (on_boot) ----
  void koppel(const Ui &u, esphome::speaker::Speaker *spk, esphome::output::BinaryOutput *pa,
              esphome::microphone::Microphone *m, esphome::mlx90640::MLX90640Component *mlx) {
    this->ui_ = u;
    Pix px(u.doek);
    this->W = px.w;
    this->H = px.h;
    this->mlx_ = mlx;
    for (int i = 0; i < N; i++)
      this->rec_[i] = nvs_lees(SLEUTEL[i], 0);
    this->geluid.koppel(spk, pa, m);
    this->mic.koppel(m);
    this->n_st_ = std::max(1, std::min(MAX_ST, nvs_lees("dbn", 3)));
    this->toon_geluid_();
    this->menu_toon();
  }
  int spel() const { return this->spel_; }

  // ---- menu ----
  void menu_toon() {
    this->actief = false;
    this->fase_ = KLAAR;
    this->geluid.mic_modus(false);
    this->toon_geluid_();  // another mode may have changed it
    char b[40];
    for (int i = 0; i < N; i++) {
      if (!HEEFT_RECORD[i] || this->ui_.rec[i] == nullptr)
        continue;
      if (this->rec_[i] == 0)
        snprintf(b, sizeof(b), "GEEN RECORD");
      else
        snprintf(b, sizeof(b), "RECORD %s", this->record_tekst_(i, this->rec_[i]).c_str());
      zet_tekst(this->ui_.rec[i], b);
    }
  }
  void wissel_geluid() {
    lcars::wissel_geluid();
    this->toon_geluid_();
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
    this->toon_geluid_();
  }
  void start_knop() {
    if (!AFTELLEN[this->spel_]) {
      this->vrij_knop_();
      return;
    }
    if (this->fase_ == KLAAR || this->fase_ == AF) {
      this->nieuw_spel_();
      this->fase_ = AFTEL;
      this->t_fase_ = esphome::millis();
      this->tel_ = 4;
      this->som_r_ = this->som_u_ = this->som_db_ = 0;
      this->n_nul_ = this->n_db_ = 0;
      zichtbaar(this->ui_.ov, true);
      zichtbaar(this->ui_.groot, false);
      const char *t = "MAAK JE KLAAR.";
      if (KANTEL[this->spel_])
        t = "HOUD M.A.R.S. STIL IN JE SPEELHOUDING.\nDIE HOUDING TELT ALS RECHT.";
      if (this->spel_ == ZWEEF) {
        t = "EVEN STIL: IK MEET HET ACHTERGRONDGELUID.";
        this->geluid.mic_modus(true);
      }
      zet_tekst(this->ui_.ov_tekst, t);
      zet_tekst(this->ui_.start_t, "STOP");
    } else {
      this->geluid.mic_modus(false);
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
    this->geschud_ = this->hd_.stap(ax, ay, az, dt);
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
      if (t >= 1.0f && this->spel_ == ZWEEF) {
        this->som_db_ += this->mic.niveau_db();
        this->n_db_++;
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
        this->ruis_db_ = this->n_db_ ? this->som_db_ / this->n_db_ : -60.0f;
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
      case SONDE: this->stap_sonde_(dt); break;
      case KANAAL: this->stap_kanaal_(dt); break;
      case REACTOR: this->stap_reactor_(dt); break;
      case SIGNAAL: this->stap_signaal_(dt); break;
      case DOBBEL: this->stap_dobbel_(dt); break;
      case ORAKEL: this->stap_orakel_(dt); break;
      case ZWEEF: this->stap_zweef_(dt); break;
      case DUEL: this->stap_duel_(dt); break;
      case TOON: this->stap_toon_(dt); break;
      default: this->stap_warmte_(dt); break;
    }
    if (this->fase_ == BEZIG) {
      this->teken_();
      this->hud_();
    }
  }

  // touch on the canvas (canvas coordinates)
  void tik(int x, int y) {
    if (this->fase_ != BEZIG)
      return;
    if (this->spel_ == SIGNAAL)
      this->tik_signaal_(x, y);
    else if (this->spel_ == DOBBEL)
      this->tik_dobbel_(x, y);
    else if (this->spel_ == DUEL)
      this->tik_duel_(x);
  }

 protected:
  static constexpr int MAXSTOR = 8, MAXSIG = 16, MAXEFF = 8, RING = 512, SPOOR = 160, MAX_ST = 6;

  Ui ui_;
  int W = 0, H = 0;
  int spel_ = 0;
  Fase fase_ = KLAAR;
  int rec_[N] = {};
  uint32_t t_vorig_ = 0, t_fase_ = 0;
  int tel_ = 4;
  float som_r_ = 0, som_u_ = 0, nul_r_ = 0, nul_u_ = 0, som_db_ = 0, ruis_db_ = -60;
  int n_nul_ = 0, n_db_ = 0;
  float gx_ = 0, gy_ = 0, t_spel_ = 0;
  Houding hd_;
  bool geschud_ = false;
  std::string hud_tekst_, groot_tekst_;
  Achtergrond achter_;
  esphome::mlx90640::MLX90640Component *mlx_ = nullptr;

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
  // DOBBELBAK
  Steen st_[MAX_ST];
  int n_st_ = 3;
  bool gerold_ = false;
  float rammel_t_ = 0, klik_t_ = 0;
  std::string dob_melding_;
  // ORAKEL
  int ork_fase_ = 0, ork_laatst_ = -1;
  float ork_t_ = 0, pa_[40] = {}, pr_[40] = {}, ps_[40] = {};
  // ZWEEFSONDE
  float zy_ = 0, zv_ = 0, zf1_ = 0, zf2_ = 0, zin_ = 0, adem_ = 0, zc_ = 0.5f, zh_ = 0.16f;
  float spoor_y_[SPOOR] = {}, spoor_c_[SPOOR] = {}, spoor_h_[SPOOR] = {};
  int spoor_i_ = 0;
  // DUEL
  int du_score_[2] = {0, 0}, du_fase_ = 0, du_best_ = 0, du_winnaar_ = -1;
  float du_t_ = 0, du_wacht_ = 2;
  uint32_t du_nu_ms_ = 0;
  // WARMTEJACHT
  int wj_fase_ = 0;
  float wj_doel_ = 0, wj_omg_ = 0, wj_mid_ = NAN, wj_gem_ = NAN, wj_t_ = 0, wj_raak_ = 0, wj_piep_ = 0, wj_q_ = 0,
        wj_melding_t_ = 0;
  // TOONTREFFER
  int tt_fase_ = 0, tt_ronde_ = 0, tt_totaal_ = 0, tt_meet_ = 0, tt_raak_ = 0;
  float tt_ref_ = 220, tt_t_ = 0, tt_cent_ = NAN, tt_hz_ = 0, tt_meet_t_ = 0;

  // ---------------------------------------------------------------- common
  std::string record_tekst_(int spel, int v) const {
    char b[24];
    switch (spel) {
      case KANAAL: snprintf(b, sizeof(b), "%d M", v); break;
      case REACTOR:
      case ZWEEF:
      case WARMTE: snprintf(b, sizeof(b), "%d,%d S", v / 10, v % 10); break;
      case DUEL: snprintf(b, sizeof(b), "%d MS", v); break;
      default: snprintf(b, sizeof(b), "%d", v); break;
    }
    return b;
  }
  int score_() const {
    switch (this->spel_) {
      case SONDE: return this->punten_;
      case KANAAL: return (int) (this->d_ / 10);
      case REACTOR: return (int) (this->groen_ * 10);
      case SIGNAAL: return this->punten_;
      case ZWEEF: return (int) (this->zin_ * 10);
      case DUEL: return this->du_best_;
      case WARMTE: return (int) (this->wj_t_ * 10);
      case TOON: return this->tt_totaal_;
      default: return 0;
    }
  }
  void toon_geluid_() {
    const char *t = this->geluid.aan() ? "GELUID\nAAN" : "GELUID\nSTIL";
    zet_tekst(this->ui_.geluid_m, t);
    zet_tekst(this->ui_.geluid_m2, t);
    zet_tekst(this->ui_.geluid_s, t);
  }
  void groot_(const std::string &t) {
    if (t == this->groot_tekst_)
      return;
    this->groot_tekst_ = t;
    zet_tekst(this->ui_.groot, t);
    zichtbaar(this->ui_.groot, !t.empty());
  }
  void nieuw_spel_() {
    switch (this->spel_) {
      case SONDE: this->start_sonde_(); break;
      case KANAAL: this->start_kanaal_(); break;
      case REACTOR: this->start_reactor_(); break;
      case SIGNAAL: this->start_signaal_(); break;
      case DOBBEL: this->start_dobbel_(); break;
      case ORAKEL: this->start_orakel_(); break;
      case ZWEEF: this->start_zweef_(); break;
      case DUEL: this->start_duel_(); break;
      case TOON: this->start_toon_(); break;
      default: this->start_warmte_(); break;
    }
    this->t_spel_ = 0;
    this->gx_ = this->gy_ = 0;
  }
  void klaar_zetten_() {
    this->fase_ = KLAAR;
    this->groot_("");
    this->nieuw_spel_();
    this->teken_();
    this->hud_();
    zet_tekst(this->ui_.titel, KORT[this->spel_]);
    zet_tekst(this->ui_.ov_titel, NAAM[this->spel_]);
    std::string t = std::string(UITLEG[this->spel_]) + "\n\n";
    if (HEEFT_RECORD[this->spel_])
      t += (this->rec_[this->spel_] ? "RECORD: " + this->record_tekst_(this->spel_, this->rec_[this->spel_])
                                    : std::string("NOG GEEN RECORD")) +
           "  ·  ";
    t += "TIK OP START";
    zet_tekst(this->ui_.ov_tekst, t);
    zichtbaar(this->ui_.ov, true);
    zet_tekst(this->ui_.start_t, "START");
  }
  // games without countdown: START opens the game, later START does the game's own action
  void vrij_knop_() {
    if (this->fase_ == KLAAR || this->fase_ == AF) {
      this->nieuw_spel_();
      this->fase_ = BEZIG;
      this->t_spel_ = 0;
      zichtbaar(this->ui_.ov, false);
      this->groot_("");
      const char *k = "STOP";
      if (this->spel_ == DOBBEL)
        k = "WERP";
      else if (this->spel_ == ORAKEL)
        k = "VRAAG";
      else if (this->spel_ == WARMTE)
        k = "VAST-\nLEGGEN";
      else if (this->spel_ == TOON)
        k = "HER-\nHAAL";
      zet_tekst(this->ui_.start_t, k);
      if (this->spel_ == TOON)
        this->volgende_ronde_();
      return;
    }
    switch (this->spel_) {
      case TOON:
        this->herhaal_toon_();
        break;
      case DOBBEL:
        this->werp_(0.6f);
        break;
      case ORAKEL:
        this->vraag_();
        break;
      case WARMTE:
        this->warmte_knop_();
        break;
      default:
        this->klaar_zetten_();  // DUEL: STOP
        break;
    }
  }
  void einde_(const char *kop, bool telt = true) {
    this->geluid.mic_modus(false);
    this->fase_ = AF;
    this->teken_();
    this->hud_();
    this->groot_("");
    int sc = this->score_();
    bool nieuw = false;
    if (telt && HEEFT_RECORD[this->spel_] && sc > 0) {
      int r = this->rec_[this->spel_];
      nieuw = LAGER_BETER[this->spel_] ? (r == 0 || sc < r) : sc > r;
      if (nieuw) {
        this->rec_[this->spel_] = sc;
        nvs_schrijf(SLEUTEL[this->spel_], sc);
      }
    }
    zet_tekst(this->ui_.ov_titel, kop);
    std::string t;
    if (telt && sc > 0) {
      t = (this->spel_ == DUEL ? "SNELSTE REACTIE: " : "SCORE: ") + this->record_tekst_(this->spel_, sc) + "\n" +
          (nieuw ? std::string("NIEUW RECORD!")
                 : "RECORD: " + this->record_tekst_(this->spel_, this->rec_[this->spel_]));
    } else if (this->rec_[this->spel_]) {
      t = "RECORD: " + this->record_tekst_(this->spel_, this->rec_[this->spel_]);
    }
    t += "\n\nSTART = NOG EEN KEER  ·  MENU = ANDER SPEL";
    zet_tekst(this->ui_.ov_tekst, t);
    zichtbaar(this->ui_.ov, true);
    zet_tekst(this->ui_.start_t, "START");
    if (nieuw)
      this->geluid.speel({{784, 90}, {988, 90}, {1175, 90}, {1568, 220}});
    else
      this->geluid.speel({{660, 120}, {494, 120}, {330, 260}});
  }
  void hud_() {
    char b[64];
    switch (this->spel_) {
      case SONDE:
        snprintf(b, sizeof(b), "PUNTEN %d  ·  TIJD %d", this->punten_, (int) ceilf(this->tijd_over_));
        break;
      case KANAAL:
        snprintf(b, sizeof(b), "AFSTAND %d M", (int) (this->d_ / 10));
        break;
      case REACTOR: {
        int g = (int) (this->groen_ * 10);
        snprintf(b, sizeof(b), "GROEN %d,%d S  ·  LAST %d %%", g / 10, g % 10, (int) (this->last_ * 100));
        break;
      }
      case SIGNAAL:
        snprintf(b, sizeof(b), "PUNTEN %d  ·  SCHILDEN %d", this->punten_, std::max(0, this->schild_));
        break;
      case DOBBEL: {
        bool rolt = false;
        int som = 0;
        for (int i = 0; i < this->n_st_; i++) {
          rolt |= this->st_[i].rolt;
          som += this->st_[i].oog;
        }
        if (rolt || this->hd_.schudt)
          snprintf(b, sizeof(b), "ROLLEN...");
        else if (!this->dob_melding_.empty())
          snprintf(b, sizeof(b), "SOM %d  ·  %s", som, this->dob_melding_.c_str());
        else
          snprintf(b, sizeof(b), "SOM %d", som);
        break;
      }
      case ORAKEL:
        snprintf(b, sizeof(b), "%s", this->ork_fase_ == 1 ? "ANALYSEREN..." : "SCHUD VOOR ANTWOORD");
        break;
      case ZWEEF: {
        int z = (int) (this->zin_ * 10);
        snprintf(b, sizeof(b), "IN VENSTER %d,%d S  ·  TIJD %d", z / 10, z % 10,
                 std::max(0, (int) ceilf(60 - this->t_spel_)));
        break;
      }
      case DUEL:
        snprintf(b, sizeof(b), "LINKS %d : %d RECHTS", this->du_score_[0], this->du_score_[1]);
        break;
      case TOON:
        snprintf(b, sizeof(b), "RONDE %d/5  ·  TOTAAL %d", std::max(1, this->tt_ronde_), this->tt_totaal_);
        break;
      default: {
        if (this->wj_fase_ == 2) {
          int z = (int) (this->wj_t_ * 10);
          snprintf(b, sizeof(b), "ZOEKEN  ·  %d,%d S", z / 10, z % 10);
        } else if (!std::isnan(this->wj_mid_)) {
          snprintf(b, sizeof(b), "MIDDEN %.1f °C", this->wj_mid_);
          komma(b);
        } else {
          snprintf(b, sizeof(b), "CAMERA START...");
        }
        break;
      }
    }
    if (this->hud_tekst_ != b) {
      this->hud_tekst_ = b;
      zet_tekst(this->ui_.hud, b);
    }
  }
  bool begin_(Pix &px) { return this->achter_.begin(px, this->spel_); }
  void bewaar_(Pix &px) { this->achter_.bewaar(px, this->spel_); }
  void teken_() {
    Pix px(this->ui_.doek);
    if (!px.ok())
      return;
    switch (this->spel_) {
      case SONDE: this->teken_sonde_(px); break;
      case KANAAL: this->teken_kanaal_(px); break;
      case REACTOR: this->teken_reactor_(px); break;
      case SIGNAAL: this->teken_signaal_(px); break;
      case DOBBEL: this->teken_dobbel_(px); break;
      case ORAKEL: this->teken_orakel_(px); break;
      case ZWEEF: this->teken_zweef_(px); break;
      case DUEL: this->teken_duel_(px); break;
      case TOON: this->teken_toon_(px); break;
      default: this->teken_warmte_(px); break;
    }
    lv_obj_invalidate(this->ui_.doek);
  }

  // ================================================================ 9 TOONTREFFER (speaker, then microphone)
  static const char *noot_naam_(float hz) {
    static const char *const NM[12] = {"A", "A#", "B", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#"};
    int n = (int) lroundf(12 * log2f(hz / 440.0f));
    return NM[((n % 12) + 12) % 12];
  }
  void start_toon_() {
    this->tt_fase_ = 0;
    this->tt_ronde_ = 0;
    this->tt_totaal_ = 0;
    this->tt_cent_ = NAN;
  }
  void herhaal_toon_() {
    if (this->tt_fase_ != 2)
      return;
    this->geluid.mic_modus(false);
    this->geluid.speel({{this->tt_ref_, 1100}});
    this->tt_fase_ = 1;
    this->tt_t_ = 0;
    this->tt_meet_ = this->tt_raak_ = 0;
  }
  void volgende_ronde_() {
    static const float NOTEN[] = {196.0f, 220.0f, 246.9f, 261.6f, 293.7f, 329.6f, 349.2f, 392.0f};
    this->tt_ref_ = NOTEN[rnd_int(8)];
    this->tt_ronde_++;
    this->geluid.mic_modus(false);
    this->geluid.speel({{this->tt_ref_, 1100}});
    this->tt_fase_ = 1;
    this->tt_t_ = 0;
    this->tt_meet_ = this->tt_raak_ = 0;
    this->tt_cent_ = NAN;
  }
  void stap_toon_(float dt) {
    this->tt_t_ += dt;
    char b[64];
    switch (this->tt_fase_) {
      case 1:  // the note sounds
        snprintf(b, sizeof(b), "LUISTER: %s", noot_naam_(this->tt_ref_));
        this->groot_(b);
        if (this->tt_t_ > 1.3f) {
          this->geluid.mic_modus(true);
          this->tt_fase_ = 2;
          this->tt_t_ = 0;
          this->tt_meet_t_ = 0;
        }
        break;
      case 2:  // sing it back (3 s)
        snprintf(b, sizeof(b), "ZING: %s", noot_naam_(this->tt_ref_));
        this->groot_(b);
        this->tt_meet_t_ += dt;
        if (this->tt_t_ > 0.3f && this->tt_meet_t_ >= 0.1f) {
          this->tt_meet_t_ = 0;
          float hz = this->mic.toonhoogte();
          this->tt_hz_ = hz;
          this->tt_meet_++;
          if (hz > 0) {
            float c = 1200 * log2f(hz / this->tt_ref_);
            while (c > 600)
              c -= 1200;
            while (c < -600)
              c += 1200;
            this->tt_cent_ = c;
            if (fabsf(c) < 30)
              this->tt_raak_++;
          } else {
            this->tt_cent_ = NAN;
          }
        }
        if (this->tt_t_ > 3.3f) {
          int punten = this->tt_meet_ ? (int) (100.0f * this->tt_raak_ / this->tt_meet_ + 0.5f) : 0;
          this->tt_totaal_ += punten;
          this->geluid.mic_modus(false);
          snprintf(b, sizeof(b), "RONDE %d: %d PUNTEN", this->tt_ronde_, punten);
          this->groot_(b);
          this->geluid.speel({{punten >= 50 ? 1568.0f : 523.0f, 120}});
          this->tt_fase_ = 3;
          this->tt_t_ = 0;
        }
        break;
      case 3:  // result of the round
        if (this->tt_t_ > 1.8f) {
          if (this->tt_ronde_ < 5)
            this->volgende_ronde_();
          else
            this->einde_("UITSLAG");
        }
        break;
      default:
        break;
    }
  }
  void teken_toon_(Pix &px) {
    px.vul(k565(ZW));
    // tuner arc -100..+100 cent, green zone ±30
    float cx = px.w / 2.0f, cy = 214, r = 120;
    px.boog(cx, cy, r, 14, PI_F * 0.15f, PI_F * 0.85f, k565(DONKER));
    float z = 30.0f / 100 * PI_F * 0.35f;
    px.boog(cx, cy, r, 14, PI_F / 2 - z, PI_F / 2 + z, k565(GR));
    if (this->tt_fase_ == 2 && !std::isnan(this->tt_cent_)) {
      float c = std::max(-100.0f, std::min(100.0f, this->tt_cent_));
      float a = PI_F / 2 - c / 100 * PI_F * 0.35f;
      px.lijn(cx, cy, cx + cosf(a) * (r + 6), cy - sinf(a) * (r + 6), 3, k565(fabsf(c) < 30 ? GR : OR));
    }
    px.schijf(cx, cy, 10, k565(LI));
    for (int i = 0; i < 5; i++)  // rounds
      px.schijf(cx - 150 + i * 22, 236, 6, k565(i < this->tt_ronde_ ? PE : DONKER));
  }

  // ================================================================ 4 DOBBELBAK
  static constexpr int STRIP = 36;  // bottom strip with the 1..6 choice
  static constexpr float ZIJDE = 54;
  int veld_h_() const { return this->H - STRIP; }
  void start_dobbel_() {
    this->leg_neer_();
    this->dob_melding_ = "";
    this->gerold_ = false;
  }
  void leg_neer_() {
    // one row up to 4 dice, two rows (3 + 3, 3 + 2) above that
    int per_rij = this->n_st_ <= 4 ? this->n_st_ : 3;
    int rijen = (this->n_st_ + per_rij - 1) / per_rij;
    for (int i = 0; i < MAX_ST; i++) {
      Steen &s = this->st_[i];
      s = Steen{};
      int rij = i / per_rij, in_rij = std::min(per_rij, this->n_st_ - rij * per_rij);
      float stap = 82;
      s.x = this->W / 2.0f + ((i % per_rij) - (in_rij - 1) / 2.0f) * stap;
      s.y = this->veld_h_() / 2.0f + (rij - (rijen - 1) / 2.0f) * 76;
      s.a = rnd(-0.25f, 0.25f);
      s.oog = 1 + rnd_int(6);
    }
  }
  void werp_(float kracht) {
    bool iets = false;
    for (int i = 0; i < this->n_st_; i++) {
      Steen &s = this->st_[i];
      if (s.vast)
        continue;
      float a = rnd(0, 2 * PI_F), v = rnd(260, 420) * (0.7f + std::min(kracht, 1.5f));
      s.vx = cosf(a) * v;
      s.vy = sinf(a) * v;
      s.va = rnd(-9, 9);
      s.rolt = true;
      s.wissel = 0;
      iets = true;
    }
    if (iets) {
      this->gerold_ = true;
      this->dob_melding_ = "";
      this->geluid.speel({{520, 25}, {0, 15}, {780, 25}});
    }
  }
  void stap_dobbel_(float dt) {
    this->klik_t_ -= dt;
    if (this->hd_.schudt) {  // rattle in the hand
      this->rammel_t_ -= dt;
      for (int i = 0; i < this->n_st_; i++) {
        Steen &s = this->st_[i];
        if (s.vast)
          continue;
        s.x += rnd(-3, 3);
        s.y += rnd(-3, 3);
        s.a += rnd(-0.25f, 0.25f);
        if (rnd() < dt * 12)
          s.oog = 1 + rnd_int(6);
      }
      if (this->rammel_t_ <= 0) {
        this->geluid.speel({{rnd(1100, 1700), 12}});
        this->rammel_t_ = rnd(0.08f, 0.14f);
      }
    }
    if (this->geschud_)
      this->werp_(this->hd_.schud_kracht);
    const float R = 30, VH = this->veld_h_();
    bool rolt = false;
    for (int i = 0; i < this->n_st_; i++) {
      Steen &s = this->st_[i];
      if (!s.rolt)
        continue;
      rolt = true;
      s.x += s.vx * dt;
      s.y += s.vy * dt;
      s.a += s.va * dt;
      float d = 1 - 2.0f * dt;
      s.vx *= d;
      s.vy *= d;
      s.va *= 1 - 2.5f * dt;
      float v = hypotf(s.vx, s.vy);
      if (v > 1) {  // rolling friction
        float nv = std::max(0.0f, v - 90 * dt);
        s.vx *= nv / v;
        s.vy *= nv / v;
      }
      bool bots = false;
      if (s.x < R) {
        s.x = R;
        s.vx = fabsf(s.vx) * 0.55f;
        bots = true;
      }
      if (s.x > this->W - R) {
        s.x = this->W - R;
        s.vx = -fabsf(s.vx) * 0.55f;
        bots = true;
      }
      if (s.y < R) {
        s.y = R;
        s.vy = fabsf(s.vy) * 0.55f;
        bots = true;
      }
      if (s.y > VH - R) {
        s.y = VH - R;
        s.vy = -fabsf(s.vy) * 0.55f;
        bots = true;
      }
      if (bots) {
        s.va += rnd(-4, 4);
        if (v > 90 && this->klik_t_ <= 0) {
          this->geluid.speel({{rnd(1700, 2300), 14}});
          this->klik_t_ = 0.05f;
        }
      }
      s.wissel -= dt;
      if (v > 50 && s.wissel <= 0) {
        s.oog = 1 + rnd_int(6);
        s.wissel = 0.05f + (1 - std::min(v, 400.0f) / 400) * 0.12f;
      }
      if (v < 20 && fabsf(s.va) < 0.6f) {
        s.rolt = false;
        s.vx = s.vy = s.va = 0;
      }
    }
    // dice bump into each other (held dice do not move)
    for (int i = 0; i < this->n_st_; i++)
      for (int j = i + 1; j < this->n_st_; j++) {
        Steen &a = this->st_[i], &b = this->st_[j];
        float dx = b.x - a.x, dy = b.y - a.y, d = hypotf(dx, dy);
        const float MIN = 56;
        if (d >= MIN || d < 0.01f)
          continue;
        float nx = dx / d, ny = dy / d, over = MIN - d;
        bool ma = !a.vast, mb = !b.vast;
        if (!ma && !mb)
          continue;
        float wa = ma && mb ? 0.5f : (ma ? 1.0f : 0.0f), wb = 1 - wa;
        a.x -= nx * over * wa;
        a.y -= ny * over * wa;
        b.x += nx * over * wb;
        b.y += ny * over * wb;
        float vn = (a.vx - b.vx) * nx + (a.vy - b.vy) * ny;
        if (vn > 0) {
          if (ma && mb) {
            a.vx -= vn * nx;
            a.vy -= vn * ny;
            b.vx += vn * nx;
            b.vy += vn * ny;
          } else if (ma) {
            a.vx -= 1.6f * vn * nx;
            a.vy -= 1.6f * vn * ny;
          } else {
            b.vx += 1.6f * vn * nx;
            b.vy += 1.6f * vn * ny;
          }
          if (ma)
            a.rolt = true;
          if (mb)
            b.rolt = true;
        }
      }
    if (this->gerold_ && !rolt && !this->hd_.schudt) {
      this->gerold_ = false;
      this->uitslag_dobbel_();
    }
  }
  void uitslag_dobbel_() {
    int n = this->n_st_, o[MAX_ST], som = 0;
    for (int i = 0; i < n; i++) {
      o[i] = this->st_[i].oog;
      som += o[i];
    }
    std::sort(o, o + n);
    bool gelijk = n >= 2, straat = n >= 4;
    for (int i = 1; i < n; i++) {
      gelijk &= o[i] == o[0];
      straat &= o[i] == o[i - 1] + 1;
    }
    if (gelijk) {
      this->dob_melding_ = "ALLEMAAL GELIJK!";
      this->geluid.speel({{784, 80}, {988, 80}, {1175, 80}, {1568, 80}, {1976, 200}});
    } else if (straat) {
      this->dob_melding_ = "STRAAT!";
      this->geluid.speel({{988, 90}, {1319, 90}, {1760, 180}});
    } else if (n == 1 && o[0] == 6) {
      this->dob_melding_ = "ZES!";
      this->geluid.speel({{1319, 60}, {1760, 120}});
    } else {
      this->dob_melding_ = "";
      this->geluid.speel({{1047, 50}});
    }
    (void) som;
  }
  void tik_dobbel_(int x, int y) {
    bool rolt = false;
    for (int i = 0; i < this->n_st_; i++)
      rolt |= this->st_[i].rolt;
    if (y >= this->veld_h_()) {  // choice 1..5
      int i = this->strip_index_(x);
      if (i >= 0 && !rolt && i + 1 != this->n_st_) {
        this->n_st_ = i + 1;
        nvs_schrijf("dbn", this->n_st_);
        this->leg_neer_();
        this->dob_melding_ = "";
        this->klik();
      }
      return;
    }
    int best = -1;
    float bd = 40;
    for (int i = 0; i < this->n_st_; i++) {
      float d = hypotf(this->st_[i].x - x, this->st_[i].y - y);
      if (d < bd) {
        bd = d;
        best = i;
      }
    }
    if (best >= 0 && !this->st_[best].rolt) {
      this->st_[best].vast = !this->st_[best].vast;
      this->geluid.speel({{this->st_[best].vast ? 1500.0f : 1000.0f, 30}});
    }
  }
  int strip_index_(int x) const {
    const int pw = 52, gap = 8, x0 = (this->W - (MAX_ST * pw + (MAX_ST - 1) * gap)) / 2;
    for (int i = 0; i < MAX_ST; i++)
      if (x >= x0 + i * (pw + gap) - gap / 2 && x < x0 + i * (pw + gap) + pw + gap / 2)
        return i;
    return -1;
  }
  void teken_steen_(Pix &px, const Steen &s) {
    static const int8_t OGEN[7][7][2] = {
        {},
        {{0, 0}},
        {{-1, -1}, {1, 1}},
        {{-1, -1}, {0, 0}, {1, 1}},
        {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}},
        {{-1, -1}, {1, -1}, {0, 0}, {-1, 1}, {1, 1}},
        {{-1, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {1, 1}},
    };
    const float h = ZIJDE / 2, rc = 9, pr = 5.2f, pp = h * 0.52f;
    float ca = cosf(s.a), sa = sinf(s.a);
    uint16_t lijf = k565(s.vast ? 0xE6D8FF : PE), rand = k565(s.vast ? LI : 0xC89A70), oog = k565(0x1A1020),
             schaduw = k565(0x101018);
    int b = (int) (h * 1.45f) + 3;
    // shadow
    px.schijf(s.x + 4, s.y + 5, h * 1.05f, schaduw);
    for (int yy = -b; yy <= b; yy++) {
      int y = (int) s.y + yy;
      if (y < 0 || y >= px.h)
        continue;
      for (int xx = -b; xx <= b; xx++) {
        int x = (int) s.x + xx;
        if (x < 0 || x >= px.w)
          continue;
        float dx = x - s.x, dy = y - s.y;
        float u = dx * ca + dy * sa, v = -dx * sa + dy * ca;
        float qx = fabsf(u) - (h - rc), qy = fabsf(v) - (h - rc);
        float rr;
        if (qx <= 0 || qy <= 0)
          rr = std::max(qx, qy) - rc;
        else
          rr = sqrtf(qx * qx + qy * qy) - rc;
        if (rr > 0)
          continue;
        uint16_t k = rr > (s.vast ? -4.0f : -2.5f) ? rand : lijf;
        for (int i = 0; i < s.oog; i++) {
          float ox = OGEN[s.oog][i][0] * pp, oy = OGEN[s.oog][i][1] * pp;
          if ((u - ox) * (u - ox) + (v - oy) * (v - oy) < pr * pr) {
            k = (s.oog == 1) ? k565(RD) : oog;
            break;
          }
        }
        px.p[y * px.s + x] = k;
      }
    }
  }
  void teken_dobbel_(Pix &px) {
    if (!this->begin_(px)) {
      px.vul(k565(0x14141E));
      int vh = this->veld_h_();
      for (int y = 0; y < vh; y += 4)  // felt texture
        for (int x = (y / 4) % 2 * 2; x < px.w; x += 4)
          px.zet(x, y, k565(0x1A1A28));
      px.blok(0, vh, px.w, 2, k565(DONKER));
      this->bewaar_(px);
    }
    // choice 1..5 (pills with dots)
    const int pw = 52, gap = 8, x0 = (px.w - (MAX_ST * pw + (MAX_ST - 1) * gap)) / 2, y0 = this->veld_h_() + 6, ph = STRIP - 10;
    for (int i = 0; i < MAX_ST; i++) {
      bool sel = i + 1 == this->n_st_;
      int x = x0 + i * (pw + gap);
      px.pil(x, y0, pw, ph, ph / 2, k565(sel ? LI : DONKER));
      for (int d = 0; d <= i; d++)
        px.schijf(x + pw / 2.0f + (d - i / 2.0f) * 7.5f, y0 + ph / 2.0f, 3, k565(sel ? ZW : GRIJS));
    }
    // dice: rolling ones on top
    for (int pass = 0; pass < 2; pass++)
      for (int i = 0; i < this->n_st_; i++)
        if (this->st_[i].rolt == (pass == 1))
          this->teken_steen_(px, this->st_[i]);
  }

  // ================================================================ 5 ORAKEL
  void start_orakel_() {
    this->ork_fase_ = 0;
    this->ork_t_ = 0;
    for (int i = 0; i < 40; i++) {
      this->pa_[i] = rnd(0, 2 * PI_F);
      this->pr_[i] = rnd(40, 115);
      this->ps_[i] = rnd(0.3f, 1.2f) * (rnd() < 0.5f ? -1 : 1);
    }
  }
  void vraag_() {
    if (this->ork_fase_ == 1)
      return;
    this->ork_fase_ = 1;
    this->ork_t_ = 0;
    this->groot_("");
    this->geluid.speel({{523, 70}, {659, 70}, {784, 70}, {1047, 70}, {784, 70}, {1047, 120}});
  }
  void stap_orakel_(float dt) {
    this->ork_t_ += dt;
    if (this->geschud_)
      this->vraag_();
    float snel = this->ork_fase_ == 1 ? 5.0f : 1.0f;
    for (int i = 0; i < 40; i++) {
      this->pa_[i] += this->ps_[i] * dt * snel;
      if (this->hd_.schudt)
        this->pr_[i] = std::max(20.0f, std::min(120.0f, this->pr_[i] + rnd(-8, 8)));
      else if (this->ork_fase_ == 1)
        this->pr_[i] += (30 - this->pr_[i]) * dt * 1.5f;  // converge while thinking
      else if (this->pr_[i] < 40)
        this->pr_[i] += (rnd(60, 115) - this->pr_[i]) * dt;
    }
    if (this->ork_fase_ == 1 && this->ork_t_ > 1.8f) {
      int k;
      do
        k = rnd_int(N_ANTWOORD);
      while (k == this->ork_laatst_ && N_ANTWOORD > 1);
      this->ork_laatst_ = k;
      this->ork_fase_ = 2;
      this->ork_t_ = 0;
      this->groot_(ORAKEL_ANTWOORD[k]);
      this->geluid.speel({{1568, 90}, {2093, 200}});
    }
  }
  void teken_orakel_(Pix &px) {
    if (!this->begin_(px)) {
      px.vul(k565(ZW));
      float cx = px.w / 2.0f, cy = px.h / 2.0f;
      for (float r : {50.0f, 85.0f, 120.0f})
        px.ring(cx, cy, r, 1.2f, k565(DONKER));
      this->bewaar_(px);
    }
    float cx = px.w / 2.0f, cy = px.h / 2.0f, t = esphome::millis() / 1000.0f;
    for (int i = 0; i < 40; i++) {
      uint32_t k = i % 3 == 0 ? BL : (i % 3 == 1 ? LI : PE);
      px.schijf(cx + cosf(this->pa_[i]) * this->pr_[i], cy + sinf(this->pa_[i]) * this->pr_[i] * 0.8f,
                i % 4 == 0 ? 3.0f : 2.0f, k565(k));
    }
    float puls = 0.5f + 0.5f * sinf(t * (this->ork_fase_ == 1 ? 12 : 3));
    uint32_t oogk = this->ork_fase_ == 2 ? GR : (this->ork_fase_ == 1 ? GE : LI);
    px.ring(cx, cy, 20 + 4 * puls, 3, k565(oogk));
    px.schijf(cx, cy, 8 + 2 * puls, k565(WIT));
  }

  // ================================================================ 6 ZWEEFSONDE (microphone)
  void start_zweef_() {
    this->zy_ = 0.1f;
    this->zv_ = 0;
    this->zin_ = 0;
    this->adem_ = 0;
    this->zf1_ = rnd(0, 2 * PI_F);
    this->zf2_ = rnd(0, 2 * PI_F);
    this->zc_ = 0.5f;
    this->zh_ = 0.16f;
    for (int i = 0; i < SPOOR; i++) {
      this->spoor_y_[i] = this->zy_;
      this->spoor_c_[i] = 0.5f;
      this->spoor_h_[i] = 0.16f;
    }
    this->spoor_i_ = 0;
  }
  void stap_zweef_(float dt) {
    float db = this->mic.niveau_db();
    float s = std::max(0.0f, std::min(1.0f, (db - (this->ruis_db_ + 6)) / 22.0f));
    this->adem_ += (s - this->adem_) * std::min(1.0f, dt * 10);
    this->zv_ += (this->adem_ * 2.4f - 0.9f) * dt;
    this->zv_ *= 1 - 1.6f * dt;
    this->zy_ += this->zv_ * dt;
    if (this->zy_ < 0) {
      this->zy_ = 0;
      this->zv_ = std::max(0.0f, this->zv_);
    }
    if (this->zy_ > 1) {
      this->zy_ = 1;
      this->zv_ = std::min(0.0f, this->zv_);
    }
    float t = this->t_spel_;
    float amp = std::min(0.36f, 0.2f + t * 0.003f);
    this->zc_ = 0.5f + amp * (0.65f * sinf(0.45f * t + this->zf1_) + 0.35f * sinf(1.3f * t + this->zf2_));
    this->zh_ = std::max(0.07f, 0.16f - t * 0.0015f);
    if (fabsf(this->zy_ - this->zc_) < this->zh_)
      this->zin_ += dt;
    this->spoor_y_[this->spoor_i_] = this->zy_;
    this->spoor_c_[this->spoor_i_] = this->zc_;
    this->spoor_h_[this->spoor_i_] = this->zh_;
    this->spoor_i_ = (this->spoor_i_ + 1) % SPOOR;
    if (t >= 60)
      this->einde_("TIJD OM");
  }
  void teken_zweef_(Pix &px) {
    px.vul(k565(ZW));
    const int x_nu = (int) (px.w * 0.66f), my = 10, hh = px.h - 2 * my;
    auto ypx = [&](float v) { return my + (1 - v) * hh; };
    // history: window (lilac) and probe trace, scrolling left
    for (int i = 0; i < SPOOR; i++) {
      int k = (this->spoor_i_ + i) % SPOOR;
      int x = x_nu - (SPOOR - 1 - i) * 2;
      int y0 = (int) ypx(this->spoor_c_[k] + this->spoor_h_[k]), y1 = (int) ypx(this->spoor_c_[k] - this->spoor_h_[k]);
      for (int y = y0; y <= y1; y++) {
        px.zet(x, y, k565(0x3A2A4A));
        px.zet(x + 1, y, k565(0x3A2A4A));
      }
      bool in = fabsf(this->spoor_y_[k] - this->spoor_c_[k]) < this->spoor_h_[k];
      px.blok(x, (int) ypx(this->spoor_y_[k]) - 1, 2, 3, k565(in ? GR : BL));
    }
    // current window as LCARS brackets
    int y0 = (int) ypx(this->zc_ + this->zh_), y1 = (int) ypx(this->zc_ - this->zh_);
    px.pil(x_nu - 6, y0 - 4, 50, 6, 3, k565(LI));
    px.pil(x_nu - 6, y1 - 1, 50, 6, 3, k565(LI));
    px.blok(x_nu + 40, y0 - 4, 6, y1 - y0 + 9, k565(LI));
    bool in = fabsf(this->zy_ - this->zc_) < this->zh_;
    px.schijf(x_nu + 1, ypx(this->zy_), 9, k565(in ? GR : BL));
    px.schijf(x_nu - 2, ypx(this->zy_) - 3, 3, k565(WIT));
    // breath meter
    int bh = (int) (hh * this->adem_);
    px.blok(px.w - 22, my, 14, hh, k565(DONKER));
    px.blok(px.w - 22, my + hh - bh, 14, bh, k565(GE));
  }

  // ================================================================ 7 DUEL
  void start_duel_() {
    this->du_score_[0] = this->du_score_[1] = 0;
    this->du_fase_ = 0;
    this->du_t_ = 0;
    this->du_best_ = 0;
    this->du_winnaar_ = -1;
  }
  void stap_duel_(float dt) {
    this->du_t_ += dt;
    switch (this->du_fase_) {
      case 0:
        this->groot_("KLAAR?");
        if (this->du_t_ > 1.2f) {
          this->du_fase_ = 1;
          this->du_t_ = 0;
          this->du_wacht_ = rnd(1.5f, 4.5f);
          this->groot_("WACHT...");
        }
        break;
      case 1:
        if (this->du_t_ >= this->du_wacht_) {
          this->du_fase_ = 2;
          this->du_t_ = 0;
          this->du_nu_ms_ = esphome::millis();
          this->du_winnaar_ = -1;
          this->groot_("NU!");
          this->geluid.speel({{1760, 160}});
        }
        break;
      case 2:
        if (this->du_t_ > 3) {
          this->groot_("TE LAAT. GEEN PUNT.");
          this->du_fase_ = 3;
          this->du_t_ = 0;
        }
        break;
      default:
        if (this->du_t_ > 1.8f) {
          if (this->du_score_[0] >= 5 || this->du_score_[1] >= 5) {
            this->einde_(this->du_score_[0] >= 5 ? "LINKS WINT!" : "RECHTS WINT!");
            return;
          }
          this->du_fase_ = 0;
          this->du_t_ = 0;
        }
        break;
    }
  }
  void tik_duel_(int x) {
    int kant = x < this->W / 2 ? 0 : 1;
    const char *naam[2] = {"LINKS", "RECHTS"};
    char b[64];
    if (this->du_fase_ == 1) {  // too early
      this->du_score_[1 - kant]++;
      snprintf(b, sizeof(b), "%s TE VROEG!\nPUNT VOOR %s", naam[kant], naam[1 - kant]);
      this->groot_(b);
      this->geluid.speel({{220, 220}});
      this->du_winnaar_ = 1 - kant;
      this->du_fase_ = 3;
      this->du_t_ = 0;
    } else if (this->du_fase_ == 2) {
      int ms = (int) (esphome::millis() - this->du_nu_ms_);
      this->du_score_[kant]++;
      if (this->du_best_ == 0 || ms < this->du_best_)
        this->du_best_ = ms;
      snprintf(b, sizeof(b), "%s: %d MS", naam[kant], ms);
      this->groot_(b);
      this->geluid.speel({{1319, 60}, {1760, 100}});
      this->du_winnaar_ = kant;
      this->du_fase_ = 3;
      this->du_t_ = 0;
    }
  }
  void teken_duel_(Pix &px) {
    bool nu = this->du_fase_ == 2;
    int hw = px.w / 2;
    uint32_t kl = nu ? BL : (this->du_fase_ == 3 && this->du_winnaar_ == 0 ? 0x30306A : 0x16163A);
    uint32_t kr = nu ? LI : (this->du_fase_ == 3 && this->du_winnaar_ == 1 ? 0x5A305A : 0x2A1430);
    px.blok(0, 0, hw - 2, px.h, k565(kl));
    px.blok(hw + 2, 0, px.w - hw - 2, px.h, k565(kr));
    px.blok(hw - 2, 0, 4, px.h, k565(ZW));
    // big scores (7-segment pills), low in each half so the text in the middle stays free
    uint16_t aan = k565(nu ? ZW : WIT), uit = k565(nu ? meng(BL, ZW, 0.3f) : 0x202030);
    segment_cijfer(px, hw / 2 - 26, px.h - 92, 52, 80, 10, std::min(9, this->du_score_[0]), aan,
                   nu ? k565(meng(BL, ZW, 0.25f)) : uit);
    segment_cijfer(px, hw + hw / 2 - 26, px.h - 92, 52, 80, 10, std::min(9, this->du_score_[1]), aan,
                   nu ? k565(meng(LI, ZW, 0.25f)) : uit);
  }

  // ================================================================ 8 WARMTEJACHT (thermal camera)
  void start_warmte_() {
    this->wj_fase_ = 0;
    this->wj_t_ = 0;
    this->wj_raak_ = 0;
    this->wj_piep_ = 0;
    this->wj_melding_t_ = 0;
  }
  bool meet_warmte_() {
    if (this->mlx_ == nullptr || !this->mlx_->ready())
      return false;
    const float *t = this->mlx_->temps();
    float m = 0, g = 0;
    for (int r = 10; r < 14; r++)
      for (int c = 14; c < 18; c++)
        m += t[r * 32 + c];
    for (int i = 0; i < 768; i++)
      g += t[i];
    this->wj_mid_ = m / 16;
    this->wj_gem_ = g / 768;
    return true;
  }
  void warmte_knop_() {
    char b[96];
    if (this->wj_fase_ == 0) {
      if (std::isnan(this->wj_mid_))
        return;
      if (this->wj_mid_ - this->wj_gem_ < 2.0f) {
        this->groot_("TE KOUD.\nKIES IETS DAT DUIDELIJK WARMER IS DAN DE KAMER.");
        this->wj_melding_t_ = 2.5f;
        this->geluid.speel({{330, 150}});
        return;
      }
      this->wj_doel_ = this->wj_mid_;
      this->wj_omg_ = this->wj_gem_;
      this->wj_fase_ = 1;
      // decimal comma only in the number (komma() on the whole text would also turn M.A.R.S. into M,A,R,S,)
      snprintf(b, sizeof(b), "%.1f", this->wj_doel_);
      komma(b);
      this->groot_(std::string("VASTGELEGD: ") + b + " °C\nGEEF M.A.R.S. AAN DE ZOEKER\nEN TIK ZOEK");
      zet_tekst(this->ui_.start_t, "ZOEK");
      this->geluid.speel({{1047, 80}, {1568, 120}});
    } else if (this->wj_fase_ == 1) {
      this->wj_fase_ = 2;
      this->wj_t_ = 0;
      this->wj_raak_ = 0;
      this->groot_("");
      zet_tekst(this->ui_.start_t, "OP-\nGEVEN");
      this->geluid.speel({{880, 80}});
    } else {
      this->einde_("OPGEGEVEN", false);
    }
  }
  void stap_warmte_(float dt) {
    bool ok = this->meet_warmte_();
    if (this->wj_melding_t_ > 0) {
      this->wj_melding_t_ -= dt;
      if (this->wj_melding_t_ <= 0)
        this->groot_("");
    }
    if (!ok) {
      this->groot_(this->mlx_ == nullptr ? "GEEN WARMTECAMERA GEVONDEN" : "WARMTECAMERA START...");
      return;
    }
    if (this->wj_fase_ != 2)
      return;
    this->wj_t_ += dt;
    float bereik = std::max(2.0f, this->wj_doel_ - this->wj_omg_);
    float afw = fabsf(this->wj_mid_ - this->wj_doel_);
    this->wj_q_ = std::max(0.0f, std::min(1.0f, 1 - afw / bereik));
    this->wj_piep_ -= dt;
    if (this->wj_piep_ <= 0) {
      this->geluid.speel({{400 + this->wj_q_ * 1400, 40}});
      this->wj_piep_ = 1.1f - this->wj_q_ * 0.95f;
    }
    if (afw < std::max(0.8f, 0.15f * bereik))
      this->wj_raak_ += dt;
    else
      this->wj_raak_ = 0;
    if (this->wj_raak_ >= 1.0f) {
      this->einde_("GEVONDEN!");
      return;
    }
    if (this->wj_t_ > 180)
      this->einde_("TIJD OM", false);
  }
  void teken_warmte_(Pix &px) {
    px.vul(k565(ZW));
    float cx = px.w / 2.0f, cy = px.h / 2.0f;
    if (this->wj_fase_ == 0 && this->mlx_ != nullptr && this->mlx_->ready()) {
      const int iw = 320, ih = 240, x0 = (px.w - iw) / 2, y0 = (px.h - ih) / 2;
      float lo = this->mlx_->min_temp(), hi = std::max(lo + 5, this->mlx_->max_temp());
      this->mlx_->render_rgb565(px.p + y0 * px.s + x0, iw, ih, px.s, lo, hi, false, true);
      // aim mark = the 4x4 centre pixels that are measured
      px.ring(cx, cy, 22, 2, k565(WIT));
      px.blok((int) cx - 34, (int) cy, 10, 2, k565(WIT));
      px.blok((int) cx + 25, (int) cy, 10, 2, k565(WIT));
      px.blok((int) cx, (int) cy - 34, 2, 10, k565(WIT));
      px.blok((int) cx, (int) cy + 25, 2, 10, k565(WIT));
    } else if (this->wj_fase_ == 2) {
      // heat meter: arc + sonar rings, colder blue .. hot red
      float q = this->wj_q_;
      uint32_t k = q < 0.5f ? meng(BL, GE, q * 2) : meng(GE, RD, (q - 0.5f) * 2);
      float t = esphome::millis() / 1000.0f;
      for (int i = 0; i < 3; i++) {
        float f = fmodf(t * (0.6f + q * 1.6f) + i / 3.0f, 1.0f);
        px.ring(cx, cy + 30, 20 + f * 110, 2, k565(meng(k, ZW, f)));
      }
      px.boog(cx, cy + 60, 150, 16, 0, PI_F, k565(DONKER));
      px.boog(cx, cy + 60, 150, 16, PI_F * (1 - q), PI_F, k565(k));
      px.schijf(cx, cy + 30, 14 + q * 10, k565(k));
    }
  }

  // ================================================================ 0-3: original games (spel.h)
  void tik_signaal_(int x, int y) {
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
      this->effect_(x, y, GRIJS);
    }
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
