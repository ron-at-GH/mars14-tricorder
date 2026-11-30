#include "mars_audio.h"

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

#include <cmath>
#include <cstring>
#include <cerrno>
#include <ctime>
#include <cstdlib>
#include <sys/stat.h>

#include "driver/sdmmc_host.h"
#include "esp_heap_caps.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"

namespace esphome::mars_audio {

static const char *const TAG = "mars_audio";
static const char *const MOUNT = "/sd";
static const char *const DIR = "/sd/MARS14";
static constexpr size_t STREAM_SIZE = 192 * 1024;   // ~2 s audio at 48 kHz / 16 bit
static constexpr float LEVEL_OFFSET = 85.0f;        // dBFS -> approx. dB SPL with 42 dB mic gain (quiet room ~40); calibrate later

static float fft_re[FFT_N];
static float fft_im[FFT_N];
static float hann[FFT_N];

// in-place iterative radix-2 FFT
static void fft(float *re, float *im, int n) {
  for (int i = 1, j = 0; i < n; i++) {
    int bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
  }
  for (int len = 2; len <= n; len <<= 1) {
    float ang = -2.0f * (float) M_PI / len;
    float wr = cosf(ang), wi = sinf(ang);
    for (int i = 0; i < n; i += len) {
      float cr = 1.0f, ci = 0.0f;
      for (int k = 0; k < len / 2; k++) {
        float ur = re[i + k], ui = im[i + k];
        float vr = re[i + k + len / 2] * cr - im[i + k + len / 2] * ci;
        float vi = re[i + k + len / 2] * ci + im[i + k + len / 2] * cr;
        re[i + k] = ur + vr; im[i + k] = ui + vi;
        re[i + k + len / 2] = ur - vr; im[i + k + len / 2] = ui - vi;
        float nr = cr * wr - ci * wi;
        ci = cr * wi + ci * wr; cr = nr;
      }
    }
  }
}

static void put_u32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void put_u16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }

void MarsAudio::setup() {
  if (!this->tz_.empty()) {   // libc local time = Dutch time (file names, FAT date/time on the card)
    setenv("TZ", this->tz_.c_str(), 1);
    tzset();
  }
  for (int i = 0; i < FFT_N; i++) hann[i] = 0.5f - 0.5f * cosf(2.0f * (float) M_PI * i / (FFT_N - 1));
  this->ring_ = (float *) heap_caps_calloc(FFT_N, sizeof(float), MALLOC_CAP_SPIRAM);

  // ---- micro-SD (SDMMC, 1-bit) ----
  sdmmc_host_t host = SDMMC_HOST_DEFAULT();
  host.max_freq_khz = SDMMC_FREQ_DEFAULT;
  sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
  slot.width = 1;
  slot.clk = (gpio_num_t) this->clk_;
  slot.cmd = (gpio_num_t) this->cmd_;
  slot.d0 = (gpio_num_t) this->d0_;
  slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
  esp_vfs_fat_sdmmc_mount_config_t mc{};
  mc.format_if_mount_failed = false;   // never wipe the user's card
  mc.max_files = 4;
  mc.allocation_unit_size = 16 * 1024;
  sdmmc_card_t *card = nullptr;
  esp_err_t err = esp_vfs_fat_sdmmc_mount(MOUNT, &host, &slot, &mc, &card);
  if (err == ESP_OK) {
    this->sd_ok_ = true;
    struct stat st;
    if (stat(DIR, &st) != 0 && mkdir(DIR, 0777) != 0) {
      ESP_LOGW(TAG, "mkdir %s failed: %s - using the card root", DIR, strerror(errno));
      this->dir_ = MOUNT;
    }
    ESP_LOGI(TAG, "micro-SD mounted: %s, %llu MB, files in %s", card->cid.name,
             ((uint64_t) card->csd.capacity) * card->csd.sector_size / (1024 * 1024), this->dir_.c_str());
    // free space: the first count walks the whole FAT (seconds on 32 GB), so do it in the background,
    // and again every 2 minutes; screens and the file page read the cached value
    xTaskCreatePinnedToCore([](void *arg) {
      auto *self = static_cast<MarsAudio *>(arg);
      for (;;) {
        self->free_mb_cache_ = self->sd_free_mb();
        vTaskDelay(pdMS_TO_TICKS(120000));
      }
    }, "mars_vrij", 3072, this, 1, nullptr, 0);
  } else {
    ESP_LOGW(TAG, "micro-SD not mounted: %s", esp_err_to_name(err));
  }

  // ---- recorder: stream buffer in PSRAM + writer task ----
  auto *storage = (uint8_t *) heap_caps_malloc(STREAM_SIZE + 1, MALLOC_CAP_SPIRAM);
  auto *sb = (StaticStreamBuffer_t *) heap_caps_malloc(sizeof(StaticStreamBuffer_t), MALLOC_CAP_INTERNAL);
  if (storage != nullptr && sb != nullptr) {
    this->stream_ = xStreamBufferCreateStatic(STREAM_SIZE, 1, storage, sb);
    xTaskCreatePinnedToCore(&MarsAudio::writer_task_, "mars_wr", 4096, this, 5, &this->writer_, 1);
  }

  // ---- speaker amplifier: off until we play something ----
  if (this->pa_ != nullptr) {
    this->pa_->setup();
    this->pa_->digital_write(false);
  }

  // ---- microphone ----
  if (this->mic_ != nullptr) {
    this->mic_->add_data_callback([this](const std::vector<uint8_t> &data) { this->on_audio_(data); });
    this->mic_->start();
  }
}

