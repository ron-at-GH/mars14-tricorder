// M.A.R.S. 14 - guest mode (see __init__.py). Two OTA app slots: the one M.A.R.S. runs from is "home",
// the other one is the guest slot. An ESPHome OTA update of M.A.R.S. also lands in the free slot; after
// that M.A.R.S. simply runs from there and the old slot becomes the guest slot. Whether a file is already
// in the guest slot is decided by the build itself (ELF sha256 in the app descriptor), so that stays right.

#include "mars_gast.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <strings.h>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <sys/stat.h>

#include "esp_app_format.h"
#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"

#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::mars_gast {

static const char *const TAG = "mars_gast";
static const char *const NVS_NS = "mars_gast";
static const int MAX_APPS = 8;
static const size_t BLOK = 4096;

static std::string fout_tekst(const char *wat, esp_err_t e) { return std::string(wat) + " (" + esp_err_to_name(e) + ")"; }

static std::string desc_datum(const esp_app_desc_t &d) {
  // "Nov 30 2026" + "14:02:11" -> "30-11 14:02"
  static const char *const MND[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  int m = 0;
  for (int i = 0; i < 12; i++)
    if (strncmp(d.date, MND[i], 3) == 0) m = i + 1;
  char b[24];
  if (m > 0 && strlen(d.date) >= 6 && strlen(d.time) >= 5)
    snprintf(b, sizeof(b), "%.2s-%02d %.5s", d.date + 4, m, d.time);
  else
    snprintf(b, sizeof(b), "%.11s", d.date);
  if (b[0] == ' ') b[0] = '0';
  return b;
}

const esp_partition_t *MarsGast::gastvak_() const {
  // with two OTA slots the "next update" partition is simply the other one
  return esp_ota_get_next_update_partition(nullptr);
}

void MarsGast::zet_melding_(const std::string &m) {
  std::lock_guard<std::mutex> l(this->mu_);
  this->melding_ = m;
}

std::string MarsGast::melding() const {
  std::lock_guard<std::mutex> l(this->mu_);
  return this->melding_;
}

void MarsGast::deel(int helder_pct, int volume_stap) {
  nvs_handle_t h;
  if (nvs_open(NVS_NS, NVS_READWRITE, &h) == ESP_OK) {
    nvs_set_i32(h, "helder", helder_pct);
    nvs_set_i32(h, "volume", volume_stap);
    nvs_commit(h);
    nvs_close(h);
  }
}

void MarsGast::setup() {
  if (this->gast_) {
    ESP_LOGI(TAG, "guest program in %s; home (M.A.R.S.) in %s", esp_ota_get_running_partition()->label,
             this->gastvak_() ? this->gastvak_()->label : "?");
    return;
  }
  // did we come back from a guest program?
  nvs_handle_t h;
  if (nvs_open(NVS_NS, NVS_READWRITE, &h) == ESP_OK) {
    uint8_t gestart = 0;
    nvs_get_u8(h, "gestart", &gestart);
    if (gestart) {
      char naam[40] = "";
      size_t len = sizeof(naam);
      nvs_get_str(h, "naam", naam, &len);
      nvs_set_u8(h, "gestart", 0);
      nvs_commit(h);
      this->terug_ = true;
      const esp_partition_t *mis = esp_ota_get_last_invalid_partition();
      if (mis != nullptr && mis == this->gastvak_()) {
        // the bootloader rolled back: the guest was reset before it selected M.A.R.S. again
        this->zet_melding_(std::string(naam) + " STOPTE ZONDER TERUG-KNOP (HERSTART, UIT OF VASTGELOPEN)");
        ESP_LOGW(TAG, "back from %s by rollback (reset in the guest)", naam);
      } else {
        this->zet_melding_(std::string("TERUG VAN ") + naam + " · WELKOM TERUG IN M.A.R.S.");
        ESP_LOGI(TAG, "back from guest %s", naam);
      }
    }
    nvs_close(h);
  }
}

void MarsGast::dump_config() {
  const esp_partition_t *run = esp_ota_get_running_partition();
  esp_ota_img_states_t st = ESP_OTA_IMG_UNDEFINED;
  esp_ota_get_state_partition(run, &st);
  ESP_LOGCONFIG(TAG, "M.A.R.S. 14 guest mode (%s):\n  running: %s (state %d)\n  other slot: %s\n  apps: %s",
                this->gast_ ? "guest program" : "home", run->label, (int) st,
                this->gastvak_() ? this->gastvak_()->label : "none", this->map_.c_str());
}

void MarsGast::loop() {
  if (this->geschreven_.exchange(false)) {
    this->herstart_naar_(this->gastvak_(), this->bezig_naam_);
  }
  if (this->toestand_.load() == HERSTART && (int32_t) (millis() - this->herstart_op_) >= 0) {
    ESP_LOGI(TAG, "restarting into %s", esp_ota_get_boot_partition()->label);
    this->toestand_ = RUST;   // only once
    App.safe_reboot();        // settings are saved first
  }
}

// ---------------------------------------------------------------- reading the card
bool MarsGast::lees_kop_(const std::string &pad, Programma &a, uint8_t *sha32) {
  // image header (24) + first segment header (8) + app descriptor (256)
  uint8_t kop[sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t) + sizeof(esp_app_desc_t)];
  FILE *fp = fopen(pad.c_str(), "rb");
  if (fp == nullptr) {
    a.reden = "NIET TE LEZEN";
    return false;
  }
  size_t n = fread(kop, 1, sizeof(kop), fp);
  fclose(fp);
  if (n != sizeof(kop)) {
    a.reden = "TE KLEIN";
    return false;
  }
  esp_image_header_t ih;
  memcpy(&ih, kop, sizeof(ih));
  esp_app_desc_t d;
  memcpy(&d, kop + sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t), sizeof(d));
  if (ih.magic != ESP_IMAGE_HEADER_MAGIC) {
    a.reden = "GEEN PROGRAMMA";
    return false;
  }
  if (ih.chip_id != ESP_CHIP_ID_ESP32S3) {
    a.reden = "NIET VOOR ESP32-S3";
    return false;
  }
  if (d.magic_word != ESP_APP_DESC_MAGIC_WORD) {
    a.reden = "FACTORY.BIN? NEEM .OTA.BIN";   // a factory image starts with the bootloader
    return false;
  }
  a.project = std::string(d.project_name, strnlen(d.project_name, sizeof(d.project_name)));
  a.datum = desc_datum(d);
  memcpy(sha32, d.app_elf_sha256, 32);
  return true;
}

