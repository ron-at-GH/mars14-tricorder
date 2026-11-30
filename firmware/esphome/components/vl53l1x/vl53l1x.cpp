// M.A.R.S. 14 - VL53L1X laser distance sensor.
// Register sequence after ST's VL53L1X ULD API (COPYRIGHT(c) 2018 STMicroelectronics, BSD-3, see LICENSE.st):
// SensorInit, SetDistanceMode, SetTimingBudgetInMs, SetInterMeasurementInMs, CheckForDataReady, GetDistance,
// GetRangeStatus, ClearInterrupt. Rewritten for ESPHome's I2C and a non-blocking loop.

#include "vl53l1x.h"
#include "vl53l1x_default_config.h"

#include <algorithm>
#include <cmath>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::vl53l1x {

static const char *const TAG = "vl53l1x";

// registers (ST ULD names)
static constexpr uint16_t VHV_CONFIG__TIMEOUT_MACROP_LOOP_BOUND = 0x0008;
static constexpr uint16_t GPIO_HV_MUX__CTRL = 0x0030;
static constexpr uint16_t GPIO__TIO_HV_STATUS = 0x0031;
static constexpr uint16_t PHASECAL_CONFIG__TIMEOUT_MACROP = 0x004B;
static constexpr uint16_t RANGE_CONFIG__TIMEOUT_MACROP_A_HI = 0x005E;
static constexpr uint16_t RANGE_CONFIG__VCSEL_PERIOD_A = 0x0060;
static constexpr uint16_t RANGE_CONFIG__TIMEOUT_MACROP_B_HI = 0x0061;
static constexpr uint16_t RANGE_CONFIG__VCSEL_PERIOD_B = 0x0063;
static constexpr uint16_t RANGE_CONFIG__VALID_PHASE_HIGH = 0x0069;
static constexpr uint16_t SYSTEM__INTERMEASUREMENT_PERIOD = 0x006C;
static constexpr uint16_t SD_CONFIG__WOI_SD0 = 0x0078;
static constexpr uint16_t SD_CONFIG__INITIAL_PHASE_SD0 = 0x007A;
static constexpr uint16_t SYSTEM__INTERRUPT_CLEAR = 0x0086;
static constexpr uint16_t SYSTEM__MODE_START = 0x0087;
static constexpr uint16_t RESULT__RANGE_STATUS = 0x0089;
static constexpr uint16_t RESULT__OSC_CALIBRATE_VAL = 0x00DE;
static constexpr uint16_t FIRMWARE__SYSTEM_STATUS = 0x00E5;
static constexpr uint16_t IDENTIFICATION__MODEL_ID = 0x010F;

// ------------------------------------------------------------------ I2C (16-bit register address, big-endian data)
bool VL53L1XComponent::wr8_(uint16_t reg, uint8_t v) {
  uint8_t b[3] = {(uint8_t) (reg >> 8), (uint8_t) reg, v};
  return this->write(b, 3) == i2c::ERROR_OK;
}
bool VL53L1XComponent::wr16_(uint16_t reg, uint16_t v) {
  uint8_t b[4] = {(uint8_t) (reg >> 8), (uint8_t) reg, (uint8_t) (v >> 8), (uint8_t) v};
  return this->write(b, 4) == i2c::ERROR_OK;
}
bool VL53L1XComponent::wr32_(uint16_t reg, uint32_t v) {
  uint8_t b[6] = {(uint8_t) (reg >> 8), (uint8_t) reg, (uint8_t) (v >> 24), (uint8_t) (v >> 16), (uint8_t) (v >> 8),
                  (uint8_t) v};
  return this->write(b, 6) == i2c::ERROR_OK;
}
bool VL53L1XComponent::rd_(uint16_t reg, uint8_t *buf, size_t n) {
  uint8_t a[2] = {(uint8_t) (reg >> 8), (uint8_t) reg};
  return this->write_read(a, 2, buf, n) == i2c::ERROR_OK;
}
bool VL53L1XComponent::rd16_(uint16_t reg, uint16_t *v) {
  uint8_t b[2];
  if (!this->rd_(reg, b, 2))
    return false;
  *v = (uint16_t) ((b[0] << 8) | b[1]);
  return true;
}

