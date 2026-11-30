#pragma once
// M.A.R.S. 14 - audio analyser, WAV recorder and CSV logging on the micro-SD.

#include "esphome/core/component.h"
#include "esphome/core/gpio.h"
#include "esphome/components/microphone/microphone.h"
#include "esphome/components/speaker/speaker.h"
#include "esphome/components/media_player/media_player.h"

#include <atomic>
#include <cstdio>
#include <string>
#include <vector>

#include "freertos/FreeRTOS.h"
#include "freertos/stream_buffer.h"
#include "freertos/task.h"

namespace esphome::mars_audio {

static constexpr int FFT_N = 1024;
static constexpr int N_BANDS = 48;
static constexpr int N_SLOTS = 6;

class MarsAudio : public Component {
 public:
  void set_microphone(microphone::Microphone *mic) { this->mic_ = mic; }
  void set_speaker(speaker::Speaker *spk) { this->spk_ = spk; }
  void set_pa_pin(GPIOPin *pin) { this->pa_ = pin; }
  void set_media_player(media_player::MediaPlayer *mp) { this->mp_ = mp; }
  // ---- internet radio (3.4): microphone off, amplifier on, stream via the media player ----
  bool radio_play(const std::string &url);
  void radio_stop();
  bool radio_active() const { return this->radio_state_ != RADIO_OFF; }
  int radio_state() const { return this->radio_state_; }   // 0 off, 1 starting, 2 playing, 3 stopping
  bool radio_failed() const { return this->radio_failed_; }
  const std::string &radio_url() const { return this->radio_url_; }
  float volume() const { return this->vol_; }
  void set_sd_pins(int clk, int cmd, int d0) { this->clk_ = clk; this->cmd_ = cmd; this->d0_ = d0; }
  // POSIX timezone for the C library (ESPHome 2026 keeps its own and leaves libc on UTC): file names and
  // the FAT date/time on the card then use local time, as a PC expects
  void set_timezone(const std::string &tz) { this->tz_ = tz; }

  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::LATE; }

  // ---- analyser (values for the screen) ----
  float band(int i) const { return (i >= 0 && i < N_BANDS) ? this->bands_[i] : 0.0f; }  // 0..100
  float peak_hz() const { return this->peak_hz_; }
  float level_db() const { return this->level_db_; }    // approx. dB SPL (uncalibrated)
  void set_frozen(bool f) { this->frozen_ = f; }
  bool frozen() const { return this->frozen_; }
  bool save_spectrum();                                // /MARS14/SPEC_<date>_<time>.CSV
  const std::string &last_saved() const { return this->last_saved_; }   // short form for the button

  // ---- micro-SD ----
  bool sd_ok() const { return this->sd_ok_; }
  float sd_free_mb();                                 // slow on a big card: prefer free_mb_cached()
  float free_mb_cached() const { return this->free_mb_cache_; }   // -1 = not counted yet
  void set_max_rec_s(float s) { this->max_rec_s_ = s; }        // recording limit per slot
  float max_rec_s() const { return this->max_rec_s_; }
  // ---- date/time stamp for saved files (long file names are on) ----
  // New free path <dir>/<PREFIX>_2026-11-30_14-32-05.<EXT> from the system clock (HA or the RTC);
  // while the clock is not set yet (year < 2025) the old numbered name <PREFIX>001.<EXT>.
  // ext = nullptr: returns the path without extension (checked with ".BMP" and ".CSV").
  // kort (optional) gets the short form for the screen: "IR 14:32:05" or "IR001".
  std::string new_file(const char *prefix, const char *ext, std::string *kort = nullptr) const;
  // "# opgeslagen 2026-11-30 14:32:05\n" (word = "opgeslagen" / "gestart"), "" while the clock is not set
  static std::string stamp_line(const char *word);

  // ---- recorder (slots 1..6 -> /sd/MARS14/M1.WAV ...) ----
  bool rec_start(int slot);
  void rec_stop();
  bool recording() const { return this->recording_.load(); }
  bool rec_stopping() const { return this->recording_.load() && this->stop_req_.load(); }   // file being closed
  int rec_slot() const { return this->rec_slot_; }
  void files_changed() { this->slot_cache_ok_ = false; }   // a file was deleted from outside (web page)
  float rec_seconds() const;
  float slot_seconds(int slot);                       // 0 = empty
  bool slot_delete(int slot);