// known guest programs (firmware/gast): ESPHome node name -> tile
struct BekendeGast {
  const char *project, *titel, *uitleg;
  uint32_t kleur;
};
static const BekendeGast BEKEND[] = {
    {"mars-modi", "MODI", "SPELLEN · WACHTPOST · WACHTER · LAB", 0xFFCC99},
    {"mars-spel", "SPELLETJESBOX", "10 SPELLEN: KANTELEN, SCHUDDEN, BLAZEN", 0xCC99CC},
    {"mars-wacht", "WACHTPOST", "KLOK · WEKKER · KUBUSTIMER · WEER", 0xFFCC66},
    {"mars-wachter", "WACHTER", "LASERSTRAAL · BEWEGING · WARMTE · LOGBOEK", 0xCC6666},
    {"mars-lab", "LAB", "DRAAIEN · SLINGER · ZINGEN · KLAPPEN · KUNST", 0x66CC66},
    {"mars-gast-b", "PROGRAMMA B", "TESTPROGRAMMA VAN DE GASTMODUS", 0x9999FF},
};

// optional <NAME>.TXT next to the .BIN: title / explanation / colour (RRGGBB)
static void lees_meta(const std::string &pad_bin, Programma &a) {
  int n = 0;
  for (const auto &b : BEKEND) {
    if (a.project == b.project) {
      a.titel = b.titel;
      a.uitleg = b.uitleg;
      a.kleur = b.kleur;
      a.volgorde = n;
      break;
    }
    n++;
  }
  std::string txt = pad_bin.substr(0, pad_bin.size() - 4) + ".TXT";
  FILE *f = fopen(txt.c_str(), "r");
  if (f != nullptr) {
    char r[3][96] = {};
    for (int i = 0; i < 3 && fgets(r[i], sizeof(r[i]), f) != nullptr; i++) {
      size_t l = strlen(r[i]);
      while (l > 0 && (r[i][l - 1] == '\n' || r[i][l - 1] == '\r')) r[i][--l] = 0;
    }
    fclose(f);
    if (r[0][0]) a.titel = r[0];
    if (r[1][0]) a.uitleg = r[1];
    if (r[2][0]) a.kleur = strtoul(r[2], nullptr, 16) & 0xFFFFFF;
  }
  if (a.titel.empty()) a.titel = a.naam.substr(0, a.naam.size() - 4);
  if (a.uitleg.empty()) a.uitleg = a.project.empty() ? a.naam : a.project;
  for (auto &c : a.titel) c = toupper((unsigned char) c);
  for (auto &c : a.uitleg) c = toupper((unsigned char) c);
}