bool VL53L1XComponent::data_ready_() {
  uint8_t s = 0;
  if (!this->rd8_(GPIO__TIO_HV_STATUS, &s))
    return false;
  return (s & 1) == this->polarity_;
}

// ST: VL53L1X_SetDistanceMode + VL53L1X_SetTimingBudgetInMs (values verbatim from the ULD)
bool VL53L1XComponent::set_mode_and_budget_() {
  bool ok = true;
  if (this->mode_ == 1) {   // short
    ok &= this->wr8_(PHASECAL_CONFIG__TIMEOUT_MACROP, 0x14);
    ok &= this->wr8_(RANGE_CONFIG__VCSEL_PERIOD_A, 0x07);
    ok &= this->wr8_(RANGE_CONFIG__VCSEL_PERIOD_B, 0x05);
    ok &= this->wr8_(RANGE_CONFIG__VALID_PHASE_HIGH, 0x38);
    ok &= this->wr16_(SD_CONFIG__WOI_SD0, 0x0705);
    ok &= this->wr16_(SD_CONFIG__INITIAL_PHASE_SD0, 0x0606);
  } else {                  // long
    ok &= this->wr8_(PHASECAL_CONFIG__TIMEOUT_MACROP, 0x0A);
    ok &= this->wr8_(RANGE_CONFIG__VCSEL_PERIOD_A, 0x0F);
    ok &= this->wr8_(RANGE_CONFIG__VCSEL_PERIOD_B, 0x0D);
    ok &= this->wr8_(RANGE_CONFIG__VALID_PHASE_HIGH, 0xB8);
    ok &= this->wr16_(SD_CONFIG__WOI_SD0, 0x0F0D);
    ok &= this->wr16_(SD_CONFIG__INITIAL_PHASE_SD0, 0x0E0E);
  }
  struct Tb {
    uint16_t ms, a_short, b_short, a_long, b_long;
  };
  static const Tb tabel[] = {{20, 0x0051, 0x006E, 0x001E, 0x0022},  {33, 0x00D6, 0x006E, 0x0060, 0x006E},
                             {50, 0x01AE, 0x01E8, 0x00AD, 0x00C6},  {100, 0x02E1, 0x0388, 0x01CC, 0x01EA},
                             {200, 0x03E1, 0x0496, 0x02D9, 0x02F8}, {500, 0x0591, 0x05C1, 0x048F, 0x04A4}};
  for (const auto &t : tabel) {
    if (t.ms != this->budget_)
      continue;
    ok &= this->wr16_(RANGE_CONFIG__TIMEOUT_MACROP_A_HI, this->mode_ == 1 ? t.a_short : t.a_long);
    ok &= this->wr16_(RANGE_CONFIG__TIMEOUT_MACROP_B_HI, this->mode_ == 1 ? t.b_short : t.b_long);
    return ok;
  }
  return false;
}

