"""Home Assistant select entity for choosing the A/C protocol at runtime.

All 66 protocols from IRremoteESP8266's IRac are exposed, so no recompile is
needed when you change the air conditioner / brand. The selection is stored in
NVS and restored after a reboot.
"""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import select

from . import irremote_ac_ns
from .climate import IrRemoteAcClimate, PROTOCOL_OPTIONS

DEPENDENCIES = ["select"]
IS_PLATFORM_COMPONENT = True

CONF_IRREMOTE_AC_ID = "irremote_ac_id"
CONF_PROTOCOL = "protocol"

IrRemoteAcProtocolSelect = irremote_ac_ns.class_(
    "IrRemoteAcProtocolSelect", select.Select, cg.Component
)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_IRREMOTE_AC_ID): cv.use_id(IrRemoteAcClimate),
        cv.Required(CONF_PROTOCOL): select.select_schema(
            IrRemoteAcProtocolSelect
        ).extend(cv.COMPONENT_SCHEMA),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_IRREMOTE_AC_ID])
    conf = config[CONF_PROTOCOL]
    sel = await select.new_select(conf, options=PROTOCOL_OPTIONS)
    await cg.register_component(sel, conf)
    cg.add(sel.set_parent(parent))