void MarsGast::scan() {
  if (this->toestand_.load() == SCHRIJVEN || this->toestand_.load() == HERSTART) return;
  this->apps_.clear();
  this->sha_.clear();
  this->sel_ = -1;
  DIR *dir = opendir(this->map_.c_str());
  if (dir == nullptr) {
    // first time: make the folder, so it is there when the card is in the PC
    if (mkdir(this->map_.c_str(), 0777) == 0) this->zet_melding_("MAP /APPS GEMAAKT: ZET ER .BIN-BESTANDEN IN");
    else this->zet_melding_("GEEN MICRO-SD (OF MAP /APPS NIET TE LEZEN)");
    return;
  }
  std::vector<std::string> namen;
  struct dirent *e;
  while ((e = readdir(dir)) != nullptr) {
    if (e->d_type == DT_DIR) continue;
    std::string n = e->d_name;
    if (n.size() < 5) continue;
    std::string ext = n.substr(n.size() - 4);
    for (auto &c : ext) c = toupper((unsigned char) c);
    if (ext == ".BIN") namen.push_back(n);
  }
  closedir(dir);
  std::sort(namen.begin(), namen.end());
  if ((int) namen.size() > MAX_APPS) namen.resize(MAX_APPS);

  esp_app_desc_t gd;
  const esp_partition_t *vak = this->gastvak_();
  bool vak_ok = vak != nullptr && esp_ota_get_partition_description(vak, &gd) == ESP_OK;
  for (auto &n : namen) {
    Programma a;
    a.naam = n;
    std::string pad = this->map_ + "/" + n;
    struct stat st;
    if (stat(pad.c_str(), &st) == 0) a.grootte = st.st_size;
    std::array<uint8_t, 32> sha{};
    a.geldig = this->lees_kop_(pad, a, sha.data());
    if (a.geldig && vak != nullptr && a.grootte > vak->size) {
      a.geldig = false;
      a.reden = "TE GROOT VOOR HET GASTVAK";
    }
    a.in_gastvak = a.geldig && vak_ok && memcmp(gd.app_elf_sha256, sha.data(), 32) == 0;
    lees_meta(pad, a);
    this->apps_.push_back(a);
    this->sha_.push_back(sha);
  }
  // known guests first (GAST 1, 2, ...), then the rest by name; apps_ and sha_ stay paired
  std::vector<size_t> idx(this->apps_.size());
  for (size_t i = 0; i < idx.size(); i++) idx[i] = i;
  std::stable_sort(idx.begin(), idx.end(),
                   [this](size_t x, size_t y) { return this->apps_[x].volgorde < this->apps_[y].volgorde; });
  std::vector<Programma> a2;
  std::vector<std::array<uint8_t, 32>> s2;
  for (size_t i : idx) {
    a2.push_back(this->apps_[i]);
    s2.push_back(this->sha_[i]);
  }
  this->apps_.swap(a2);
  this->sha_.swap(s2);
  if (this->apps_.empty()) this->zet_melding_("GEEN .BIN-BESTANDEN IN /APPS OP DE MICRO-SD");
  else if (!this->terug_ || this->melding().empty()) this->zet_melding_("TIK EEN PROGRAMMA AAN EN DAN START");
  ESP_LOGI(TAG, "%u apps in %s", (unsigned) this->apps_.size(), this->map_.c_str());
}

void MarsGast::kies(int i) {
  if (this->toestand_.load() != RUST && this->toestand_.load() != FOUT) return;
  if (i < 0 || i >= (int) this->apps_.size()) return;
  this->sel_ = i;
  this->terug_ = false;   // the welcome line has been seen
  const Programma &a = this->apps_[i];
  char b[120];
  if (!a.geldig) snprintf(b, sizeof(b), "%s: %s", a.titel.c_str(), a.reden.c_str());
  else if (a.in_gastvak) snprintf(b, sizeof(b), "%s STAAT AL IN HET GASTVAK: START IS DIRECT", a.titel.c_str());
  else snprintf(b, sizeof(b), "%s WORDT EERST GESCHREVEN (CA. %u S), DAN START", a.titel.c_str(),
                (unsigned) (a.grootte / 60000 + 3));
  this->zet_melding_(b);
}

