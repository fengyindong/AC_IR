"""Buttons exposed by ir_learn: clear/resume learning and replay last capture."""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import button
from esphome.const import CONF_ID

from . import CONF_IR_LEARN_ID, IrLearn, IrLearnButton

DEPENDENCIES = ["ir_learn"]
IS_PLATFORM_COMPONENT = True

CONF_LEARN = "learn"
CONF_REPLAY = "replay"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_IR_LEARN_ID): cv.use_id(IrLearn),
        cv.Optional(CONF_LEARN): button.button_schema(IrLearnButton),
        cv.Optional(CONF_REPLAY): button.button_schema(IrLearnButton),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_IR_LEARN_ID])

    if CONF_LEARN in config:
        btn = await button.new_button(config[CONF_LEARN])
        cg.add(parent.set_learn_button(btn))

    if CONF_REPLAY in config:
        btn = await button.new_button(config[CONF_REPLAY])
        cg.add(parent.set_replay_button(btn))