  // ---- playback (the microphone pauses while the speaker plays: no echo, one I2S bus) ----
  bool play_slot(int slot);
  void play_stop();
  bool playing() const { return this->play_state_ != PLAY_IDLE && !this->beep_mode_ && !this->gen_mode_; }
  // ---- tone generator (3.2): 0 = sine, 1 = square, 2 = noise, 3 = sweep 100 Hz -> 10 kHz in 10 s ----
  bool tone_start(int shape, float hz);
  void tone_stop();
  void tone_set(int shape, float hz) { this->gen_shape_ = shape; this->gen_hz_ = hz; }
  bool tone_running() const { return this->gen_mode_ && this->play_state_ != PLAY_IDLE; }
  float tone_hz_now() const { return this->gen_now_hz_; }   // current frequency (follows the sweep)
  // short key click through the speaker (skipped while recording or playing a recording)
  void beep(float hz = 1800.0f, int ms = 35);
  void set_beep_enabled(bool on) { this->beep_on_ = on; }
  // speaker volume in 4 steps (ES8311 DAC): 1 = -18 dB, 2 = -9 dB, 3 = 0 dB, 4 = +9 dB
  void set_volume_level(int level);
  int volume_level() const { return this->vol_level_; }
  bool beep_enabled() const { return this->beep_on_; }
  float play_seconds() const { return this->play_bytes_ / (float) (this->sample_rate_ * 2); }
  void set_volume(float v) { if (this->spk_ != nullptr) this->spk_->set_volume(v); }

  // ---- registratie (CSV) ----
  bool log_start(const char *header);
  bool log_line(const std::string &line);
  void log_stop();
  bool logging() const { return this->log_file_ != nullptr; }
  int log_lines() const { return this->log_lines_; }
  const std::string &log_name() const { return this->log_name_; }    // file name in /MARS14
  const std::string &log_short() const { return this->log_short_; }  // short form for the screen

 protected:
  void on_audio_(const std::vector<uint8_t> &data);
  void run_fft_();
  static void writer_task_(void *arg);
  std::string slot_path_(int slot) const;
  std::string dir_{"/sd/MARS14"};
  std::string tz_;
  std::vector<int16_t> mono_;
  int slot_ch_{0};
  float e_left_{0}, e_right_{0};
  uint32_t e_frames_{0};

  void play_loop_();

  microphone::Microphone *mic_{nullptr};
  speaker::Speaker *spk_{nullptr};
  GPIOPin *pa_{nullptr};
  int clk_{11}, cmd_{10}, d0_{9};

  // playback
  enum PlayState : uint8_t { PLAY_IDLE, PLAY_WAIT_MIC, PLAY_RUN, PLAY_DRAIN };
  PlayState play_state_{PLAY_IDLE};
  uint32_t wacht_mic_t_{0};      // millis() when PLAY_WAIT_MIC last (re)asked the microphone to stop, 0 = not waiting
  FILE *play_file_{nullptr};
  uint8_t *play_buf_{nullptr};
  int16_t *play_mono_{nullptr};
  size_t play_len_{0}, play_off_{0};
  uint32_t play_bytes_{0};
  bool beep_on_{true};
  bool beep_mode_{false};        // the current "playback" is a generated click, not a file
  bool beep_pending_{false};     // a click was asked while the previous one was still draining
  uint32_t beep_left_{0}, beep_total_{0}, beep_pos_{0};
  uint32_t beep_pre_{0}, beep_tone_{0};   // silence before the tone (amplifier wake-up), tone length
  float max_rec_s_{300.0f};
  std::atomic<float> free_mb_cache_{-1.0f};
  enum RadioState : uint8_t { RADIO_OFF, RADIO_START, RADIO_PLAY, RADIO_STOP };
  RadioState radio_state_{RADIO_OFF};
  std::string radio_url_;
  uint32_t radio_t0_{0};
  bool radio_failed_{false};
  uint8_t radio_retry_{0};   // automatic retries of a failed stream start
  media_player::MediaPlayer *mp_{nullptr};
  void radio_loop_();
  bool gen_mode_{false};         // the current playback is the tone generator
  int gen_shape_{0};
  float gen_hz_{1000.0f}, gen_now_hz_{1000.0f}, gen_phase_{0};
  uint32_t gen_t_{0}, gen_rng_{12345};
  int vol_level_{3};
  float vol_{0.749f};
  float beep_hz_{1800.0f};
  bool sd_ok_{false};
  uint32_t sample_rate_{48000};

  // analyser
  float *ring_{nullptr};        // FFT_N samples
  int ring_pos_{0};
  int new_samples_{0};
  float bands_[N_BANDS]{};
  float peak_hz_{0};
  float level_db_{0};
  bool frozen_{false};
  uint32_t last_fft_{0};

  // recorder
  StreamBufferHandle_t stream_{nullptr};
  TaskHandle_t writer_{nullptr};
  FILE *rec_file_{nullptr};
  std::atomic<bool> recording_{false};
  std::atomic<bool> stop_req_{false};
  std::atomic<uint32_t> rec_bytes_{0};
  int rec_slot_{0};
  float slot_cache_[N_SLOTS + 1]{};
  bool slot_cache_ok_{false};

  // logging
  FILE *log_file_{nullptr};
  int log_lines_{0};
  std::string log_name_;
  std::string log_short_;
  std::string last_saved_;
};

}  // namespace esphome::mars_audio
