"""mars_sd - mount the micro-SD (SDMMC 1-bit, CLK 11 / CMD 10 / D0 9) at /sd for a M.A.R.S. 14 guest program.

M.A.R.S. itself mounts the card in mars_audio; guest programs that only need files (logs, pictures) use this
small component instead. Files go into /sd/MARS14 (created if missing). The card is never formatted.

    mars_sd:
      id: kaart
"""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components.esp32 import add_idf_sdkconfig_option, include_builtin_idf_component
from esphome.const import CONF_ID

CODEOWNERS = ["@ron-at-GH"]

mars_sd_ns = cg.esphome_ns.namespace("mars_sd")
MarsSd = mars_sd_ns.class_("MarsSd", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(MarsSd),
        cv.Optional("clk_pin", default=11): cv.int_range(0, 48),
        cv.Optional("cmd_pin", default=10): cv.int_range(0, 48),
        cv.Optional("d0_pin", default=9): cv.int_range(0, 48),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_pins(config["clk_pin"], config["cmd_pin"], config["d0_pin"]))
    for comp in ("fatfs", "sdmmc", "esp_driver_sdmmc", "esp_driver_sdspi", "wear_levelling"):
        include_builtin_idf_component(comp)
    add_idf_sdkconfig_option("CONFIG_VFS_SUPPORT_DIR", True)