std::string MarsGast::info() const {
  const esp_partition_t *run = esp_ota_get_running_partition();
  const esp_partition_t *vak = this->gastvak_();
  std::string s = std::string("M.A.R.S. DRAAIT UIT ") + run->label + " · GASTVAK ";
  if (vak == nullptr) return s + "ONTBREEKT";
  s += vak->label;
  esp_app_desc_t gd, rd;
  if (esp_ota_get_partition_description(vak, &gd) != ESP_OK) return s + ": LEEG";
  esp_ota_get_partition_description(run, &rd);
  if (memcmp(gd.app_elf_sha256, rd.app_elf_sha256, 32) == 0) return s + ": KOPIE VAN DEZE M.A.R.S.";
  if (strncmp(gd.project_name, rd.project_name, sizeof(gd.project_name)) == 0) return s + ": OUDERE M.A.R.S.";
  return s + ": " + std::string(gd.project_name, strnlen(gd.project_name, sizeof(gd.project_name)));
}

// ---------------------------------------------------------------- starting a guest
bool MarsGast::klaar_voor_wissel_() {
  const esp_partition_t *run = esp_ota_get_running_partition();
  if (run != esp_ota_get_boot_partition()) {
    this->zet_melding_("ER WACHT EEN UPDATE VAN M.A.R.S.: EERST HERSTARTEN");
    return false;
  }
  // after a return or an update M.A.R.S. may still be "pending verify" (safe_mode confirms after 1 min);
  // it clearly works (you are tapping it), and the OTA functions refuse to write while it is pending
  esp_ota_img_states_t st;
  if (esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
    esp_ota_mark_app_valid_cancel_rollback();
    ESP_LOGI(TAG, "M.A.R.S. confirmed as valid before switching");
  }
  return true;
}

bool MarsGast::start_naam(const std::string &naam) {
  Toestand t = this->toestand_.load();
  if (t == SCHRIJVEN || t == HERSTART) return false;
  this->scan();
  for (size_t i = 0; i < this->apps_.size(); i++) {
    if (strcasecmp(this->apps_[i].naam.c_str(), naam.c_str()) == 0) {
      this->kies((int) i);
      this->start();
      return true;
    }
  }
  this->zet_melding_(naam + " STAAT NIET IN /APPS OP DE MICRO-SD");
  return false;
}

void MarsGast::start() {
  Toestand t = this->toestand_.load();
  if (t == SCHRIJVEN || t == HERSTART) return;
  if (this->sel_ < 0 || this->sel_ >= (int) this->apps_.size()) {
    this->zet_melding_("KIES EERST EEN PROGRAMMA IN DE LIJST");
    return;
  }
  const Programma &a = this->apps_[this->sel_];
  if (!a.geldig) {
    this->zet_melding_(a.naam + ": " + a.reden);
    return;
  }
  const esp_partition_t *vak = this->gastvak_();
  if (vak == nullptr) {
    this->zet_melding_("GEEN GASTVAK IN DE PARTITIETABEL");
    return;
  }
  if (!this->klaar_voor_wissel_()) return;
  this->bezig_naam_ = a.naam;
  this->bezig_grootte_ = a.grootte;

  // the same build is still in the guest slot: just select it (set_boot_partition checks the whole image)
  esp_app_desc_t gd;
  if (esp_ota_get_partition_description(vak, &gd) == ESP_OK &&
      memcmp(gd.app_elf_sha256, this->sha_[this->sel_].data(), 32) == 0) {
    if (esp_ota_set_boot_partition(vak) == ESP_OK) {
      ESP_LOGI(TAG, "%s already in %s - no flashing", a.naam.c_str(), vak->label);
      this->herstart_naar_(vak, a.naam);
      return;
    }
    ESP_LOGW(TAG, "image in %s did not verify - writing it again", vak->label);
  }

  this->voortgang_ = 0;
  this->toestand_ = SCHRIJVEN;
  this->zet_melding_(std::string("SCHRIJVEN NAAR ") + vak->label + " ... NIET UITZETTEN");
  if (xTaskCreatePinnedToCore(schrijf_taak_, "mars_gast", 6144, this, 2, nullptr, 0) != pdPASS) {
    this->toestand_ = FOUT;
    this->zet_melding_("TAAK NIET GESTART (GEHEUGEN)");
  }
}