void MarsAudio::dump_config() {
  ESP_LOGCONFIG(TAG, "M.A.R.S. 14 audio:");
  ESP_LOGCONFIG(TAG, "  micro-SD: %s (CLK %d, CMD %d, D0 %d)", this->sd_ok_ ? "mounted" : "NOT mounted", this->clk_,
                this->cmd_, this->d0_);
  if (this->sd_ok_) ESP_LOGCONFIG(TAG, "  free: %.0f MB", this->sd_free_mb());
}

void MarsAudio::on_audio_(const std::vector<uint8_t> &data) {
  const int16_t *s = (const int16_t *) data.data();
  size_t n = data.size() / 2;
  int ch = (this->mic_ != nullptr) ? this->mic_->get_audio_stream_info().get_channels() : 1;
  size_t frames = ch == 2 ? n / 2 : n;
  // stereo stream: measure both slots and use the one that carries the microphone
  if (ch == 2) {
    for (size_t i = 0; i < frames; i++) {
      float l = s[2 * i], r = s[2 * i + 1];
      this->e_left_ += l * l;
      this->e_right_ += r * r;
    }
    this->e_frames_ += frames;
    if (this->e_frames_ >= this->sample_rate_ * 2) {   // every ~2 s
      float rl = sqrtf(this->e_left_ / this->e_frames_), rr = sqrtf(this->e_right_ / this->e_frames_);
      if (!this->recording_.load()) this->slot_ch_ = rr > rl ? 1 : 0;
      ESP_LOGD(TAG, "mic RMS left %.0f, right %.0f -> using %s", rl, rr, this->slot_ch_ ? "right" : "left");
      this->e_left_ = this->e_right_ = 0;
      this->e_frames_ = 0;
    }
  }
  if (this->mono_.size() < frames) this->mono_.resize(frames);
  for (size_t i = 0; i < frames; i++) this->mono_[i] = ch == 2 ? s[2 * i + this->slot_ch_] : s[i];
  if (this->ring_ != nullptr) {
    for (size_t i = 0; i < frames; i++) {
      this->ring_[this->ring_pos_] = this->mono_[i] / 32768.0f;
      this->ring_pos_ = (this->ring_pos_ + 1) % FFT_N;
    }
    this->new_samples_ += frames;
  }
  if (this->recording_.load() && !this->stop_req_.load() && this->stream_ != nullptr)
    xStreamBufferSend(this->stream_, this->mono_.data(), frames * 2, 0);   // mono WAV; never block the audio path
}

void MarsAudio::loop() {
  if (this->mic_ != nullptr && this->mic_->is_running())
    this->sample_rate_ = this->mic_->get_audio_stream_info().get_sample_rate();
  uint32_t now = millis();
  if (!this->frozen_ && this->new_samples_ >= FFT_N / 2 && now - this->last_fft_ >= 50) {
    this->last_fft_ = now;
    this->new_samples_ = 0;
    this->run_fft_();
  }
  if (this->recording_.load() && !this->stop_req_.load() && this->rec_seconds() >= this->max_rec_s_) this->rec_stop();
  if (this->play_state_ != PLAY_IDLE) this->play_loop_();
  if (this->radio_state_ != RADIO_OFF) this->radio_loop_();
}

// ---------------------------------------------------------------- playback
static constexpr size_t PLAY_CHUNK = 4096;

