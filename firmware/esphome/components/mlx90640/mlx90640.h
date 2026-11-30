#pragma once
// M.A.R.S. 14 - MLX90640 32x24 thermal camera (Melexis library for the maths, own non-blocking frame reader).

#include <cstdint>
#include <string>

#include "esphome/core/component.h"
#include "esphome/components/i2c/i2c.h"
#include "esphome/components/sensor/sensor.h"

#include "MLX90640_API.h"

namespace esphome::mlx90640 {

static constexpr int COLS = 32;
static constexpr int ROWS = 24;
static constexpr int PIXELS = COLS * ROWS;

class MLX90640Component : public Component, public i2c::I2CDevice {
 public:
  void set_refresh_rate(uint8_t code) { this->rate_code_ = code; }
  void set_emissivity(float e) { this->emissivity_ = e; }
  void set_min_sensor(sensor::Sensor *s) { this->min_sensor_ = s; }
  void set_max_sensor(sensor::Sensor *s) { this->max_sensor_ = s; }
  void set_center_sensor(sensor::Sensor *s) { this->center_sensor_ = s; }
  void set_ambient_sensor(sensor::Sensor *s) { this->ambient_sensor_ = s; }

  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  // ---- values for the screen ----
  bool ready() const { return this->frames_ > 0; }          // at least one full image (both sub-pages)
  // pause reading (no I2C traffic) while nobody needs the image, e.g. in a guest program; finishes the frame first
  void set_pauze(bool p) { this->pauze_ = p; }
  uint32_t frame_count() const { return this->frames_; }    // increases with every new full image
  float min_temp() const { return this->min_; }
  float max_temp() const { return this->max_; }
  float center_temp() const { return this->center_; }
  float ambient_temp() const { return this->ta_; }
  float fps() const { return this->fps_; }                  // full images per second
  const float *temps() const { return this->to_; }          // 768 values, row-major (row 0 = first line)
  float emissivity() const { return this->emissivity_; }
  void set_emissivity_now(float e) { this->emissivity_ = e; }
  // change the sub-page rate while running (code as refresh_rate: 1 = 1 Hz, 3 = 4 Hz)
  void set_rate_now(uint8_t code) {
    if (this->params_ == nullptr || code == this->rate_code_) return;
    this->rate_code_ = code;
    MLX90640_SetRefreshRate(this->address_, code);
  }

  // Bilinear upscale of the 32x24 image into an RGB565 buffer (e.g. an LVGL canvas), colours from lo..hi.
  // stride = pixels per buffer line. mirror_x / flip_y fix the image orientation.
  void render_rgb565(uint16_t *dst, int w, int h, int stride, float lo, float hi, bool mirror_x, bool flip_y) const;
  // vertical colour scale, hot at the top
  void render_scale(uint16_t *dst, int w, int h, int stride) const;
  // Condensation view: every pixel compared with the dew point td. Colder than td = blue (condensation),
  // within `margin` degrees above td = orange..yellow (risk), the rest = grey by temperature.
  // Returns the share of the image (0..1) that is below td + margin.
  float render_dew(uint16_t *dst, int w, int h, int stride, float td, float margin, bool mirror_x, bool flip_y) const;
  // Save the current image to <basis>.BMP (320x240 + colour scale, as on screen) and <basis>.CSV
  // (all 768 temperatures), e.g. basis "/sd/MARS14/IR_2026-11-30_14-32-05". kop = extra first line(s) for the
  // CSV (e.g. "# opgeslagen ...\n"). Returns false on failure.
  bool save(const std::string &basis, float lo, float hi, bool mirror_x, bool flip_y, const std::string &kop = "") const;

  // used by the Melexis I2C shim functions
  int ee_read(uint16_t reg, uint16_t n, uint16_t *data);
  int ee_write(uint16_t reg, uint16_t value);
  int general_reset();

 protected:
  enum class State : uint8_t { IDLE, READ, CALC };
  void calc_subpage_();
  void build_lut_();
  // colour index (0..255) for one output line of a w x h upscaled image
  void row_index_(int y, int w, int h, float lo, float k, bool mirror_x, bool flip_y, uint8_t *idx) const;
  // interpolated temperatures for one output line
  void row_temps_(int y, int w, int h, bool mirror_x, bool flip_y, float *out) const;

  paramsMLX90640 *params_{nullptr};
  uint16_t frame_[834]{};           // 768 pixels + 64 aux + control register + sub-page number
  float to_[PIXELS]{};
  uint16_t lut_[256]{};
  uint8_t lut888_[256][3]{};        // same colours, full 8-bit RGB (for the BMP file)

  State state_{State::IDLE};
  uint16_t read_pos_{0};
  uint16_t status_{0};
  uint32_t last_poll_{0};
  bool seen_[2]{false, false};
  uint32_t frames_{0};
  uint32_t fps_t0_{0};
  uint32_t fps_n_{0};
  float fps_{0};
  uint32_t errors_{0};

  uint8_t rate_code_{3};
  float emissivity_{0.95f};
  float min_{NAN}, max_{NAN}, center_{NAN}, ta_{NAN};
  bool pauze_{false};
  int ext_error_{0};

  sensor::Sensor *min_sensor_{nullptr};
  sensor::Sensor *max_sensor_{nullptr};
  sensor::Sensor *center_sensor_{nullptr};
  sensor::Sensor *ambient_sensor_{nullptr};
};

}  // namespace esphome::mlx90640
