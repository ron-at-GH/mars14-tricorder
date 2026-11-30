#pragma once
// M.A.R.S. 14 - MODI: one guest program with four modes, switched instantly from the MODI page (or the MODI
// corner top-left on every page):
//   MODUS 1 SPELLETJESBOX (spel.h)   MODUS 2 WACHTPOST (wacht.h)   MODUS 3 WACHTER (wachter.h)   MODUS 4 LAB (lab.h)
// Only the mode on screen draws. WACHTPOST keeps time, alarm, timer and samples in the background. Sensors that
// cost I2C time (thermal camera, laser) are paused unless the active mode needs them. One speaker/microphone and
// one mute setting for all modes (gast.h). Built from the separate mode files by maak_modi.py -> modi.yaml.

#include "gast.h"
#include "lab.h"
#include "spel.h"
#include "wacht.h"
#include "wachter.h"

#include "esphome/components/light/light_state.h"
#include "esphome/components/mlx90640/mlx90640.h"
#include "esphome/components/vl53l1x/vl53l1x.h"

namespace modi {
using namespace lcars;

enum Modus : uint8_t { KEUZE = 0, SPEL, WACHT, WACHTER, LAB };

struct Staat {
  Modus m = KEUZE;
  esphome::light::LightState *licht = nullptr;
  esphome::mlx90640::MLX90640Component *mlx = nullptr;
  esphome::vl53l1x::VL53L1XComponent *laser = nullptr;
  lv_obj_t *geluid_t = nullptr;
  int mlx_aan = -1, laser_aan = -1;
};
inline Staat &st() {
  static Staat s;
  return s;
}

inline void helder(float b) {
  if (st().licht == nullptr)
    return;
  auto c = st().licht->make_call();
  c.set_state(true);
  c.set_brightness(b);
  c.set_transition_length(0);
  c.perform();
}
inline void toon_geluid() { zet_tekst(st().geluid_t, geluid().aan() ? "GELUID\nAAN" : "GELUID\nSTIL"); }
inline void wissel_geluid() {
  lcars::wissel_geluid();
  toon_geluid();
}

// thermal camera / laser only when the active mode uses them
inline void sensoren() {
  Modus m = st().m;
  bool mlx = (m == SPEL && spel::box().actief && spel::box().spel() == spel::WARMTE) ||
             wachter::w().gebruikt_warmte() || (m == LAB && lab::l().actief() && lab::l().proef() == lab::PORTRET);
  bool laser = wachter::w().gebruikt_laser();
  if (st().mlx != nullptr && (int) mlx != st().mlx_aan) {
    st().mlx->set_pauze(!mlx);
    st().mlx_aan = mlx;
  }
  if (st().laser != nullptr && (int) laser != st().laser_aan) {
    st().laser->set_pauze(!laser);
    st().laser_aan = laser;
  }
}

inline void koppel(esphome::light::LightState *licht, esphome::mlx90640::MLX90640Component *mlx,
                   esphome::vl53l1x::VL53L1XComponent *laser, lv_obj_t *geluid_t) {
  st().licht = licht;
  st().mlx = mlx;
  st().laser = laser;
  st().geluid_t = geluid_t;
  helder(mars_helder());  // start with the brightness of M.A.R.S.
  toon_geluid();
  sensoren();
}

// switch mode: leave the old one cleanly (game stopped, microphone off), WACHTPOST hands back the backlight
inline void naar(Modus m) {
  Modus oud = st().m;
  st().m = m;
  if (oud == SPEL && m != SPEL)
    spel::box().menu_toon();
  if (oud == LAB && m != LAB)
    lab::l().menu_toon();
  geluid().mic_modus(false);
  if (m != WACHT) {
    wacht::post().pagina(-1);
    helder(mars_helder());
  }
  toon_geluid();
  sensoren();
}

}  // namespace modi
