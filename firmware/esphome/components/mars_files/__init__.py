"""mars_files - M.A.R.S. 14 file page: the files on the micro-SD over Wi-Fi.

http://<device>/sd           list of /sd/MARS14 (name, size, date-free), download and delete links
http://<device>/sd/get?f=..  download (streamed in chunks, also large WAV recordings)
http://<device>/sd/del?f=..  delete (refused for the file that is being recorded or logged right now)

Uses ESPHome's own web server (web_server_base, also used by the captive portal).
"""
import esphome.codegen as cg
from esphome.components import web_server_base
from esphome.components.web_server_base import CONF_WEB_SERVER_BASE_ID
import esphome.config_validation as cv
from esphome.const import CONF_ID

DEPENDENCIES = ["web_server_base", "mars_audio"]
AUTO_LOAD = ["web_server_base"]
CODEOWNERS = ["@ron-at-GH"]

CONF_MARS = "mars"

mars_files_ns = cg.esphome_ns.namespace("mars_files")
MarsFiles = mars_files_ns.class_("MarsFiles", cg.Component)
mars_audio_ns = cg.esphome_ns.namespace("mars_audio")
MarsAudio = mars_audio_ns.class_("MarsAudio", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(MarsFiles),
        cv.GenerateID(CONF_WEB_SERVER_BASE_ID): cv.use_id(web_server_base.WebServerBase),
        cv.Required(CONF_MARS): cv.use_id(MarsAudio),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    base = await cg.get_variable(config[CONF_WEB_SERVER_BASE_ID])
    var = cg.new_Pvariable(config[CONF_ID], base)
    await cg.register_component(var, config)
    mars = await cg.get_variable(config[CONF_MARS])
    cg.add(var.set_mars(mars))