bool MarsAudio::play_slot(int slot) {
  if (this->spk_ == nullptr || !this->sd_ok_ || this->recording_.load() || this->radio_active() || slot < 1 ||
      slot > N_SLOTS)
    return false;
  if (this->play_state_ != PLAY_IDLE) this->play_stop();
  this->play_file_ = fopen(this->slot_path_(slot).c_str(), "rb");
  if (this->play_file_ == nullptr) return false;
  fseek(this->play_file_, 44, SEEK_SET);   // skip the WAV header (we wrote it ourselves: 16 bit mono)
  if (this->play_buf_ == nullptr) this->play_buf_ = (uint8_t *) heap_caps_malloc(PLAY_CHUNK, MALLOC_CAP_SPIRAM);
  if (this->play_mono_ == nullptr) this->play_mono_ = (int16_t *) heap_caps_malloc(PLAY_CHUNK / 2, MALLOC_CAP_SPIRAM);
  this->play_len_ = this->play_off_ = 0;
  this->play_bytes_ = 0;
  this->beep_mode_ = false;
  this->beep_pending_ = false;
  if (this->mic_ != nullptr) this->mic_->stop();   // free the shared I2S bus
  this->play_state_ = PLAY_WAIT_MIC;
  ESP_LOGI(TAG, "playing %s", this->slot_path_(slot).c_str());
  return true;
}

// ---------------------------------------------------------------- volume
// ES8311 DAC volume register: 0xBF (= 0.749 in ESPHome's 0..1 scale) is 0 dB, 0.5 dB per register step.
// 10 steps of 4 dB: 1 = -29 dB ... 6 = -9 dB (the old step 2) ... 10 = +7 dB
void MarsAudio::set_volume_level(int level) {
  this->vol_level_ = std::max(1, std::min(10, level));
  float db = -33.0f + 4.0f * this->vol_level_;
  float reg = 191.0f + 2.0f * db;
  this->vol_ = reg / 255.0f;
  if (this->spk_ != nullptr && this->play_state_ == PLAY_RUN) this->spk_->set_volume(this->vol_);   // also while playing
  if (this->mp_ != nullptr && this->radio_state_ == RADIO_PLAY) this->mp_->make_call().set_volume(this->vol_).perform();
  ESP_LOGI(TAG, "volume step %d of 10 (%+.0f dB)", this->vol_level_, db);
}

// ---------------------------------------------------------------- internet radio
bool MarsAudio::radio_play(const std::string &url) {
  if (this->mp_ == nullptr || this->recording_.load()) return false;
  if (this->radio_state_ == RADIO_PLAY) {   // another station: just switch the stream
    this->radio_url_ = url;
    this->radio_retry_ = 0;
    this->radio_t0_ = millis();
    this->mp_->make_call().set_volume(this->vol_).set_media_url(url).set_announcement(true).perform();
    ESP_LOGI(TAG, "radio: switch to %s", url.c_str());
    return true;
  }
  if (this->play_state_ != PLAY_IDLE) this->play_stop();   // recording playback / tone / click: stop first
  this->radio_url_ = url;
  this->radio_failed_ = false;
  this->radio_retry_ = 0;
  if (this->mic_ != nullptr) this->mic_->stop();           // the speaker needs the shared I2S bus
  this->radio_state_ = RADIO_START;
  this->radio_t0_ = millis();
  return true;
}

void MarsAudio::radio_stop() {
  if (this->radio_state_ == RADIO_OFF || this->radio_state_ == RADIO_STOP) return;
  if (this->mp_ != nullptr && this->radio_state_ == RADIO_PLAY)
    this->mp_->make_call().set_command(media_player::MEDIA_PLAYER_COMMAND_STOP).perform();
  this->radio_state_ = RADIO_STOP;
  this->radio_t0_ = millis();
}

void MarsAudio::radio_loop_() {
  uint32_t now = millis();
  switch (this->radio_state_) {
    case RADIO_START:   // wait until the microphone and any earlier sound have really stopped
      if (this->mic_ != nullptr && this->mic_->is_running()) this->mic_->stop();   // something restarted it
      if ((this->mic_ == nullptr || this->mic_->is_stopped()) && this->play_state_ == PLAY_IDLE &&
          this->spk_->is_stopped()) {
        if (this->pa_ != nullptr) this->pa_->digital_write(true);
        this->mp_->make_call().set_volume(this->vol_).set_media_url(this->radio_url_).set_announcement(true).perform();
        ESP_LOGI(TAG, "radio: playing %s", this->radio_url_.c_str());
        this->radio_state_ = RADIO_PLAY;
        this->radio_t0_ = now;
      }
      break;
    case RADIO_PLAY:    // stream ended or failed: first retry a failed start (flaky networks), then clean up
      if (now - this->radio_t0_ > 1500 && this->mp_->state == media_player::MEDIA_PLAYER_STATE_IDLE &&
          now - this->radio_t0_ < 15000 && this->radio_retry_ < 2) {
        this->radio_retry_++;
        ESP_LOGW(TAG, "radio: start failed, retry %d of 2", this->radio_retry_);
        this->mp_->make_call().set_volume(this->vol_).set_media_url(this->radio_url_).set_announcement(true).perform();
        this->radio_t0_ = now;
      } else if (now - this->radio_t0_ > 8000 && this->mp_->state == media_player::MEDIA_PLAYER_STATE_IDLE) {
        ESP_LOGW(TAG, "radio: stream stopped by itself");
        this->radio_failed_ = true;
        this->radio_state_ = RADIO_STOP;
        this->radio_t0_ = now;
      }
      break;
    case RADIO_STOP:    // wait for the speaker, then amplifier off and microphone back
      if (this->spk_->is_stopped() || now - this->radio_t0_ > 3000) {
        if (this->pa_ != nullptr) this->pa_->digital_write(false);
        if (this->mic_ != nullptr) this->mic_->start();
        ESP_LOGI(TAG, "radio: stopped, microphone restarted");
        this->radio_state_ = RADIO_OFF;
      }
      break;
    default:
      break;
  }
}

