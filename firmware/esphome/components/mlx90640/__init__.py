"""mlx90640 - Melexis MLX90640 32x24 thermal camera for ESPHome (M.A.R.S. 14).

* calibration + temperature maths: the official Melexis library (vendored, Apache-2.0)
* the frame is read in small I2C chunks spread over several loop() calls, so the screen never stalls
* chess mode; one sub-page (half the pixels) per measurement, so a full image = 2 sub-pages
* optional sensors: min, max, centre and the sensor's own (ambient) temperature
* render_rgb565(): bilinear upscaling + "iron" colours straight into an LVGL canvas buffer
"""
import esphome.codegen as cg
from esphome.components import i2c, sensor
import esphome.config_validation as cv
from esphome.const import (
    CONF_ID,
    DEVICE_CLASS_TEMPERATURE,
    STATE_CLASS_MEASUREMENT,
    UNIT_CELSIUS,
)

DEPENDENCIES = ["i2c"]
AUTO_LOAD = ["sensor"]
CODEOWNERS = ["@ron-at-GH"]

CONF_REFRESH_RATE = "refresh_rate"
CONF_EMISSIVITY = "emissivity"
CONF_MIN_TEMPERATURE = "min_temperature"
CONF_MAX_TEMPERATURE = "max_temperature"
CONF_CENTER_TEMPERATURE = "center_temperature"
CONF_AMBIENT_TEMPERATURE = "ambient_temperature"

mlx90640_ns = cg.esphome_ns.namespace("mlx90640")
MLX90640Component = mlx90640_ns.class_("MLX90640Component", cg.Component, i2c.I2CDevice)

# sub-page rate -> code in control register 1 (a full image takes two sub-pages)
REFRESH_RATES = {"0.5Hz": 0, "1Hz": 1, "2Hz": 2, "4Hz": 3, "8Hz": 4, "16Hz": 5}

TEMP_SCHEMA = sensor.sensor_schema(
    unit_of_measurement=UNIT_CELSIUS,
    accuracy_decimals=1,
    device_class=DEVICE_CLASS_TEMPERATURE,
    state_class=STATE_CLASS_MEASUREMENT,
)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(MLX90640Component),
            cv.Optional(CONF_REFRESH_RATE, default="4Hz"): cv.enum(REFRESH_RATES),
            cv.Optional(CONF_EMISSIVITY, default=0.95): cv.float_range(min=0.1, max=1.0),
            cv.Optional(CONF_MIN_TEMPERATURE): TEMP_SCHEMA,
            cv.Optional(CONF_MAX_TEMPERATURE): TEMP_SCHEMA,
            cv.Optional(CONF_CENTER_TEMPERATURE): TEMP_SCHEMA,
            cv.Optional(CONF_AMBIENT_TEMPERATURE): TEMP_SCHEMA,
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(i2c.i2c_device_schema(0x33))
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await i2c.register_i2c_device(var, config)
    cg.add(var.set_refresh_rate(config[CONF_REFRESH_RATE]))
    cg.add(var.set_emissivity(config[CONF_EMISSIVITY]))
    for key, setter in ((CONF_MIN_TEMPERATURE, "set_min_sensor"), (CONF_MAX_TEMPERATURE, "set_max_sensor"),
                        (CONF_CENTER_TEMPERATURE, "set_center_sensor"),
                        (CONF_AMBIENT_TEMPERATURE, "set_ambient_sensor")):
        if key in config:
            s = await sensor.new_sensor(config[key])
            cg.add(getattr(var, setter)(s))
