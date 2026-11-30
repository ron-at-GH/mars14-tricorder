#include "mars_sd.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>

#include "driver/sdmmc_host.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"

#include "esphome/core/log.h"

namespace esphome::mars_sd {

static const char *const TAG = "mars_sd";

void MarsSd::setup() {
  sdmmc_host_t host = SDMMC_HOST_DEFAULT();
  host.max_freq_khz = SDMMC_FREQ_DEFAULT;
  sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
  slot.width = 1;
  slot.clk = (gpio_num_t) this->clk_;
  slot.cmd = (gpio_num_t) this->cmd_;
  slot.d0 = (gpio_num_t) this->d0_;
  slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
  esp_vfs_fat_sdmmc_mount_config_t mc{};
  mc.format_if_mount_failed = false;  // never wipe the user's card
  mc.max_files = 3;
  mc.allocation_unit_size = 16 * 1024;
  sdmmc_card_t *card = nullptr;
  esp_err_t err = esp_vfs_fat_sdmmc_mount("/sd", &host, &slot, &mc, &card);
  if (err != ESP_OK) {
    ESP_LOGW(TAG, "micro-SD not mounted: %s", esp_err_to_name(err));
    return;
  }
  this->ok_ = true;
  struct stat st;
  if (stat(this->map_.c_str(), &st) != 0 && mkdir(this->map_.c_str(), 0777) != 0) {
    ESP_LOGW(TAG, "mkdir %s failed: %s - using the card root", this->map_.c_str(), strerror(errno));
    this->map_ = "/sd";
  }
  ESP_LOGI(TAG, "micro-SD mounted, files in %s", this->map_.c_str());
}

void MarsSd::dump_config() {
  ESP_LOGCONFIG(TAG, "M.A.R.S. micro-SD: %s (CLK %d, CMD %d, D0 %d)", this->ok_ ? "mounted" : "NOT mounted",
                this->clk_, this->cmd_, this->d0_);
}

std::string MarsSd::volgende(const char *prefix, const char *ext) const {
  char b[64];
  for (int i = 1; i < 1000; i++) {
    snprintf(b, sizeof(b), "%s/%.5s%03d.%s", this->map_.c_str(), prefix, i, ext);
    struct stat st;
    if (stat(b, &st) != 0)
      return b;
  }
  return "";
}

}  // namespace esphome::mars_sd