// ---------------------------------------------------------------- tone generator
bool MarsAudio::tone_start(int shape, float hz) {
  if (this->spk_ == nullptr || this->recording_.load() || this->radio_active()) return false;
  if (this->play_state_ == PLAY_DRAIN) return false;   // previous sound still stopping: tap again in a moment
  if (this->play_state_ != PLAY_IDLE && !this->beep_mode_ && !this->gen_mode_) return false;   // a recording plays
  this->gen_shape_ = shape;
  this->gen_hz_ = hz;
  this->gen_phase_ = 0;
  this->gen_t_ = 0;
  if (this->play_buf_ == nullptr) this->play_buf_ = (uint8_t *) heap_caps_malloc(PLAY_CHUNK, MALLOC_CAP_SPIRAM);
  if (this->play_mono_ == nullptr) this->play_mono_ = (int16_t *) heap_caps_malloc(PLAY_CHUNK / 2, MALLOC_CAP_SPIRAM);
  if (this->play_buf_ == nullptr || this->play_mono_ == nullptr) return false;
  this->beep_mode_ = false;
  this->beep_pending_ = false;
  this->gen_mode_ = true;
  this->play_len_ = this->play_off_ = 0;
  this->play_bytes_ = 0;
  if (this->play_state_ == PLAY_IDLE) {
    if (this->mic_ != nullptr) this->mic_->stop();
    this->play_state_ = PLAY_WAIT_MIC;
  }
  ESP_LOGI(TAG, "tone generator: shape %d, %.0f Hz", shape, hz);
  return true;
}

void MarsAudio::tone_stop() {
  if (!this->gen_mode_ || this->play_state_ == PLAY_IDLE) return;
  this->play_stop();   // speaker stops, then the microphone comes back (PLAY_DRAIN)
}

// ---------------------------------------------------------------- key click
// Uses the same path as playback (microphone off -> speaker on -> microphone back), with a generated tone.
void MarsAudio::beep(float hz, int ms) {
  if (!this->beep_on_ || this->spk_ == nullptr || this->recording_.load() || this->radio_active()) return;
  if (this->play_state_ != PLAY_IDLE && !this->beep_mode_) return;   // a recording is playing: no clicks over it
  // A click that is still on its way (speaker starting, lead-in silence, tone) is left alone: restarting it here
  // used to reset it to the start each time, so fast clicks (the WIFI geiger close to the router, every 150 ms)
  // never reached their tone and the speaker went silent. Once its tone has sounded, the next click is queued.
  bool onderweg = this->play_state_ == PLAY_WAIT_MIC ||
                  (this->play_state_ == PLAY_RUN && this->beep_pos_ < this->beep_pre_ + this->beep_tone_);
  if (onderweg) return;
  this->beep_hz_ = hz;
  // 60 ms silence first (the NS4150B amplifier and the I2S speaker need a moment; without it a short click is
  // sometimes lost completely), then the tone, then 30 ms silence so finish() never cuts the tail
  this->beep_pre_ = (uint32_t) (this->sample_rate_ * 60 / 1000);
  this->beep_tone_ = (uint32_t) (this->sample_rate_ * ms / 1000);
  uint32_t n = this->beep_pre_ + this->beep_tone_ + (uint32_t) (this->sample_rate_ * 30 / 1000);
  if (this->play_state_ != PLAY_IDLE) {   // previous click in its tail or still finishing: play again right after it
    this->beep_total_ = n;
    this->beep_pending_ = true;
    return;
  }
  this->beep_total_ = this->beep_left_ = n;
  this->beep_pos_ = 0;
  if (this->play_buf_ == nullptr) this->play_buf_ = (uint8_t *) heap_caps_malloc(PLAY_CHUNK, MALLOC_CAP_SPIRAM);
  if (this->play_mono_ == nullptr) this->play_mono_ = (int16_t *) heap_caps_malloc(PLAY_CHUNK / 2, MALLOC_CAP_SPIRAM);
  if (this->play_buf_ == nullptr || this->play_mono_ == nullptr) return;
  this->play_len_ = this->play_off_ = 0;
  this->play_bytes_ = 0;
  this->beep_mode_ = true;
  if (this->mic_ != nullptr) this->mic_->stop();
  this->play_state_ = PLAY_WAIT_MIC;
}

