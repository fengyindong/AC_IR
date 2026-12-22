"""IRremoteESP8266 IRrecv based learning component for ESPHome.

Decodes incoming IR with the library (all decodable protocols + raw capture),
publishes the result as text sensors and can replay the last capture with IRsend.
"""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.components import button
from esphome.const import CONF_ID, CONF_PIN

DOMAIN = "ir_learn"
AUTO_LOAD = ["text_sensor", "button"]

CONF_IR_LEARN_ID = "ir_learn_id"
CONF_TX_PIN = "tx_pin"
CONF_BUFFER_SIZE = "buffer_size"
CONF_TIMEOUT = "timeout"
CONF_TIMER = "timer"
CONF_FREQUENCY = "frequency"

ir_learn_ns = cg.esphome_ns.namespace("ir_learn")
IrLearn = ir_learn_ns.class_("IrLearn", cg.Component)
IrLearnButton = ir_learn_ns.class_("IrLearnButton", button.Button)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(IrLearn),
            cv.Required(CONF_PIN): pins.gpio_input_pin_schema,
            cv.Optional(CONF_TX_PIN): pins.gpio_output_pin_schema,
            cv.Optional(CONF_BUFFER_SIZE, default=1024): cv.int_range(min=64, max=8192),
            cv.Optional(CONF_TIMEOUT, default=50): cv.int_range(min=10, max=255),
            cv.Optional(CONF_TIMER, default=1): cv.int_range(min=0, max=3),
            cv.Optional(CONF_FREQUENCY, default=38000): cv.int_range(min=20000, max=50000),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)

    rx_pin = await cg.gpio_pin_expression(config[CONF_PIN])
    cg.add(var.set_rx_pin(rx_pin))

    if CONF_TX_PIN in config:
        tx_pin = await cg.gpio_pin_expression(config[CONF_TX_PIN])
        cg.add(var.set_tx_pin(tx_pin))

    cg.add(var.set_buffer_size(config[CONF_BUFFER_SIZE]))
    cg.add(var.set_timeout_ms(config[CONF_TIMEOUT]))
    cg.add(var.set_timer_num(config[CONF_TIMER]))
    cg.add(var.set_frequency_hz(config[CONF_FREQUENCY]))