void MarsGast::schrijf_taak_(void *arg) {
  auto *s = static_cast<MarsGast *>(arg);
  const esp_partition_t *vak = s->gastvak_();
  std::string pad = s->map_ + "/" + s->bezig_naam_;
  std::string fout;
  uint32_t t0 = millis(), klaar = 0;
  esp_ota_handle_t h = 0;
  bool begonnen = false;
  esp_err_t e;

  FILE *fp = fopen(pad.c_str(), "rb");
  auto *buf = (uint8_t *) heap_caps_malloc(BLOK, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (fp == nullptr) fout = "BESTAND NIET TE OPENEN";
  else if (buf == nullptr) fout = "GEEN GEHEUGEN";
  else if ((e = esp_ota_begin(vak, OTA_WITH_SEQUENTIAL_WRITES, &h)) != ESP_OK) fout = fout_tekst("SCHRIJVEN NIET GESTART", e);
  else begonnen = true;

  while (fout.empty()) {
    size_t n = fread(buf, 1, BLOK, fp);
    if (n == 0) break;
    if ((e = esp_ota_write(h, buf, n)) != ESP_OK) {
      fout = fout_tekst("SCHRIJFFOUT", e);
      break;
    }
    klaar += n;
    s->voortgang_ = s->bezig_grootte_ ? (int) ((uint64_t) klaar * 100 / s->bezig_grootte_) : 0;
    vTaskDelay(1);   // let the idle task and the screen breathe
  }
  if (fout.empty() && klaar != s->bezig_grootte_) fout = "LEESFOUT OP DE MICRO-SD";
  if (begonnen) {
    if (fout.empty()) {
      e = esp_ota_end(h);   // checks the whole image
      if (e == ESP_ERR_OTA_VALIDATE_FAILED) fout = "GEEN GELDIG PROGRAMMA (CONTROLE MISLUKT)";
      else if (e != ESP_OK) fout = fout_tekst("AFRONDEN MISLUKT", e);
    } else {
      esp_ota_abort(h);
    }
    // never leave half an image behind whose descriptor looks like the real build
    if (!fout.empty()) esp_partition_erase_range(vak, 0, vak->erase_size);
  }
  if (fp) fclose(fp);
  if (buf) heap_caps_free(buf);

  if (fout.empty()) {
    ESP_LOGI(TAG, "%s written to %s: %u bytes in %u ms", s->bezig_naam_.c_str(), vak->label, (unsigned) klaar,
             (unsigned) (millis() - t0));
    s->voortgang_ = 100;
    s->geschreven_ = true;   // loop() selects the slot and restarts
  } else {
    ESP_LOGE(TAG, "%s: %s", s->bezig_naam_.c_str(), fout.c_str());
    s->zet_melding_(fout);
    s->toestand_ = FOUT;
  }
  vTaskDelete(nullptr);
}

void MarsGast::herstart_naar_(const esp_partition_t *p, const std::string &naam) {
  esp_err_t e = esp_ota_get_boot_partition() == p ? ESP_OK : esp_ota_set_boot_partition(p);
  if (e != ESP_OK) {
    this->toestand_ = FOUT;
    this->zet_melding_(fout_tekst("OPSTARTVAK NIET GEZET", e));
    ESP_LOGE(TAG, "set_boot_partition(%s): %s", p->label, esp_err_to_name(e));
    return;
  }
  if (!this->gast_) {   // remember that we left, for the welcome line after the return
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) == ESP_OK) {
      nvs_set_u8(h, "gestart", 1);
      nvs_set_str(h, "naam", naam.c_str());
      nvs_commit(h);
      nvs_close(h);
    }
    this->zet_melding_("START " + naam + " ...");
  } else {
    this->zet_melding_("TERUG NAAR M.A.R.S. ...");
  }
  this->toestand_ = HERSTART;
  this->herstart_op_ = millis() + 600;   // show the line for a moment
}

// ---------------------------------------------------------------- guest side
std::string MarsGast::thuis_naam() const {
  const esp_partition_t *vak = this->gastvak_();
  esp_app_desc_t d;
  if (vak == nullptr || esp_ota_get_partition_description(vak, &d) != ESP_OK) return "?";
  return std::string(d.project_name, strnlen(d.project_name, sizeof(d.project_name))) + " (" + vak->label + ")";
}

const char *MarsGast::eigen_vak() const { return esp_ota_get_running_partition()->label; }

void MarsGast::terug_naar_mars() {
  if (this->toestand_.load() == HERSTART) return;
  const esp_partition_t *thuis = this->gastvak_();   // in a guest program the other slot is home
  if (thuis == nullptr) {
    this->toestand_ = FOUT;
    this->zet_melding_("GEEN ANDER PROGRAMMAVAK");
    return;
  }
  this->herstart_naar_(thuis, "");
}

}  // namespace esphome::mars_gast