void MarsAudio::play_stop() {
  if (this->play_state_ == PLAY_IDLE) return;
  if (this->spk_ != nullptr) this->spk_->stop();
  if (this->play_file_ != nullptr) { fclose(this->play_file_); this->play_file_ = nullptr; }
  this->play_state_ = PLAY_DRAIN;   // wait until the speaker has stopped, then restart the microphone
}

void MarsAudio::play_loop_() {
  switch (this->play_state_) {
    case PLAY_WAIT_MIC:
      // ESPHome's microphone ignores stop() while its state is still STOPPED, also right after start() (the start
      // only takes effect in the microphone's own loop). Clicks in quick succession (WIFI geiger close to the
      // router) hit exactly that: drain -> start() -> next click -> stop() ignored -> the microphone starts anyway
      // and this state waited for it forever: no sound at all any more. So: ask again while it is not stopped.
      if (this->mic_ != nullptr && !this->mic_->is_stopped()) {
        uint32_t nu = millis();
        if (this->wacht_mic_t_ == 0) {
          this->wacht_mic_t_ = nu;
        } else if (nu - this->wacht_mic_t_ > 200) {
          ESP_LOGW(TAG, "microphone did not stop: asking again");
          this->mic_->stop();
          this->wacht_mic_t_ = nu;
        }
      }
      if (this->mic_ == nullptr || this->mic_->is_stopped()) {
        this->wacht_mic_t_ = 0;
        this->spk_->set_audio_stream_info(audio::AudioStreamInfo(16, 2, this->sample_rate_));   // stereo, like the factory firmware
        if (this->pa_ != nullptr) this->pa_->digital_write(true);   // NS4150B on (PA_CTRL)
        this->spk_->set_volume(this->vol_);
        this->spk_->set_mute_state(false);
        this->spk_->start();
        if (!this->beep_mode_) ESP_LOGI(TAG, "playback: microphone stopped, speaker started");
        this->play_state_ = PLAY_RUN;
      }
      break;
    case PLAY_RUN: {
      // fill the speaker buffer as far as it takes data now (the screen can keep the loop busy for a while)
      for (int round = 0; round < 16; round++) {
        if (this->play_off_ >= this->play_len_) {
          // read mono samples and duplicate them to left + right
          size_t got;
          if (this->gen_mode_) {   // tone generator: never ends by itself
            got = PLAY_CHUNK / 4;
            const float sr = (float) this->sample_rate_;
            for (size_t i = 0; i < got; i++) {
              float f = this->gen_hz_;
              if (this->gen_shape_ == 3) {   // sweep: 100 Hz -> 10 kHz logarithmic in 10 s, then again
                float t = (this->gen_t_ % (uint32_t) (10 * sr)) / sr;
                f = 100.0f * powf(100.0f, t / 10.0f);
              }
              this->gen_t_++;
              this->gen_phase_ += f / sr;
              if (this->gen_phase_ >= 1.0f) this->gen_phase_ -= 1.0f;
              float s;
              switch (this->gen_shape_) {
                case 1: s = this->gen_phase_ < 0.5f ? 0.55f : -0.55f; break;   // square (sounds louder: lower)
                case 2:                                                         // white noise
                  this->gen_rng_ = this->gen_rng_ * 1664525u + 1013904223u;
                  s = ((int32_t) (this->gen_rng_ >> 8) / 8388608.0f - 1.0f) * 0.6f;
                  break;
                default: s = sinf(6.2831853f * this->gen_phase_); break;
              }
              this->play_mono_[i] = (int16_t) (s * 11000.0f);   // about -9 dBFS for the sine
              this->gen_now_hz_ = f;
            }
          } else if (this->beep_mode_) {   // generated click: sine with 4 ms fade in/out (no "tick" from the edges)
            got = std::min<uint32_t>(this->beep_left_, PLAY_CHUNK / 4);
            const float sr = (float) this->sample_rate_, fade = 0.004f * sr;
            for (size_t i = 0; i < got; i++) {
              uint32_t k = this->beep_pos_ + i;
              if (k < this->beep_pre_ || k >= this->beep_pre_ + this->beep_tone_) {
                this->play_mono_[i] = 0;   // silence before / after the tone
                continue;
              }
              uint32_t t = k - this->beep_pre_;
              float env = std::min(1.0f, std::min((float) t, (float) (this->beep_tone_ - t)) / fade);
              // -21 dBFS: a click, clearly softer than speech at the same volume step
              this->play_mono_[i] = (int16_t) (2900.0f * env * sinf(6.2831853f * this->beep_hz_ * t / sr));
            }
            this->beep_pos_ += got;
            this->beep_left_ -= got;
          } else {
            got = this->play_file_ != nullptr ? fread(this->play_mono_, 2, PLAY_CHUNK / 4, this->play_file_) : 0;
          }
          int16_t *st = (int16_t *) this->play_buf_;
          for (size_t i = 0; i < got; i++) st[2 * i] = st[2 * i + 1] = this->play_mono_[i];
          this->play_len_ = got * 4;
          this->play_off_ = 0;
          if (this->play_len_ == 0) {   // end of the file: let the speaker play out its buffer
            if (this->play_file_ != nullptr) { fclose(this->play_file_); this->play_file_ = nullptr; }
            this->spk_->finish();
            if (!this->beep_mode_) ESP_LOGI(TAG, "playback: end of file after %.1f s", this->play_seconds());
            this->play_state_ = PLAY_DRAIN;
            break;
          }
        }
        size_t n = this->spk_->play(this->play_buf_ + this->play_off_, this->play_len_ - this->play_off_, 0);
        this->play_off_ += n;
        this->play_bytes_ += n / 2;   // count in mono bytes (for the timer)
        if (n == 0) break;            // speaker buffer full: continue next loop
      }
      break;
    }
    case PLAY_DRAIN:
      if (this->spk_->is_stopped()) {
        if (this->beep_mode_ && this->beep_pending_) {   // another click was asked: play it, microphone stays off
          this->beep_pending_ = false;
          this->beep_left_ = this->beep_total_;
          this->beep_pos_ = 0;
          this->play_len_ = this->play_off_ = 0;
          this->play_state_ = PLAY_WAIT_MIC;
          break;
        }
        // the radio may be waiting for this sound (the key click of the station button) to finish: then the
        // I2S bus and the amplifier belong to the radio, so do not give the bus back to the microphone
        if (this->radio_state_ == RADIO_OFF) {
          if (this->mic_ != nullptr) this->mic_->start();
          if (this->pa_ != nullptr) this->pa_->digital_write(false);  // amplifier off again
        }
        if (!this->beep_mode_) ESP_LOGI(TAG, "playback: speaker stopped, microphone restarted");
        this->beep_mode_ = false;
        this->gen_mode_ = false;
        this->play_state_ = PLAY_IDLE;
      }
      break;
    default:
      break;
  }
}

