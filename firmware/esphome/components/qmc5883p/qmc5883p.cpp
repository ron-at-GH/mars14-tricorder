// M.A.R.S. 14 - QMC5883P magnetometer (compass).

#include "qmc5883p.h"

#include <algorithm>
#include <cmath>

#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace esphome::qmc5883p {

static const char *const TAG = "qmc5883p";

static constexpr uint8_t REG_CHIPID = 0x00;
static constexpr uint8_t REG_XOUT_LSB = 0x01;   // 0x01..0x06: X, Y, Z little-endian; 0x09 = status
static constexpr uint8_t REG_CONTROL1 = 0x0A;
static constexpr uint8_t REG_CONTROL2 = 0x0B;
static constexpr uint32_t CAL_MAGIC = 0x4D415253;   // "MARS"

void QMC5883PComponent::setup() {
  uint8_t id = 0;
  if (!this->read_byte(REG_CHIPID, &id)) {
    ESP_LOGE(TAG, "No answer at 0x%02X", this->address_);
    this->mark_failed();
    return;
  }
  if (id != 0x80)
    ESP_LOGW(TAG, "Unexpected chip id 0x%02X (QMC5883P = 0x80)", id);
  this->write_byte(REG_CONTROL2, 0x80);   // soft reset
  delay(50);
  // control 2: set/reset on (bits 1:0 = 00), range (bits 3:2)
  this->write_byte(REG_CONTROL2, (uint8_t) ((this->range_ & 3) << 2));
  // control 1: continuous mode (11), 50 Hz (ODR 01 << 2), over-sampling 8 (00 << 4), down-sampling 1 (00 << 6)
  if (!this->write_byte(REG_CONTROL1, 0x03 | (0x01 << 2))) {
    ESP_LOGE(TAG, "Could not configure the sensor");
    this->mark_failed();
    return;
  }
  static const float LSB_PER_UT[4] = {10.0f, 25.0f, 37.5f, 150.0f};   // 30 / 12 / 8 / 2 gauss
  this->lsb_per_ut_ = LSB_PER_UT[this->range_ & 3];

  this->pref_ = global_preferences->make_preference<CalData>(fnv1_hash("mars14_qmc5883p_cal"));
  CalData c;
  if (this->pref_.load(&c) && c.magic == CAL_MAGIC) {
    this->cal_ = c;
    ESP_LOGI(TAG, "Calibration loaded: offset %.1f %.1f %.1f µT, scale %.2f %.2f %.2f", c.off[0], c.off[1],
             c.off[2], c.scale[0], c.scale[1], c.scale[2]);
  }
}

bool QMC5883PComponent::read_() {
  uint8_t b[9];   // 0x01..0x09
  if (this->read_register(REG_XOUT_LSB, b, sizeof(b)) != i2c::ERROR_OK)
    return false;
  if (!(b[8] & 0x01))
    return true;   // no new data yet
  this->overflow_ = (b[8] & 0x02) != 0;
  for (int i = 0; i < 3; i++) {
    int16_t r = (int16_t) ((b[2 * i + 1] << 8) | b[2 * i]);
    this->raw_[i] = r / this->lsb_per_ut_;
    if (this->calibrating_) {
      this->mn_[i] = std::min(this->mn_[i], this->raw_[i]);
      this->mx_[i] = std::max(this->mx_[i], this->raw_[i]);
    }
    float c = (this->raw_[i] - this->cal_.off[i]) * this->cal_.scale[i];
    this->v_[i] = this->count_ == 0 ? c : this->v_[i] + 0.3f * (c - this->v_[i]);   // light smoothing
  }
  this->count_++;
  return true;
}

void QMC5883PComponent::loop() {
  uint32_t now = millis();
  if (now - this->last_poll_ < 20)
    return;
  this->last_poll_ = now;
  if (!this->read_()) {
    this->status_set_warning();
    return;
  }
  this->status_clear_warning();
  if (this->count_ > 0 && now - this->last_log_ >= 1000) {
    this->last_log_ = now;
    ESP_LOGD(TAG, "ruw X %.1f Y %.1f Z %.1f | voor %.1f rechts %.1f boven %.1f µT | koers %.0f", this->v_[0], this->v_[1],
             this->v_[2], this->forward(), this->right(), this->up(), this->heading());
  }
  if (this->count_ > 0 && now - this->last_publish_ >= 1000) {
    this->last_publish_ = now;
    if (this->heading_sensor_ != nullptr)
      this->heading_sensor_->publish_state(this->heading());
    if (this->field_sensor_ != nullptr)
      this->field_sensor_->publish_state(this->strength());
  }
}

float QMC5883PComponent::strength() const {
  return sqrtf(this->v_[0] * this->v_[0] + this->v_[1] * this->v_[1] + this->v_[2] * this->v_[2]);
}

float QMC5883PComponent::forward() const {
  return this->v_[0] * this->ax_f_[0] + this->v_[1] * this->ax_f_[1] + this->v_[2] * this->ax_f_[2];
}