// ------------------------------------------------------------------ setup / loop
void VL53L1XComponent::setup() {
  // The sensor keeps its own power when only the ESP restarts (crash, OTA), and then still runs the old
  // ranging: soft reset first (ST: SOFT_RESET 0x0000 = 0, then 1), so it always starts clean.
  if (this->wr8_(0x0000, 0x00)) {
    delayMicroseconds(200);
    this->wr8_(0x0000, 0x01);
    delay(2);
  }
  // wait for the sensor's own boot (FIRMWARE__SYSTEM_STATUS becomes non-zero)
  uint8_t boot = 0;
  for (int i = 0; i < 50 && boot == 0; i++) {
    if (!this->rd8_(FIRMWARE__SYSTEM_STATUS, &boot)) {
      ESP_LOGE(TAG, "No answer at 0x%02X", this->address_);
      this->mark_failed();
      return;
    }
    if (boot == 0)
      delay(2);
  }
  this->rd16_(IDENTIFICATION__MODEL_ID, &this->model_id_);
  if (this->model_id_ != 0xEACC) {   // one more try: a read while the sensor is busy can come back garbled
    delay(5);
    this->rd16_(IDENTIFICATION__MODEL_ID, &this->model_id_);
  }
  if (this->model_id_ != 0xEACC)
    ESP_LOGW(TAG, "Unexpected model id 0x%04X (VL53L1X = 0xEACC)", this->model_id_);

  // ST: VL53L1X_SensorInit
  bool ok = true;
  for (uint16_t a = 0x2D; a <= 0x87; a++)
    ok &= this->wr8_(a, VL51L1X_DEFAULT_CONFIGURATION[a - 0x2D]);
  uint8_t pol = 0;
  ok &= this->rd8_(GPIO_HV_MUX__CTRL, &pol);
  this->polarity_ = !((pol & 0x10) >> 4);
  ok &= this->wr8_(SYSTEM__INTERRUPT_CLEAR, 0x01);
  ok &= this->wr8_(SYSTEM__MODE_START, 0x40);
  for (int i = 0; i < 150 && !this->data_ready_(); i++)
    delay(1);
  ok &= this->wr8_(SYSTEM__INTERRUPT_CLEAR, 0x01);
  ok &= this->wr8_(SYSTEM__MODE_START, 0x00);
  ok &= this->wr8_(VHV_CONFIG__TIMEOUT_MACROP_LOOP_BOUND, 0x09);   // two bounds VHV
  ok &= this->wr8_(0x000B, 0x00);                                 // start VHV from the previous temperature

  if (!this->set_mode_and_budget_())
    ESP_LOGW(TAG, "Could not set distance mode / timing budget");
  // ST: VL53L1X_SetInterMeasurementInMs (never shorter than the timing budget)
  uint16_t pll = 0;
  ok &= this->rd16_(RESULT__OSC_CALIBRATE_VAL, &pll);
  uint16_t im = std::max<uint16_t>(this->im_ms_, this->budget_ + 5);
  ok &= this->wr32_(SYSTEM__INTERMEASUREMENT_PERIOD, (uint32_t) ((pll & 0x3FF) * im * 1.075f));

  ok &= this->wr8_(SYSTEM__INTERRUPT_CLEAR, 0x01);
  ok &= this->wr8_(SYSTEM__MODE_START, 0x40);   // continuous ranging
  if (!ok) {
    ESP_LOGE(TAG, "Initialisation failed");
    this->mark_failed();
    return;
  }
  this->rate_t0_ = millis();
}

bool VL53L1XComponent::set_budget_now(uint16_t ms) {
  if (this->is_failed())
    return false;
  uint16_t old = this->budget_;
  this->budget_ = ms;
  bool ok = this->wr8_(SYSTEM__MODE_START, 0x00);   // stop ranging
  if (!this->set_mode_and_budget_()) {
    this->budget_ = old;
    this->set_mode_and_budget_();
    ok = false;
  }
  uint16_t pll = 0;
  ok &= this->rd16_(RESULT__OSC_CALIBRATE_VAL, &pll);
  uint16_t im = std::max<uint16_t>(this->im_ms_, this->budget_ + 10);
  ok &= this->wr32_(SYSTEM__INTERMEASUREMENT_PERIOD, (uint32_t) ((pll & 0x3FF) * im * 1.075f));
  ok &= this->wr8_(SYSTEM__INTERRUPT_CLEAR, 0x01);
  ok &= this->wr8_(SYSTEM__MODE_START, 0x40);
  this->rate_n_ = 0;
  this->rate_t0_ = millis();
  ESP_LOGI(TAG, "Timing budget now %u ms (inter-measurement %u ms)%s", this->budget_, im, ok ? "" : " - I2C error");
  return ok;
}

bool VL53L1XComponent::set_roi_now(uint8_t n) {
  if (this->is_failed())
    return false;
  n = std::max<uint8_t>(4, std::min<uint8_t>(16, n));
  uint8_t centre = 199;
  if (n <= 10)
    this->rd8_(0x013E, &centre);                      // optical centre (factory value) for a small region
  // ST: a region larger than 10 x 10 must be centred on cell 199, or it falls partly off the array (garbage)
  bool ok = this->wr8_(SYSTEM__MODE_START, 0x00);     // stop ranging
  ok &= this->wr8_(0x007F, centre);                   // ROI_CONFIG__USER_ROI_CENTRE_SPAD
  ok &= this->wr8_(0x0080, (uint8_t) (((n - 1) << 4) | (n - 1)));   // ROI_CONFIG__USER_ROI_REQUESTED_GLOBAL_XY_SIZE
  this->roi_ = n;
  // a narrow region gets less light back: accept a weaker signal (the full cone keeps ST's 1024 kcps)
  ok &= this->set_signal_threshold(n < 16 ? 384 : 1024);
  ok &= this->set_budget_now(this->budget_);          // starts ranging again
  ESP_LOGI(TAG, "ROI now %ux%u%s", n, n, ok ? "" : " - I2C error");
  return ok;
}

