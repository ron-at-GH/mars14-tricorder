"""qmc5883p - QST QMC5883P 3-axis magnetometer (compass) for ESPHome (M.A.R.S. 14).

ESPHome only ships the QMC5883L (other chip, address 0x0D). Registers after the QMC5883P datasheet and
Adafruit's QMC5883P driver: chip id 0x80 at 0x00, data 0x01..0x06 (little-endian), status 0x09,
control 0x0A (mode/ODR/OSR/DSR) and 0x0B (set-reset/range/self-test/soft-reset).

Hard- and soft-iron calibration (offset + scale per axis) is measured on the device by turning it in all
directions, and kept in flash.
"""
import esphome.codegen as cg
from esphome.components import i2c, sensor
import esphome.config_validation as cv
from esphome.const import CONF_ID, STATE_CLASS_MEASUREMENT, UNIT_DEGREES

DEPENDENCIES = ["i2c"]
AUTO_LOAD = ["sensor"]
CODEOWNERS = ["@ron-at-GH"]

CONF_RANGE = "range"
CONF_DECLINATION = "declination"
CONF_HEADING = "heading"
CONF_FIELD_STRENGTH = "field_strength"
CONF_FORWARD = "forward"
CONF_UP = "up"
AXES = {"+X": (0, 1), "-X": (0, -1), "+Y": (1, 1), "-Y": (1, -1), "+Z": (2, 1), "-Z": (2, -1)}

qmc5883p_ns = cg.esphome_ns.namespace("qmc5883p")
QMC5883PComponent = qmc5883p_ns.class_("QMC5883PComponent", cg.Component, i2c.I2CDevice)

RANGES = {"30G": 0, "12G": 1, "8G": 2, "2G": 3}

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(QMC5883PComponent),
            cv.Optional(CONF_RANGE, default="8G"): cv.enum(RANGES, upper=True),
            # magnetic declination in degrees (east positive); Zuid-Limburg 2026: about +2.7
            cv.Optional(CONF_DECLINATION, default=2.7): cv.float_range(min=-30, max=30),
            # mounting: chip axis pointing forward (top edge of the screen) and up (out of the screen)
            cv.Inclusive(CONF_FORWARD, "axes"): cv.one_of(*AXES, upper=True),
            cv.Inclusive(CONF_UP, "axes"): cv.one_of(*AXES, upper=True),
            cv.Optional(CONF_HEADING): sensor.sensor_schema(
                unit_of_measurement=UNIT_DEGREES, accuracy_decimals=0, state_class=STATE_CLASS_MEASUREMENT,
                icon="mdi:compass"),
            cv.Optional(CONF_FIELD_STRENGTH): sensor.sensor_schema(
                unit_of_measurement="µT", accuracy_decimals=1, state_class=STATE_CLASS_MEASUREMENT,
                icon="mdi:magnet"),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(i2c.i2c_device_schema(0x2C))
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await i2c.register_i2c_device(var, config)
    cg.add(var.set_range(config[CONF_RANGE]))
    cg.add(var.set_declination(config[CONF_DECLINATION]))
    if CONF_FORWARD in config:
        f, u = AXES[config[CONF_FORWARD]], AXES[config[CONF_UP]]
        if f[0] == u[0]:
            raise cv.Invalid("forward and up must be different chip axes")
        cg.add(var.set_axes(f[0], f[1], u[0], u[1]))
    if CONF_HEADING in config:
        s = await sensor.new_sensor(config[CONF_HEADING])
        cg.add(var.set_heading_sensor(s))
    if CONF_FIELD_STRENGTH in config:
        s = await sensor.new_sensor(config[CONF_FIELD_STRENGTH])
        cg.add(var.set_field_sensor(s))
