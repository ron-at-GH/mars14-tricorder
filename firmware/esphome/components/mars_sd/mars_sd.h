#pragma once
// M.A.R.S. 14 - micro-SD for guest programs (see __init__.py).

#include <string>

#include "esphome/core/component.h"

namespace esphome::mars_sd {

class MarsSd : public Component {
 public:
  void set_pins(int clk, int cmd, int d0) {
    this->clk_ = clk;
    this->cmd_ = cmd;
    this->d0_ = d0;
  }
  void setup() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  bool ok() const { return this->ok_; }
  const std::string &map() const { return this->map_; }   // folder for files, e.g. /sd/MARS14
  // next free name like /sd/MARS14/KUNST007.BMP (prefix max 5 letters: 8.3 names, no long file names)
  std::string volgende(const char *prefix, const char *ext) const;

 protected:
  int clk_{11}, cmd_{10}, d0_{9};
  bool ok_{false};
  std::string map_{"/sd/MARS14"};
};

}  // namespace esphome::mars_sd