void MarsAudio::run_fft_() {
  double sq = 0;
  for (int i = 0; i < FFT_N; i++) {
    float v = this->ring_[(this->ring_pos_ + i) % FFT_N];
    sq += v * v;
    fft_re[i] = v * hann[i];
    fft_im[i] = 0.0f;
  }
  float rms = sqrtf(sq / FFT_N);
  this->level_db_ = 20.0f * log10f(rms + 1e-9f) + LEVEL_OFFSET;   // dBFS -> rough dB SPL (not calibrated)
  fft(fft_re, fft_im, FFT_N);

  const float bin_hz = (float) this->sample_rate_ / FFT_N;
  const int half = FFT_N / 2;
  float best = 0;
  int best_k = 0;
  for (int k = 1; k < half; k++) {
    float m = sqrtf(fft_re[k] * fft_re[k] + fft_im[k] * fft_im[k]) / (FFT_N / 4.0f);
    fft_re[k] = m;   // reuse as magnitude
    if (k * bin_hz >= 50.0f && m > best) { best = m; best_k = k; }
  }
  if (best_k > 1 && best_k < half - 1) {   // parabolic interpolation around the peak
    float a = fft_re[best_k - 1], b = fft_re[best_k], c = fft_re[best_k + 1];
    float den = a - 2 * b + c;
    float d = den != 0 ? 0.5f * (a - c) / den : 0;
    this->peak_hz_ = (best_k + d) * bin_hz;
  }
  for (int b = 0; b < N_BANDS; b++) {
    float f0 = 50.0f * powf(400.0f, (float) b / N_BANDS);
    float f1 = 50.0f * powf(400.0f, (float) (b + 1) / N_BANDS);
    int k0 = std::max(1, (int) floorf(f0 / bin_hz));
    int k1 = std::min(half - 1, std::max(k0, (int) floorf(f1 / bin_hz)));
    float m = 0;
    for (int k = k0; k <= k1; k++) m = std::max(m, fft_re[k]);
    float db = 20.0f * log10f(m + 1e-9f);                 // 0 dB = full-scale sine
    float v = std::max(0.0f, std::min(100.0f, (db + 80.0f) * 1.25f));
    this->bands_[b] = v > this->bands_[b] ? v : this->bands_[b] * 0.75f + v * 0.25f;   // fast attack, slow decay
  }
}