float QMC5883PComponent::up() const {
  return this->v_[0] * this->ax_u_[0] + this->v_[1] * this->ax_u_[1] + this->v_[2] * this->ax_u_[2];
}

float QMC5883PComponent::right() const {
  // right = forward x up
  const float *f = this->ax_f_, *u = this->ax_u_;
  float r[3] = {f[1] * u[2] - f[2] * u[1], f[2] * u[0] - f[0] * u[2], f[0] * u[1] - f[1] * u[0]};
  return this->v_[0] * r[0] + this->v_[1] * r[1] + this->v_[2] * r[2];
}

float QMC5883PComponent::heading() const {
  float h;
  float gn = sqrtf(this->g_[0] * this->g_[0] + this->g_[1] * this->g_[1] + this->g_[2] * this->g_[2]);
  if (!this->mapped_) {
    h = atan2f(this->v_[1], this->v_[0]);
  } else if (millis() - this->g_t_ < 1000 && gn > 0.5f) {
    // tilt-compensated, all in screen axes (right, top edge, out): north = horizontal part of the field,
    // east = north x up; the pointing direction is the top edge, or the back when the device stands upright
    float b[3] = {this->right(), this->forward(), this->up()};
    float u[3] = {this->g_[0] / gn, this->g_[1] / gn, this->g_[2] / gn};
    float bu = b[0] * u[0] + b[1] * u[1] + b[2] * u[2];
    float n[3] = {b[0] - bu * u[0], b[1] - bu * u[1], b[2] - bu * u[2]};
    float e[3] = {n[1] * u[2] - n[2] * u[1], n[2] * u[0] - n[0] * u[2], n[0] * u[1] - n[1] * u[0]};
    float p[3] = {0, 1, 0};
    if (fabsf(u[1]) > 0.85f) { p[1] = 0; p[2] = -1; }
    h = atan2f(p[0] * e[0] + p[1] * e[1] + p[2] * e[2], p[0] * n[0] + p[1] * n[1] + p[2] * n[2]);
  } else {
    // lying flat: facing east, north lies to the left (field "right" < 0)
    h = atan2f(-this->right(), this->forward());
  }
  if (!std::isfinite(h))
    return 0;
  h = h * 57.29578f + this->declination_;
  while (h < 0)
    h += 360.0f;
  while (h >= 360.0f)
    h -= 360.0f;
  return h;
}

void QMC5883PComponent::cal_start() {
  for (int i = 0; i < 3; i++) {
    this->mn_[i] = 1e6f;
    this->mx_[i] = -1e6f;
  }
  this->kanten_ = 0;
  this->calibrating_ = true;
}

float QMC5883PComponent::cal_progress() const {
  if (!this->calibrating_)
    return 0;
  // The field in the case is weak and uneven per axis (43 / 30 / 23 µT), so the spans say little about how
  // well the device was turned. The motion sensor does: every side must have pointed up once (6 sides).
  return __builtin_popcount(this->kanten_) / 6.0f;
}

bool QMC5883PComponent::cal_stop() {
  this->calibrating_ = false;
  if (this->kanten_ != 0x3F) {
    ESP_LOGW(TAG, "Calibration: only %d of the 6 sides turned up, keeping the old calibration",
             __builtin_popcount(this->kanten_));
    return false;
  }
  float span[3], avg = 0;
  for (int i = 0; i < 3; i++) {
    span[i] = this->mx_[i] - this->mn_[i];
    if (span[i] < 20.0f) {
      ESP_LOGW(TAG, "Calibration: axis %d only moved %.1f µT, keeping the old calibration", i, span[i]);
      return false;
    }
    avg += span[i] / 3.0f;
  }
  for (int i = 0; i < 3; i++) {
    this->cal_.off[i] = (this->mx_[i] + this->mn_[i]) / 2.0f;
    this->cal_.scale[i] = avg / span[i];
  }
  this->cal_.magic = CAL_MAGIC;
  this->pref_.save(&this->cal_);
  global_preferences->sync();
  this->count_ = 0;   // restart smoothing with the new calibration
  ESP_LOGI(TAG, "Calibration saved: offset %.1f %.1f %.1f µT, scale %.2f %.2f %.2f", this->cal_.off[0],
           this->cal_.off[1], this->cal_.off[2], this->cal_.scale[0], this->cal_.scale[1], this->cal_.scale[2]);
  return true;
}

void QMC5883PComponent::dump_config() {
  ESP_LOGCONFIG(TAG, "QMC5883P magnetometer:");
  LOG_I2C_DEVICE(this);
  ESP_LOGCONFIG(TAG, "  Range code %u, declination %.1f°, calibrated: %s, axes: %s", this->range_, this->declination_,
                this->calibrated() ? "yes" : "no", this->mapped_ ? "set" : "chip flat");
  if (this->is_failed())
    ESP_LOGE(TAG, "  Communication failed");
  LOG_SENSOR("  ", "Heading", this->heading_sensor_);
  LOG_SENSOR("  ", "Field strength", this->field_sensor_);
}

}  // namespace esphome::qmc5883p
