#pragma once
// M.A.R.S. 14 - file page for the micro-SD (/sd/MARS14) on ESPHome's web server.

#include <string>

#include "esphome/core/component.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/components/mars_audio/mars_audio.h"

namespace esphome::mars_files {

class MarsFiles : public AsyncWebHandler, public Component {
 public:
  explicit MarsFiles(web_server_base::WebServerBase *base) : base_(base) {}
  void set_mars(mars_audio::MarsAudio *m) { this->mars_ = m; }

  void setup() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::AFTER_WIFI; }

  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleRequest(AsyncWebServerRequest *request) override;
  bool isRequestHandlerTrivial() const override { return false; }

 protected:
  void send_list_(AsyncWebServerRequest *req, const std::string &melding);
  void send_file_(AsyncWebServerRequest *req, const std::string &name);
  bool busy_(const std::string &name) const;   // being recorded / logged right now
  static bool valid_name_(const std::string &name);

  web_server_base::WebServerBase *base_;
  mars_audio::MarsAudio *mars_{nullptr};
};

}  // namespace esphome::mars_files
