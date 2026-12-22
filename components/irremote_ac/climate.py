"""Climate platform backed by the IRremoteESP8266 IRac state engine.

Uses the library's generic ``IRac::sendAc`` API, so every A/C protocol supported
by IRremoteESP8266 can be selected from YAML (or at runtime from Home Assistant
via the ``select`` platform) without writing new C++ code.

The protocol list below is generated from the local copy of the library:
  vendor/IRremoteESP8266-master/src/IRac.cpp -> IRac::isProtocolSupported()
It contains all 66 protocols that IRac can actually drive.
"""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.components import climate, sensor
from esphome.const import CONF_ID, CONF_MODEL, CONF_SENSOR

from . import irremote_ac_ns

AUTO_LOAD = ["sensor"]
DEPENDENCIES = ["climate"]

CONF_TX_PIN = "tx_pin"
CONF_PROTOCOL = "protocol"
CONF_CELSIUS = "celsius"
CONF_DEBOUNCE = "debounce"
CONF_MIN_TEMPERATURE = "min_temperature"
CONF_MAX_TEMPERATURE = "max_temperature"

IrRemoteAcClimate = irremote_ac_ns.class_(
    "IrRemoteAcClimate", climate.Climate, cg.Component
)

# decode_type_t comes from IRremoteESP8266.h (global C++ enum, 131 entries).
Protocol = cg.global_ns.enum("decode_type_t")

# All 66 A/C protocols accepted by IRac::isProtocolSupported() in v2.9.0.
AC_PROTOCOL_NAMES = (
    "AIRTON", "AIRWELL", "AMCOR", "ARGO", "BOSCH144",
    "CARRIER_AC64", "COOLIX", "CORONA_AC",
    "DAIKIN", "DAIKIN2", "DAIKIN64", "DAIKIN128", "DAIKIN152",
    "DAIKIN160", "DAIKIN176", "DAIKIN216", "DAIKIN312",
    "DELONGHI_AC", "ECOCLIM", "ELECTRA_AC", "EUROM", "FUJITSU_AC",
    "GOODWEATHER", "GREE",
    "HAIER_AC", "HAIER_AC160", "HAIER_AC176", "HAIER_AC_YRW02",
    "HITACHI_AC", "HITACHI_AC1", "HITACHI_AC264", "HITACHI_AC296",
    "HITACHI_AC344", "HITACHI_AC424",
    "KELON", "KELVINATOR",
    "LG", "LG2", "MIDEA", "MIRAGE",
    "MITSUBISHI_AC", "MITSUBISHI112", "MITSUBISHI136",
    "MITSUBISHI_HEAVY_88", "MITSUBISHI_HEAVY_152",
    "NEOCLIMA", "PANASONIC_AC", "PANASONIC_AC32", "RHOSS",
    "SAMSUNG_AC", "SANYO_AC", "SANYO_AC88", "SHARP_AC",
    "TCL112AC", "TECHNIBEL_AC", "TECO", "TEKNOPOINT", "TOSHIBA_AC",
    "TRANSCOLD", "TROTEC", "TROTEC_3550", "TRUMA",
    "VESTEL_AC", "VOLTAS", "WHIRLPOOL_AC", "YORK",
)

# Options shown in Home Assistant's select entity (uppercase brand names).
PROTOCOL_OPTIONS = list(AC_PROTOCOL_NAMES)

# Accept both ``DAIKIN`` and ``daikin`` in YAML while keeping HA options tidy.
PROTOCOLS = {}
for _name in AC_PROTOCOL_NAMES:
    _expr = getattr(Protocol, _name)
    PROTOCOLS[_name] = _expr
    PROTOCOLS[_name.lower()] = _expr

CONFIG_SCHEMA = (
    climate.climate_schema(IrRemoteAcClimate)
    .extend(
        {
            cv.Required(CONF_TX_PIN): pins.gpio_output_pin_schema,
            cv.Required(CONF_PROTOCOL): cv.enum(PROTOCOLS),
            cv.Optional(CONF_MODEL, default=-1): cv.int_range(min=-1, max=32767),
            cv.Optional(CONF_CELSIUS, default=True): cv.boolean,
            cv.Optional(CONF_DEBOUNCE, default="0ms"): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_MIN_TEMPERATURE, default=16.0): cv.float_range(min=10.0, max=25.0),
            cv.Optional(CONF_MAX_TEMPERATURE, default=30.0): cv.float_range(min=25.0, max=35.0),
            cv.Optional(CONF_SENSOR): cv.use_id(sensor.Sensor),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    var = await climate.new_climate(config)
    await cg.register_component(var, config)

    tx_pin = await cg.gpio_pin_expression(config[CONF_TX_PIN])
    cg.add(var.set_tx_pin(tx_pin))
    cg.add(var.set_protocol(config[CONF_PROTOCOL]))
    cg.add(var.set_model(config[CONF_MODEL]))
    cg.add(var.set_celsius(config[CONF_CELSIUS]))
    cg.add(var.set_debounce(config[CONF_DEBOUNCE]))
    cg.add(var.set_temperature_range(config[CONF_MIN_TEMPERATURE], config[CONF_MAX_TEMPERATURE]))

    if CONF_SENSOR in config:
        sens = await cg.get_variable(config[CONF_SENSOR])
        cg.add(var.set_sensor(sens))
