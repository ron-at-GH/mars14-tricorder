#pragma once
// M.A.R.S. 14 - QMC5883P magnetometer with on-device calibration (kept in flash).

#include <cmath>
#include <cstdint>

#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/core/preferences.h"
#include "esphome/components/i2c/i2c.h"
#include "esphome/components/sensor/sensor.h"

namespace esphome::qmc5883p {

struct CalData {
  float off[3];
  float scale[3];
  uint32_t magic;
};

class QMC5883PComponent : public Component, public i2c::I2CDevice {
 public:
  void set_range(uint8_t r) { this->range_ = r; }
  void set_declination(float d) { this->declination_ = d; }
  void set_heading_sensor(sensor::Sensor *s) { this->heading_sensor_ = s; }
  void set_field_sensor(sensor::Sensor *s) { this->field_sensor_ = s; }
  // mounting: which chip axis (0 = X, 1 = Y, 2 = Z, sign +1 / -1) points forward (top edge of the screen) and
  // which one points up (out of the screen); "right" follows from forward x up (right-handed chip axes)
  void set_axes(int f, int fs, int u, int us) {
    this->ax_f_[0] = this->ax_f_[1] = this->ax_f_[2] = 0;
    this->ax_u_[0] = this->ax_u_[1] = this->ax_u_[2] = 0;
    this->ax_f_[f] = fs;
    this->ax_u_[u] = us;
    this->mapped_ = true;
  }

  // gravity from the motion sensor in screen axes (right, top edge, out of the screen; reads +1 g "up" at rest):
  // with axes set, the heading is tilt-compensated
  void set_gravity(float r, float f, float o) {
    if (std::isnan(r) || std::isnan(f) || std::isnan(o)) return;
    if (millis() - this->g_t_ > 1000) { this->g_[0] = r; this->g_[1] = f; this->g_[2] = o; }
    else { this->g_[0] += 0.3f * (r - this->g_[0]); this->g_[1] += 0.3f * (f - this->g_[1]); this->g_[2] += 0.3f * (o - this->g_[2]); }
    this->g_t_ = millis();
    if (this->calibrating_) {
      float n = sqrtf(r * r + f * f + o * o);
      if (n > 0.5f) {
        const float v[3] = {r / n, f / n, o / n};
        for (int i = 0; i < 3; i++) {
          if (v[i] > 0.75f) this->kanten_ |= 1 << (2 * i);
          if (v[i] < -0.75f) this->kanten_ |= 1 << (2 * i + 1);
        }
      }
    }
  }

  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  // ---- values for the screen (µT, after calibration, lightly smoothed) ----
  bool ready() const { return this->count_ > 0; }
  float x() const { return this->v_[0]; }
  float y() const { return this->v_[1]; }
  float z() const { return this->v_[2]; }
  float strength() const;                    // total field, Earth in NL about 49 µT
  // Heading in degrees 0..360 (incl. declination), device lying flat. Without axes: chip lying flat, X arrow =
  // forward. With axes: the field along "forward" and "right" of the device (see set_axes).
  float heading() const;
  float forward() const;   // field along the device axes (µT, after calibration)
  float right() const;
  float up() const;
  float declination() const { return this->declination_; }
  bool overflow() const { return this->overflow_; }

  // ---- calibration: start, turn the device slowly in all directions (figure eights), stop ----
  void cal_start();
  bool cal_stop();                           // false = not enough movement, old calibration kept
  bool calibrating() const { return this->calibrating_; }
  float cal_progress() const;                // 0..1 (how many of the six sides have pointed up)
  // bit 2i = screen axis i (right / top edge / out) pointed up, bit 2i+1 = pointed down
  uint8_t cal_kanten() const { return this->kanten_; }
  bool calibrated() const { return this->cal_.magic == 0x4D415253; }

 protected:
  bool read_();
  uint8_t range_{2};
  float declination_{2.7f};
  float lsb_per_ut_{37.5f};
  float raw_[3]{};
  float v_[3]{};
  float mn_[3]{}, mx_[3]{};
  float ax_f_[3]{1, 0, 0}, ax_u_[3]{0, 0, 1};
  bool mapped_{false};
  uint32_t last_log_{0};
  float g_[3]{0, 0, 1};
  uint8_t kanten_{0};
  uint32_t g_t_{0};
  bool calibrating_{false};
  bool overflow_{false};
  uint32_t count_{0};
  uint32_t last_poll_{0};
  uint32_t last_publish_{0};
  CalData cal_{{0, 0, 0}, {1, 1, 1}, 0};
  ESPPreferenceObject pref_;
  sensor::Sensor *heading_sensor_{nullptr};
  sensor::Sensor *field_sensor_{nullptr};
};

}  // namespace esphome::qmc5883p
