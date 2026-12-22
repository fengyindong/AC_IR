"""Home Assistant number entity for the protocol-specific A/C model number.

Most protocols use -1 (library default). Some brands (Panasonic, Fujitsu, Daikin,
Gree, ...) need a specific model enum; see src/ir_*.h in the library.
"""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import number

from . import irremote_ac_ns
from .climate import IrRemoteAcClimate

DEPENDENCIES = ["number"]
IS_PLATFORM_COMPONENT = True

CONF_IRREMOTE_AC_ID = "irremote_ac_id"
CONF_MODEL = "model"

IrRemoteAcModelNumber = irremote_ac_ns.class_(
    "IrRemoteAcModelNumber", number.Number, cg.Component
)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_IRREMOTE_AC_ID): cv.use_id(IrRemoteAcClimate),
        cv.Required(CONF_MODEL): number.number_schema(IrRemoteAcModelNumber).extend(
            cv.COMPONENT_SCHEMA
        ),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_IRREMOTE_AC_ID])
    conf = config[CONF_MODEL]
    num = await number.new_number(conf, min_value=-1, max_value=20, step=1)
    await cg.register_component(num, conf)
    cg.add(num.set_parent(parent))
