// M.A.R.S. 14 - MLX90640 thermal camera.
// The Melexis library does the calibration and temperature maths; the frame itself is read here in small
// chunks spread over several loop() calls, so the I2C bus and the screen are never blocked for long.

#include "mlx90640.h"
#include "MLX90640_I2C_Driver.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "esp_heap_caps.h"

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::mlx90640 {

static const char *const TAG = "mlx90640";
static MLX90640Component *g_mlx = nullptr;   // used by the Melexis I2C shim below

static constexpr uint16_t RAM_START = MLX90640_PIXEL_DATA_START_ADDRESS;   // 0x0400: 768 pixels + 64 aux
static constexpr uint16_t RAM_WORDS = MLX90640_PIXEL_NUM + MLX90640_AUX_NUM;
static constexpr uint16_t CHUNK = 64;              // words per I2C transfer (128 bytes, ~3 ms at 400 kHz)
static constexpr int CHUNKS_PER_LOOP = 4;
static constexpr float TA_SHIFT = 8.0f;            // Melexis: reflected temperature = Ta - 8 in open air

// ------------------------------------------------------------------ I2C helpers (big-endian 16-bit words)
int MLX90640Component::ee_read(uint16_t reg, uint16_t n, uint16_t *data) {
  uint8_t buf[CHUNK * 2];
  while (n > 0) {
    uint16_t k = std::min<uint16_t>(n, CHUNK);
    uint8_t addr[2] = {(uint8_t) (reg >> 8), (uint8_t) (reg & 0xFF)};
    if (this->write_read(addr, 2, buf, k * 2) != i2c::ERROR_OK)
      return -MLX90640_I2C_NACK_ERROR;
    for (uint16_t i = 0; i < k; i++)
      data[i] = (uint16_t) ((buf[2 * i] << 8) | buf[2 * i + 1]);
    reg += k;
    data += k;
    n -= k;
  }
  return MLX90640_NO_ERROR;
}

int MLX90640Component::ee_write(uint16_t reg, uint16_t value) {
  uint8_t buf[4] = {(uint8_t) (reg >> 8), (uint8_t) (reg & 0xFF), (uint8_t) (value >> 8), (uint8_t) (value & 0xFF)};
  if (this->write(buf, 4) != i2c::ERROR_OK)
    return -MLX90640_I2C_NACK_ERROR;
  uint16_t check = 0;
  if (this->ee_read(reg, 1, &check) != MLX90640_NO_ERROR)
    return -MLX90640_I2C_NACK_ERROR;
  return check == value ? MLX90640_NO_ERROR : -MLX90640_I2C_WRITE_ERROR;
}

int MLX90640Component::general_reset() {
  uint8_t cmd = 0x06;
  return this->bus_->write(0x00, &cmd, 1) == i2c::ERROR_OK ? MLX90640_NO_ERROR : -MLX90640_I2C_NACK_ERROR;
}

// ------------------------------------------------------------------ setup / loop
void MLX90640Component::setup() {
  g_mlx = this;
  const uint8_t a = this->address_;
  // calibration data (~5 KB) in PSRAM: internal RAM is needed for Wi-Fi, TLS and audio DMA
  this->params_ = (paramsMLX90640 *) heap_caps_calloc(1, sizeof(paramsMLX90640), MALLOC_CAP_SPIRAM);
  if (this->params_ == nullptr) this->params_ = new paramsMLX90640();
  uint16_t *ee = new uint16_t[MLX90640_EEPROM_DUMP_NUM];
  if (MLX90640_DumpEE(a, ee) != MLX90640_NO_ERROR) {
    ESP_LOGE(TAG, "Could not read the EEPROM (no camera at 0x%02X?)", a);
    delete[] ee;
    this->mark_failed();
    return;
  }
  this->ext_error_ = MLX90640_ExtractParameters(ee, this->params_);
  delete[] ee;
  if (this->ext_error_ != MLX90640_NO_ERROR)
    ESP_LOGW(TAG, "Calibration data reports error %d (bad pixels); continuing", this->ext_error_);
  if (MLX90640_SetRefreshRate(a, this->rate_code_) != MLX90640_NO_ERROR ||
      MLX90640_SetChessMode(a) != MLX90640_NO_ERROR)
    ESP_LOGW(TAG, "Could not set refresh rate / chess mode");
  this->build_lut_();
  this->fps_t0_ = millis();
}

void MLX90640Component::loop() {
  if (this->params_ == nullptr || (this->pauze_ && this->state_ == State::IDLE))
    return;
  const uint8_t a = this->address_;
  switch (this->state_) {
    case State::IDLE: {
      uint32_t now = millis();
      if (now - this->last_poll_ < 10)
        return;
      this->last_poll_ = now;
      if (MLX90640_I2CRead(a, MLX90640_STATUS_REG, 1, &this->status_) != MLX90640_NO_ERROR) {
        this->errors_++;
        this->status_set_warning();
        return;
      }
      if (!MLX90640_GET_DATA_READY(this->status_))
        return;
      MLX90640_I2CWrite(a, MLX90640_STATUS_REG, MLX90640_INIT_STATUS_VALUE);   // clear "new data"
      this->read_pos_ = 0;
      this->state_ = State::READ;
      return;
    }
    case State::READ: {
      for (int c = 0; c < CHUNKS_PER_LOOP && this->read_pos_ < RAM_WORDS; c++) {
        uint16_t k = std::min<uint16_t>(CHUNK, RAM_WORDS - this->read_pos_);
        if (this->ee_read(RAM_START + this->read_pos_, k, this->frame_ + this->read_pos_) != MLX90640_NO_ERROR) {
          this->errors_++;
          this->status_set_warning();
          this->state_ = State::IDLE;
          return;
        }
        this->read_pos_ += k;
      }
      if (this->read_pos_ < RAM_WORDS)
        return;
      uint16_t ctrl = 0;
      MLX90640_I2CRead(a, MLX90640_CTRL_REG, 1, &ctrl);
      this->frame_[832] = ctrl;
      this->frame_[833] = MLX90640_GET_FRAME(this->status_);
      this->state_ = State::CALC;
      return;
    }
    case State::CALC:
      this->calc_subpage_();
      this->state_ = State::IDLE;
      return;
  }
}

void MLX90640Component::calc_subpage_() {
  if (this->frame_[MLX90640_PIXEL_NUM] == 0x7FFF)   // aux data not valid (read during an update)
    return;
  this->status_clear_warning();
  const int sub = this->frame_[833];
  this->ta_ = MLX90640_GetTa(this->frame_, this->params_);
  MLX90640_CalculateTo(this->frame_, this->params_, this->emissivity_, this->ta_ - TA_SHIFT, this->to_);
  MLX90640_BadPixelsCorrection(this->params_->brokenPixels, this->to_, 1, this->params_);
  MLX90640_BadPixelsCorrection(this->params_->outlierPixels, this->to_, 1, this->params_);
  this->seen_[sub & 1] = true;
  if (!(this->seen_[0] && this->seen_[1]) || sub != 1)
    return;   // a full image = sub-page 0 + sub-page 1

  float mn = 1000, mx = -1000;
  for (int i = 0; i < PIXELS; i++) {
    float t = this->to_[i];
    if (std::isnan(t))
      continue;
    mn = std::min(mn, t);
    mx = std::max(mx, t);
  }
  this->min_ = mn;
  this->max_ = mx;
  const float *t = this->to_;
  this->center_ = (t[11 * COLS + 15] + t[11 * COLS + 16] + t[12 * COLS + 15] + t[12 * COLS + 16]) / 4.0f;
  this->frames_++;

  uint32_t now = millis();
  this->fps_n_++;
  if (now - this->fps_t0_ >= 2000) {
    this->fps_ = this->fps_n_ * 1000.0f / (now - this->fps_t0_);
    this->fps_n_ = 0;
    this->fps_t0_ = now;
    // sensors: at most every 2 s (Home Assistant does not need every image)
    if (this->min_sensor_ != nullptr)
      this->min_sensor_->publish_state(this->min_);
    if (this->max_sensor_ != nullptr)
      this->max_sensor_->publish_state(this->max_);
    if (this->center_sensor_ != nullptr)
      this->center_sensor_->publish_state(this->center_);
    if (this->ambient_sensor_ != nullptr)
      this->ambient_sensor_->publish_state(this->ta_);
  }
}

void MLX90640Component::dump_config() {
  ESP_LOGCONFIG(TAG, "MLX90640 thermal camera:");
  LOG_I2C_DEVICE(this);
  ESP_LOGCONFIG(TAG, "  Refresh code: %u (sub-pages), emissivity %.2f, calibration result %d", this->rate_code_,
                this->emissivity_, this->ext_error_);
  if (this->is_failed())
    ESP_LOGE(TAG, "  Communication failed");
  LOG_SENSOR("  ", "Min", this->min_sensor_);
  LOG_SENSOR("  ", "Max", this->max_sensor_);
  LOG_SENSOR("  ", "Centre", this->center_sensor_);
  LOG_SENSOR("  ", "Ambient", this->ambient_sensor_);
}

// ------------------------------------------------------------------ colours
static inline uint16_t rgb565(int r, int g, int b) {
  return (uint16_t) (((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

void MLX90640Component::build_lut_() {
  // "iron": black - deep blue - purple - red - orange - yellow - near white
  struct Stop {
    float p;
    int r, g, b;
  };
  static const Stop stops[] = {{0.00f, 0, 0, 0},       {0.15f, 30, 0, 100},   {0.35f, 130, 0, 150},
                               {0.55f, 225, 40, 60},   {0.72f, 250, 120, 0},  {0.88f, 255, 210, 40},
                               {1.00f, 255, 255, 230}};
  for (int i = 0; i < 256; i++) {
    float p = i / 255.0f;
    int s = 0;
    while (s < 5 && p > stops[s + 1].p)
      s++;
    float f = (p - stops[s].p) / (stops[s + 1].p - stops[s].p);
    f = std::max(0.0f, std::min(1.0f, f));
    int r = (int) (stops[s].r + (stops[s + 1].r - stops[s].r) * f);
    int g = (int) (stops[s].g + (stops[s + 1].g - stops[s].g) * f);
    int b = (int) (stops[s].b + (stops[s + 1].b - stops[s].b) * f);
    this->lut_[i] = rgb565(r, g, b);
    this->lut888_[i][0] = (uint8_t) r;
    this->lut888_[i][1] = (uint8_t) g;
    this->lut888_[i][2] = (uint8_t) b;
  }
}

void MLX90640Component::row_index_(int y, int w, int h, float lo, float k, bool mirror_x, bool flip_y,
                                   uint8_t *idx) const {
  float sy = y * (ROWS - 1) / (float) (h - 1);
  if (flip_y)
    sy = (ROWS - 1) - sy;
  int y0 = std::min((int) sy, ROWS - 2);
  float fy = sy - y0;
  const float *r0 = this->to_ + y0 * COLS;
  const float *r1 = r0 + COLS;
  for (int x = 0; x < w; x++) {
    float sx = x * (COLS - 1) / (float) (w - 1);
    if (mirror_x)
      sx = (COLS - 1) - sx;
    int x0 = std::min((int) sx, COLS - 2);
    float fx = sx - x0;
    float a = r0[x0] + (r0[x0 + 1] - r0[x0]) * fx;
    float b = r1[x0] + (r1[x0 + 1] - r1[x0]) * fx;
    int i = (int) ((a + (b - a) * fy - lo) * k);
    idx[x] = (uint8_t) (i < 0 ? 0 : (i > 255 ? 255 : i));
  }
}

void MLX90640Component::row_temps_(int y, int w, int h, bool mirror_x, bool flip_y, float *out) const {
  float sy = y * (ROWS - 1) / (float) (h - 1);
  if (flip_y)
    sy = (ROWS - 1) - sy;
  int y0 = std::min((int) sy, ROWS - 2);
  float fy = sy - y0;
  const float *r0 = this->to_ + y0 * COLS;
  const float *r1 = r0 + COLS;
  for (int x = 0; x < w; x++) {
    float sx = x * (COLS - 1) / (float) (w - 1);
    if (mirror_x)
      sx = (COLS - 1) - sx;
    int x0 = std::min((int) sx, COLS - 2);
    float fx = sx - x0;
    float a = r0[x0] + (r0[x0 + 1] - r0[x0]) * fx;
    float b = r1[x0] + (r1[x0 + 1] - r1[x0]) * fx;
    out[x] = a + (b - a) * fy;
  }
}

float MLX90640Component::render_dew(uint16_t *dst, int w, int h, int stride, float td, float margin, bool mirror_x,
                                    bool flip_y) const {
  if (dst == nullptr || w < 2 || h < 2 || w > 480 || std::isnan(td))
    return 0;
  static float t[480];   // static: not 2 KB on the (8 KB) loop stack; only called from the main loop
  const float lo = this->min_, span = std::max(this->max_ - this->min_, 1.0f);
  uint32_t risk = 0;
  for (int y = 0; y < h; y++) {
    this->row_temps_(y, w, h, mirror_x, flip_y, t);
    uint16_t *out = dst + y * stride;
    for (int x = 0; x < w; x++) {
      float m = t[x] - td;   // degrees above the dew point
      if (m < 0) {           // condensation: blue, deeper blue the colder
        float f = std::min(1.0f, -m / 3.0f);
        out[x] = rgb565(40, (int) (150 - 110 * f), 255);
        risk++;
      } else if (m < margin) {   // risk zone: yellow (close to td) .. orange
        float f = m / margin;
        out[x] = rgb565(255, (int) (220 - 100 * f), 0);
        risk++;
      } else {               // safe: grey by temperature
        int g = 50 + (int) (110.0f * (t[x] - lo) / span);
        out[x] = rgb565(g, g, g + 10);
      }
    }
  }
  return risk / (float) (w * h);
}

void MLX90640Component::render_rgb565(uint16_t *dst, int w, int h, int stride, float lo, float hi, bool mirror_x,
                                      bool flip_y) const {
  if (dst == nullptr || w < 2 || h < 2 || w > 480)
    return;
  const float k = 255.0f / std::max(hi - lo, 0.1f);
  uint8_t idx[480];
  for (int y = 0; y < h; y++) {
    this->row_index_(y, w, h, lo, k, mirror_x, flip_y, idx);
    uint16_t *out = dst + y * stride;
    for (int x = 0; x < w; x++)
      out[x] = this->lut_[idx[x]];
  }
}

// ------------------------------------------------------------------ save to the micro-SD
static void put16(FILE *f, uint16_t v) { fputc(v & 0xFF, f); fputc(v >> 8, f); }
static void put32(FILE *f, uint32_t v) { put16(f, v & 0xFFFF); put16(f, v >> 16); }

std::string MLX90640Component::save(const std::string &dir, float lo, float hi, bool mirror_x, bool flip_y) const {
  if (!this->ready())
    return "";
  char p[48];
  int n = 1;
  for (; n < 1000; n++) {
    snprintf(p, sizeof(p), "%s/IR%03d.BMP", dir.c_str(), n);
    FILE *t = fopen(p, "rb");
    if (t == nullptr)
      break;
    fclose(t);
  }
  if (n >= 1000)
    return "";

  // --- BMP: 320x240 image, 8 px gap, 16 px colour scale (hot at the top); 24-bit, rows bottom-up
  static constexpr int IW = 320, IH = 240, GAP = 8, SW = 16, W = IW + GAP + SW;
  static constexpr int ROWB = W * 3;              // 1032, already a multiple of 4
  FILE *f = fopen(p, "wb");
  if (f == nullptr)
    return "";
  setvbuf(f, nullptr, _IOFBF, 4096);
  fputc('B', f);
  fputc('M', f);
  put32(f, 54 + ROWB * IH);
  put32(f, 0);
  put32(f, 54);
  put32(f, 40);
  put32(f, W);
  put32(f, IH);
  put16(f, 1);
  put16(f, 24);
  put32(f, 0);
  put32(f, ROWB * IH);
  put32(f, 2835);   // 72 dpi
  put32(f, 2835);
  put32(f, 0);
  put32(f, 0);
  const float k = 255.0f / std::max(hi - lo, 0.1f);
  uint8_t idx[IW];
  uint8_t row[ROWB];
  for (int yy = IH - 1; yy >= 0; yy--) {   // BMP stores the bottom line first
    this->row_index_(yy, IW, IH, lo, k, mirror_x, flip_y, idx);
    uint8_t *q = row;
    for (int x = 0; x < IW; x++, q += 3) {
      const uint8_t *c = this->lut888_[idx[x]];
      q[0] = c[2];
      q[1] = c[1];
      q[2] = c[0];
    }
    memset(q, 0, GAP * 3);
    q += GAP * 3;
    const uint8_t *c = this->lut888_[255 - (yy * 255) / (IH - 1)];
    for (int x = 0; x < SW; x++, q += 3) {
      q[0] = c[2];
      q[1] = c[1];
      q[2] = c[0];
    }
    fwrite(row, 1, ROWB, f);
  }
  bool ok = ferror(f) == 0;
  ok = (fclose(f) == 0) && ok;

  // --- CSV: the raw temperatures (24 lines of 32), plus the settings
  snprintf(p, sizeof(p), "%s/IR%03d.CSV", dir.c_str(), n);
  f = fopen(p, "w");
  if (f == nullptr)
    return "";
  fprintf(f, "# M.A.R.S. 14 warmtebeeld IR%03d, MLX90640 32x24, emissiviteit %.2f, sensor %.2f C\n", n,
          this->emissivity_, this->ta_);
  fprintf(f, "# min %.2f, max %.2f, midden %.2f, kleurbereik %.2f..%.2f, gespiegeld %d, omgedraaid %d\n", this->min_,
          this->max_, this->center_, lo, hi, mirror_x ? 1 : 0, flip_y ? 1 : 0);
  fprintf(f, "# rij 1 = bovenste lijn van de sensor (zonder spiegelen/omdraaien)\n");
  for (int r = 0; r < ROWS; r++) {
    for (int c = 0; c < COLS; c++)
      fprintf(f, c ? ",%.2f" : "%.2f", this->to_[r * COLS + c]);
    fputc('\n', f);
  }
  ok = (fclose(f) == 0) && ok;
  if (!ok)
    return "";
  snprintf(p, sizeof(p), "IR%03d", n);
  ESP_LOGI(TAG, "thermal image saved as %s/%s.BMP + .CSV", dir.c_str(), p);
  return p;
}

void MLX90640Component::render_scale(uint16_t *dst, int w, int h, int stride) const {
  if (dst == nullptr || h < 2)
    return;
  for (int y = 0; y < h; y++) {
    uint16_t c = this->lut_[255 - (y * 255) / (h - 1)];
    for (int x = 0; x < w; x++)
      dst[y * stride + x] = c;
  }
}

}  // namespace esphome::mlx90640

// ------------------------------------------------------------------ Melexis I2C driver shim
using esphome::mlx90640::g_mlx;

void MLX90640_I2CInit(void) {}
void MLX90640_I2CFreqSet(int freq) { (void) freq; }
int MLX90640_I2CGeneralReset(void) { return g_mlx ? g_mlx->general_reset() : -MLX90640_I2C_NACK_ERROR; }
int MLX90640_I2CRead(uint8_t slaveAddr, uint16_t startAddress, uint16_t nMemAddressRead, uint16_t *data) {
  (void) slaveAddr;
  return g_mlx ? g_mlx->ee_read(startAddress, nMemAddressRead, data) : -MLX90640_I2C_NACK_ERROR;
}
int MLX90640_I2CWrite(uint8_t slaveAddr, uint16_t writeAddress, uint16_t data) {
  (void) slaveAddr;
  return g_mlx ? g_mlx->ee_write(writeAddress, data) : -MLX90640_I2C_NACK_ERROR;
}