void VL53L1XComponent::loop() {
  if (this->pauze_)
    return;
  uint32_t now = millis();
  if (now - this->last_poll_ < 15)
    return;
  this->last_poll_ = now;
  if (!this->data_ready_())
    return;
  // one read: 0x0089 (range status) .. 0x0099 (signal rate)
  uint8_t b[17];
  if (!this->rd_(RESULT__RANGE_STATUS, b, sizeof(b))) {
    this->status_set_warning();
    return;
  }
  this->wr8_(SYSTEM__INTERRUPT_CLEAR, 0x01);
  this->status_clear_warning();
  // a read that comes back all 0xFF (seen after switching budget / region) is not a measurement: skip it,
  // and restart ranging when it keeps happening
  if (b[0x96 - 0x89] == 0xFF && b[0x97 - 0x89] == 0xFF && b[0x98 - 0x89] == 0xFF && b[0x99 - 0x89] == 0xFF) {
    if (++this->glitches_ >= 5) {
      this->glitches_ = 0;
      ESP_LOGW(TAG, "Readings all 0xFF: restarting ranging");
      this->set_budget_now(this->budget_);
    }
    return;
  }
  this->glitches_ = 0;
  uint8_t raw = b[0] & 0x1F;
  // ST: VL53L1X_GetRangeStatus mapping
  switch (raw) {
    case 9: this->status_ = 0; break;
    case 6: this->status_ = 1; break;
    case 4: this->status_ = 2; break;
    case 8: this->status_ = 3; break;
    case 5: this->status_ = 4; break;
    case 3: this->status_ = 5; break;
    case 19: this->status_ = 6; break;
    case 7: this->status_ = 7; break;
    case 12: this->status_ = 9; break;
    case 18: this->status_ = 10; break;
    case 22: this->status_ = 11; break;
    case 23: this->status_ = 12; break;
    case 13: this->status_ = 13; break;
    default: this->status_ = 255; break;
  }
  float ruw = (float) ((b[0x96 - 0x89] << 8) | b[0x97 - 0x89]);
  this->dist_ = (uint16_t) std::max(0.0f, std::min(65000.0f, ruw * this->cal_k_ + this->cal_b_ + 0.5f));
  this->signal_kcps_ = ((b[0x98 - 0x89] << 8) | b[0x99 - 0x89]) * 8.0f;
  this->ambient_kcps_ = ((b[0x90 - 0x89] << 8) | b[0x91 - 0x89]) * 8.0f;   // RESULT__AMBIENT_COUNT_RATE_MCPS_SD
  this->count_++;
  this->rate_n_++;
  if (now - this->rate_t0_ >= 2000) {
    this->rate_ = this->rate_n_ * 1000.0f / (now - this->rate_t0_);
    this->rate_n_ = 0;
    this->rate_t0_ = now;
  }
  if (this->distance_sensor_ != nullptr && now - this->last_publish_ >= 1000) {
    this->last_publish_ = now;
    this->distance_sensor_->publish_state(this->valid() ? (float) this->dist_ : NAN);
  }
}

void VL53L1XComponent::dump_config() {
  ESP_LOGCONFIG(TAG, "VL53L1X laser distance:");
  LOG_I2C_DEVICE(this);
  ESP_LOGCONFIG(TAG, "  Model id 0x%04X, mode %s, timing budget %u ms, inter-measurement %u ms", this->model_id_,
                this->mode_ == 1 ? "short" : "long", this->budget_, this->im_ms_);
  if (this->is_failed())
    ESP_LOGE(TAG, "  Communication failed");
  LOG_SENSOR("  ", "Distance", this->distance_sensor_);
}

}  // namespace esphome::vl53l1x