// ---------------------------------------------------------------- micro-SD helpers
float MarsAudio::sd_free_mb() {
  if (!this->sd_ok_) return 0;
  uint64_t total = 0, free_b = 0;
  if (esp_vfs_fat_info(MOUNT, &total, &free_b) != ESP_OK) return 0;
  return free_b / 1048576.0f;
}

std::string MarsAudio::slot_path_(int slot) const {
  char p[32];
  snprintf(p, sizeof(p), "%s/M%d.WAV", this->dir_.c_str(), slot);
  return p;
}

// ---------------------------------------------------------------- recorder
bool MarsAudio::rec_start(int slot) {
  if (this->radio_active()) return false;   // the microphone is off while the radio plays
  if (!this->sd_ok_ || this->recording_.load() || this->stream_ == nullptr || slot < 1 || slot > N_SLOTS) {
    ESP_LOGW(TAG, "rec_start(%d) refused: sd %d, recording %d, stream %d", slot, this->sd_ok_, (int) this->recording_.load(),
             this->stream_ != nullptr);
    return false;
  }
  this->rec_file_ = fopen(this->slot_path_(slot).c_str(), "wb");
  if (this->rec_file_ == nullptr) {
    ESP_LOGW(TAG, "cannot open %s: %s", this->slot_path_(slot).c_str(), strerror(errno));
    return false;
  }
  uint8_t h[44] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0};
  put_u32(h + 24, this->sample_rate_);
  put_u32(h + 28, this->sample_rate_ * 2);   // byte rate: mono, 16 bit
  put_u16(h + 32, 2);
  put_u16(h + 34, 16);
  memcpy(h + 36, "data", 4);
  fwrite(h, 1, sizeof(h), this->rec_file_);
  xStreamBufferReset(this->stream_);
  this->rec_bytes_ = 0;
  this->rec_slot_ = slot;
  this->stop_req_ = false;
  this->recording_ = true;
  this->slot_cache_ok_ = false;
  ESP_LOGI(TAG, "recording to %s", this->slot_path_(slot).c_str());
  return true;
}

void MarsAudio::rec_stop() {
  if (this->recording_.load()) this->stop_req_ = true;   // the writer task finishes the file
}

float MarsAudio::rec_seconds() const { return this->rec_bytes_.load() / (float) (this->sample_rate_ * 2); }

void MarsAudio::writer_task_(void *arg) {
  auto *self = (MarsAudio *) arg;
  static uint8_t buf[4096];
  for (;;) {
    if (!self->recording_.load()) {
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }
    size_t n = xStreamBufferReceive(self->stream_, buf, sizeof(buf), pdMS_TO_TICKS(50));
    if (n > 0 && self->rec_file_ != nullptr) {
      fwrite(buf, 1, n, self->rec_file_);
      self->rec_bytes_ += n;
    }
    if (self->stop_req_.load() && xStreamBufferIsEmpty(self->stream_)) {
      if (self->rec_file_ != nullptr) {
        uint8_t v[4];
        uint32_t data = self->rec_bytes_.load();
        put_u32(v, 36 + data);
        fseek(self->rec_file_, 4, SEEK_SET);
        fwrite(v, 1, 4, self->rec_file_);
        put_u32(v, data);
        fseek(self->rec_file_, 40, SEEK_SET);
        fwrite(v, 1, 4, self->rec_file_);
        fclose(self->rec_file_);
        self->rec_file_ = nullptr;
      }
      ESP_LOGI(TAG, "recording finished: %.1f s", self->rec_seconds());
      self->slot_cache_ok_ = false;
      self->stop_req_ = false;
      self->recording_ = false;
    }
  }
}

float MarsAudio::slot_seconds(int slot) {
  if (slot < 1 || slot > N_SLOTS) return 0;
  if (!this->slot_cache_ok_) {
    for (int s = 1; s <= N_SLOTS; s++) {
      struct stat st;
      this->slot_cache_[s] = (this->sd_ok_ && stat(this->slot_path_(s).c_str(), &st) == 0 && st.st_size > 44)
                                 ? (st.st_size - 44) / (float) (this->sample_rate_ * 2)
                                 : 0.0f;
    }
    this->slot_cache_ok_ = true;
  }
  return this->slot_cache_[slot];
}

