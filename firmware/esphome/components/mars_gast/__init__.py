"""mars_gast - M.A.R.S. 14 guest mode: start another program from the micro-SD and come back.

The 16 MB flash has two OTA app slots. The slot M.A.R.S. runs from is "home", the other one is the
guest slot. M.A.R.S. (rol: thuis) lists /sd/APPS/*.BIN, writes the chosen file into the guest slot
(only when that exact build is not already there), selects it for the next boot and restarts.

A guest program (rol: gast) gets a TERUG function: it only selects the home slot again and restarts,
nothing is flashed. The guest never confirms itself to the bootloader (app rollback), so every reset,
crash or power cycle in the guest also ends up back in M.A.R.S.

    mars_gast:            # in M.A.R.S.
      id: gast
    mars_gast:            # in a guest program
      id: gast
      rol: gast
"""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID

CODEOWNERS = ["@ron-at-GH"]

CONF_ROL = "rol"
CONF_MAP = "map"

mars_gast_ns = cg.esphome_ns.namespace("mars_gast")
MarsGast = mars_gast_ns.class_("MarsGast", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(MarsGast),
        cv.Optional(CONF_ROL, default="thuis"): cv.one_of("thuis", "gast", lower=True),
        cv.Optional(CONF_MAP, default="/sd/APPS"): cv.string,
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_map(config[CONF_MAP]))
    if config[CONF_ROL] == "gast":
        cg.add(var.set_gast(True))
        # ESPHome marks an app valid at boot unless USE_OTA_ROLLBACK is set (then safe_mode would do it, but a
        # guest has no OTA/safe_mode). Leaving the guest "pending verify" makes the bootloader roll back to
        # M.A.R.S. on the next reset - the safety net of the guest mode.
        cg.add_define("USE_OTA_ROLLBACK")
