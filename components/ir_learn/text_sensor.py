"""Text sensors exposed by ir_learn: decoded code and raw timings."""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import text_sensor
from esphome.const import CONF_ID

from . import CONF_IR_LEARN_ID, IrLearn

DEPENDENCIES = ["ir_learn"]
IS_PLATFORM_COMPONENT = True

CONF_CODE = "code"
CONF_RAW = "raw"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_IR_LEARN_ID): cv.use_id(IrLearn),
        cv.Optional(CONF_CODE): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_RAW): text_sensor.text_sensor_schema(),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_IR_LEARN_ID])

    if CONF_CODE in config:
        sens = await text_sensor.new_text_sensor(config[CONF_CODE])
        cg.add(parent.set_code_text_sensor(sens))

    if CONF_RAW in config:
        sens = await text_sensor.new_text_sensor(config[CONF_RAW])
        cg.add(parent.set_raw_text_sensor(sens))