bool MarsAudio::slot_delete(int slot) {
  if (!this->sd_ok_ || (this->recording_.load() && this->rec_slot_ == slot)) return false;
  this->slot_cache_ok_ = false;
  return remove(this->slot_path_(slot).c_str()) == 0;
}

// ---------------------------------------------------------------- date/time stamp for file names
// the clock counts as set from 2025 on (HA time sync, or the PCF85063 RTC read at boot)
static bool clock_set(struct tm *t) {
  time_t now = time(nullptr);
  localtime_r(&now, t);
  return t->tm_year + 1900 >= 2025;
}

std::string MarsAudio::stamp_line(const char *word) {
  struct tm t;
  if (!clock_set(&t)) return "";
  char b[64];
  strftime(b, sizeof(b), "%Y-%m-%d %H:%M:%S", &t);
  return std::string("# ") + word + " " + b + "\n";
}

std::string MarsAudio::new_file(const char *prefix, const char *ext, std::string *kort) const {
  auto vrij = [&](const std::string &basis) {
    struct stat st;
    if (ext != nullptr) return stat((basis + "." + ext).c_str(), &st) != 0;
    return stat((basis + ".BMP").c_str(), &st) != 0 && stat((basis + ".CSV").c_str(), &st) != 0;
  };
  std::string basis;
  struct tm t;
  if (clock_set(&t)) {
    char b[32], k[16];
    strftime(b, sizeof(b), "_%Y-%m-%d_%H-%M-%S", &t);
    strftime(k, sizeof(k), " %H:%M:%S", &t);
    basis = this->dir_ + "/" + prefix + b;
    if (!vrij(basis)) {   // twice in the same second: _2, _3, ...
      for (int i = 2; i < 100; i++)
        if (vrij(basis + "_" + std::to_string(i))) { basis += "_" + std::to_string(i); break; }
    }
    if (kort != nullptr) *kort = std::string(prefix) + k;
  } else {
    char b[16];
    for (int i = 1; i < 1000; i++) {
      snprintf(b, sizeof(b), "%s%03d", prefix, i);
      basis = this->dir_ + "/" + b;
      if (vrij(basis)) break;
    }
    if (kort != nullptr) *kort = b;
  }
  return ext != nullptr ? basis + "." + ext : basis;
}

// ---------------------------------------------------------------- analyser snapshot (CSV)
bool MarsAudio::save_spectrum() {
  if (!this->sd_ok_) return false;
  std::string kort;
  std::string pad = this->new_file("SPEC", "CSV", &kort);
  const char *p = pad.c_str();
  FILE *f = fopen(p, "w");
  if (f == nullptr) return false;
  fputs(stamp_line("opgeslagen").c_str(), f);
  fprintf(f, "band,van_hz,tot_hz,niveau_0_100\n");
  for (int b = 0; b < N_BANDS; b++)
    fprintf(f, "%d,%.0f,%.0f,%.1f\n", b + 1, 50.0f * powf(400.0f, (float) b / N_BANDS),
            50.0f * powf(400.0f, (float) (b + 1) / N_BANDS), this->bands_[b]);
  fprintf(f, "piek_hz,%.1f\nniveau_db,%.1f\n", this->peak_hz_, this->level_db_);
  fclose(f);
  this->last_saved_ = kort;
  ESP_LOGI(TAG, "spectrum saved to %s", p);
  return true;
}

// ---------------------------------------------------------------- registratie (CSV)
bool MarsAudio::log_start(const char *header) {
  if (!this->sd_ok_ || this->log_file_ != nullptr) return false;
  std::string pad = this->new_file("REG", "CSV", &this->log_short_);
  const char *p = pad.c_str();
  this->log_file_ = fopen(p, "w");
  if (this->log_file_ == nullptr) return false;
  fputs(stamp_line("gestart").c_str(), this->log_file_);
  fputs(header, this->log_file_);
  fputc('\n', this->log_file_);
  fflush(this->log_file_);
  this->log_lines_ = 0;
  this->log_name_ = p + this->dir_.size() + 1;
  ESP_LOGI(TAG, "logging to %s", p);
  return true;
}

bool MarsAudio::log_line(const std::string &line) {
  if (this->log_file_ == nullptr) return false;
  fputs(line.c_str(), this->log_file_);
  fputc('\n', this->log_file_);
  fflush(this->log_file_);
  this->log_lines_++;
  return true;
}

void MarsAudio::log_stop() {
  if (this->log_file_ != nullptr) {
    fclose(this->log_file_);
    this->log_file_ = nullptr;
    ESP_LOGI(TAG, "logging stopped: %d lines", this->log_lines_);
  }
}

}  // namespace esphome::mars_audio
