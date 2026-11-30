#pragma once
// M.A.R.S. 14 - VL53L1X laser distance sensor (ST ULD register sequence, own non-blocking loop).

#include <cstdint>

#include "esphome/core/component.h"
#include "esphome/components/i2c/i2c.h"
#include "esphome/components/sensor/sensor.h"

namespace esphome::vl53l1x {

class VL53L1XComponent : public Component, public i2c::I2CDevice {
 public:
  void set_distance_mode(uint8_t m) { this->mode_ = m; }
  void set_timing_budget(uint16_t ms) { this->budget_ = ms; }
  void set_inter_measurement(uint16_t ms) { this->im_ms_ = ms; }
  void set_distance_sensor(sensor::Sensor *s) { this->distance_sensor_ = s; }

  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  // ---- values for the screen ----
  bool ready() const { return this->count_ > 0; }
  // pause polling (the sensor keeps ranging, but there is no I2C traffic), e.g. in a guest program
  void set_pauze(bool p) { this->pauze_ = p; }
  uint32_t count() const { return this->count_; }          // increases with every new measurement
  uint16_t distance_mm() const { return this->dist_; }   // calibrated (scale x reading + offset)
  void set_calibration(float k, float b) {
    this->cal_k_ = k;
    this->cal_b_ = b;
  }
  // ST range status: 0 = valid, 1 = sigma (noisy), 2 = signal too weak, 4 = out of bounds,
  // 7 = wrap-around (target further than the range), 255 = other
  uint8_t range_status() const { return this->status_; }
  bool valid() const { return this->status_ == 0; }
  float signal_kcps() const { return this->signal_kcps_; }  // returned signal strength
  float ambient_kcps() const { return this->ambient_kcps_; }  // background light (sun, lamps) on the receiver
  // region of interest: n x n of the 16 x 16 receiving cells (16 = full 27 degree cone, 4 = narrow beam)
  bool set_roi_now(uint8_t n);
  uint8_t roi() const { return this->roi_; }
  // minimum returned signal for a valid measurement (ST default 1024 kcps); lower = reaches weaker targets
  bool set_signal_threshold(uint16_t kcps) { return this->wr16_(0x0066, kcps >> 3); }
  float rate_hz() const { return this->rate_; }             // measurements per second
  // switch the timing budget while running (e.g. 50 ms normal, 200 ms precise: more light, further, steadier)
  bool set_budget_now(uint16_t ms);
  uint16_t budget() const { return this->budget_; }
  // pause between measurements (e.g. 1000 ms to save power); re-applies the current timing budget
  bool set_im_now(uint16_t ms) { this->im_ms_ = ms; return this->set_budget_now(this->budget_); }

 protected:
  bool wr8_(uint16_t reg, uint8_t v);
  bool wr16_(uint16_t reg, uint16_t v);
  bool wr32_(uint16_t reg, uint32_t v);
  bool rd_(uint16_t reg, uint8_t *buf, size_t n);
  bool rd8_(uint16_t reg, uint8_t *v) { return this->rd_(reg, v, 1); }
  bool rd16_(uint16_t reg, uint16_t *v);
  bool data_ready_();
  bool set_mode_and_budget_();

  uint8_t mode_{2};
  uint16_t budget_{50};
  bool pauze_{false};
  uint16_t im_ms_{60};
  uint8_t polarity_{1};
  uint32_t last_poll_{0};
  uint32_t count_{0};
  uint16_t dist_{0};
  float cal_k_{1.0f}, cal_b_{0.0f};
  uint8_t status_{255};
  float signal_kcps_{0};
  float ambient_kcps_{0};
  uint8_t roi_{16};
  uint8_t glitches_{0};   // reads that came back all 0xFF in a row
  float rate_{0};
  uint32_t rate_t0_{0};
  uint32_t rate_n_{0};
  uint32_t last_publish_{0};
  uint16_t model_id_{0};
  sensor::Sensor *distance_sensor_{nullptr};
};

}  // namespace esphome::vl53l1x
