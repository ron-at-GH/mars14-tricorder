"""vl53l1x - ST VL53L1X time-of-flight laser distance sensor for ESPHome (M.A.R.S. 14).

ESPHome only ships the older VL53L0X. This is a small own driver after ST's ULD API:
the 91-byte default configuration and the timing tables come verbatim from ST (BSD-3, see LICENSE.st);
the rest is non-blocking (data-ready polled from loop(), one short I2C read per measurement).
"""
import esphome.codegen as cg
from esphome.components import i2c, sensor
import esphome.config_validation as cv
from esphome.const import CONF_ID, DEVICE_CLASS_DISTANCE, STATE_CLASS_MEASUREMENT, UNIT_MILLIMETER

DEPENDENCIES = ["i2c"]
AUTO_LOAD = ["sensor"]
CODEOWNERS = ["@ron-at-GH"]

CONF_DISTANCE_MODE = "distance_mode"
CONF_TIMING_BUDGET = "timing_budget"
CONF_INTER_MEASUREMENT = "inter_measurement"
CONF_DISTANCE = "distance"
CONF_SCALE = "scale"
CONF_OFFSET = "offset"

vl53l1x_ns = cg.esphome_ns.namespace("vl53l1x")
VL53L1XComponent = vl53l1x_ns.class_("VL53L1XComponent", cg.Component, i2c.I2CDevice)

DISTANCE_MODES = {"short": 1, "long": 2}   # short: up to ~1.3 m, better in sunlight; long: up to ~4 m
TIMING_BUDGETS = [20, 33, 50, 100, 200, 500]   # ms (15 only in short mode; left out to keep it simple)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(VL53L1XComponent),
            cv.Optional(CONF_DISTANCE_MODE, default="long"): cv.enum(DISTANCE_MODES, lower=True),
            cv.Optional(CONF_TIMING_BUDGET, default=50): cv.one_of(*TIMING_BUDGETS, int=True),
            cv.Optional(CONF_INTER_MEASUREMENT, default=60): cv.int_range(min=20, max=5000),
            # calibration: distance = scale x sensor reading + offset (mm), e.g. measured from the case front
            cv.Optional(CONF_SCALE, default=1.0): cv.float_range(min=0.8, max=1.2),
            cv.Optional(CONF_OFFSET, default=0.0): cv.float_range(min=-200, max=200),
            cv.Optional(CONF_DISTANCE): sensor.sensor_schema(
                unit_of_measurement=UNIT_MILLIMETER,
                accuracy_decimals=0,
                device_class=DEVICE_CLASS_DISTANCE,
                state_class=STATE_CLASS_MEASUREMENT,
            ),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(i2c.i2c_device_schema(0x29))
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await i2c.register_i2c_device(var, config)
    cg.add(var.set_distance_mode(config[CONF_DISTANCE_MODE]))
    cg.add(var.set_timing_budget(config[CONF_TIMING_BUDGET]))
    cg.add(var.set_inter_measurement(config[CONF_INTER_MEASUREMENT]))
    cg.add(var.set_calibration(config[CONF_SCALE], config[CONF_OFFSET]))
    if CONF_DISTANCE in config:
        s = await sensor.new_sensor(config[CONF_DISTANCE])
        cg.add(var.set_distance_sensor(s))
