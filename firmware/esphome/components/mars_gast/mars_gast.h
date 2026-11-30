#pragma once
// M.A.R.S. 14 - guest mode: start another program from the micro-SD (other OTA slot) and come back.

#include <array>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>

#include "esphome/core/component.h"

#include "esp_partition.h"

namespace esphome::mars_gast {

struct Programma {
  std::string naam;        // 8.3 name on the card, e.g. PROGB.BIN
  uint32_t grootte{0};     // bytes
  bool geldig{false};      // an ESP32-S3 app image (not a factory image, not something else)
  bool in_gastvak{false};  // exactly this build is already in the guest slot: start without flashing
  std::string project;     // project name from the image (ESPHome: the node name)
  std::string datum;       // build date + time from the image
  std::string reden;       // why it is not valid
  // for the tiles: from <NAME>.TXT next to the .BIN (line 1 title, line 2 explanation, line 3 colour RRGGBB),
  // else from the built-in list of known guests (by project name), else the file name
  std::string titel;
  std::string uitleg;
  uint32_t kleur{0xFFCC99};
  int volgorde{100};       // known guests first: GAST 1, 2, 3 ...
};

enum Toestand : uint8_t { RUST = 0, SCHRIJVEN, HERSTART, FOUT };

class MarsGast : public Component {
 public:
  void set_map(const std::string &m) { this->map_ = m; }
  void set_gast(bool g) { this->gast_ = g; }

  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::LATE; }

  // ---- M.A.R.S. (home) ----
  void scan();                                    // read /sd/APPS/*.BIN (max 8)
  const std::vector<Programma> &apps() const { return this->apps_; }
  int selectie() const { return this->sel_; }
  void kies(int i);                               // select a row
  void start();                                   // start the selected app (flash first if needed)
  bool start_naam(const std::string &naam);       // scan, select by file name (e.g. MODI.BIN) and start it
  void deel(int helder_pct, int volume_stap);     // hand screen brightness and volume to the guest (NVS)
  Toestand toestand() const { return this->toestand_.load(); }
  int voortgang() const { return this->voortgang_.load(); }   // 0..100 while writing
  std::string melding() const;                    // status line for the screen
  std::string info() const;                       // which slot runs, what is in the guest slot
  bool terug_gekomen() const { return this->terug_; }   // this boot came back from a guest

  // ---- guest program ----
  void terug_naar_mars();                         // select the other (home) slot again and restart
  std::string thuis_naam() const;                 // project name in the home slot
  const char *eigen_vak() const;                  // label of the slot this program runs from

 protected:
  static void schrijf_taak_(void *arg);
  bool lees_kop_(const std::string &pad, Programma &a, uint8_t *sha32);
  bool klaar_voor_wissel_();
  const esp_partition_t *gastvak_() const;
  void zet_melding_(const std::string &m);
  void herstart_naar_(const esp_partition_t *p, const std::string &naam);

  std::string map_{"/sd/APPS"};
  bool gast_{false};
  bool terug_{false};
  std::vector<Programma> apps_;
  std::vector<std::array<uint8_t, 32>> sha_;   // ELF sha256 per app (identity of the build)
  int sel_{-1};
  std::atomic<Toestand> toestand_{RUST};
  std::atomic<int> voortgang_{0};
  std::string melding_;
  mutable std::mutex mu_;
  std::atomic<bool> geschreven_{false};   // writer task finished OK -> loop() selects the slot and restarts
  std::string bezig_naam_;
  uint32_t bezig_grootte_{0};
  uint32_t herstart_op_{0};
};

}  // namespace esphome::mars_gast
