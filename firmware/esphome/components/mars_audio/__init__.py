"""mars_audio - M.A.R.S. 14 audio + storage helper for ESPHome.

* audio analyser: FFT on the microphone stream -> 48 log-spaced bands, peak frequency, level
* recorder: microphone -> WAV files on the micro-SD (slots M1..M6), written by a separate task
* logging ("registratie"): CSV lines appended to a file on the micro-SD
* saved files get the date and time in their name (long file names on) and a "# ..." date line in CSVs

The micro-SD is mounted with the ESP-IDF SDMMC driver in 1-bit mode (pins from the
Waveshare ESP32-S3-Touch-LCD-3.5 examples: CLK 11, CMD 10, D0 9).
"""
from esphome import pins
import esphome.codegen as cg
from esphome.components import media_player, microphone, speaker
from esphome.components.esp32 import add_idf_sdkconfig_option, include_builtin_idf_component
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.core import CORE

DEPENDENCIES = ["microphone"]
AUTO_LOAD = ["speaker"]
CODEOWNERS = ["@ron-at-GH"]

CONF_MICROPHONE = "microphone"
CONF_SPEAKER = "speaker"
CONF_PA_PIN = "pa_pin"
CONF_SD_CLK = "sd_clk_pin"
CONF_SD_CMD = "sd_cmd_pin"
CONF_SD_D0 = "sd_d0_pin"

mars_audio_ns = cg.esphome_ns.namespace("mars_audio")
MarsAudio = mars_audio_ns.class_("MarsAudio", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(MarsAudio),
        cv.Required(CONF_MICROPHONE): cv.use_id(microphone.Microphone),
        cv.Optional(CONF_SPEAKER): cv.use_id(speaker.Speaker),
        cv.Optional("media_player"): cv.use_id(media_player.MediaPlayer),   # internet radio (3.4)
        cv.Optional(CONF_PA_PIN): pins.gpio_output_pin_schema,   # speaker amplifier enable (EXIO7 = PA_CTRL)
        cv.Optional(CONF_SD_CLK, default=11): cv.int_range(min=0, max=48),
        cv.Optional(CONF_SD_CMD, default=10): cv.int_range(min=0, max=48),
        cv.Optional(CONF_SD_D0, default=9): cv.int_range(min=0, max=48),
        # POSIX timezone for the C library (file names + FAT date/time), e.g. "CET-1CEST,M3.5.0,M10.5.0/3"
        cv.Optional("timezone"): cv.string,
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    # the SD card + FAT filesystem are excluded from ESPHome builds by default
    for comp in ("fatfs", "sdmmc", "esp_driver_sdmmc", "esp_driver_sdspi", "wear_levelling"):
        include_builtin_idf_component(comp)
    add_idf_sdkconfig_option("CONFIG_VFS_SUPPORT_DIR", True)   # mkdir / folders on the card
    # long file names (IR_2026-11-30_14-32-05.BMP), name buffer on the heap; old 8.3 names keep working
    add_idf_sdkconfig_option("CONFIG_FATFS_LFN_NONE", False)
    add_idf_sdkconfig_option("CONFIG_FATFS_LFN_HEAP", True)
    add_idf_sdkconfig_option("CONFIG_FATFS_MAX_LFN", 64)
    # the generated setup() (all LVGL screens) is larger than the 256 KB reach of l32r literal loads;
    # let the assembler place literal pools inside the code (esphome: build_flags drops -m options)
    CORE.add_cxx_build_flag("-mauto-litpools")
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    mic = await cg.get_variable(config[CONF_MICROPHONE])
    cg.add(var.set_microphone(mic))
    if CONF_SPEAKER in config:
        spk = await cg.get_variable(config[CONF_SPEAKER])
        cg.add(var.set_speaker(spk))
    if "media_player" in config:
        mp = await cg.get_variable(config["media_player"])
        cg.add(var.set_media_player(mp))
    if CONF_PA_PIN in config:
        pa = await cg.gpio_pin_expression(config[CONF_PA_PIN])
        cg.add(var.set_pa_pin(pa))
    cg.add(var.set_sd_pins(config[CONF_SD_CLK], config[CONF_SD_CMD], config[CONF_SD_D0]))
    if "timezone" in config:
        cg.add(var.set_timezone(config["timezone"]))
