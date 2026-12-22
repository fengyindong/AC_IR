"""ESPHome external component: A/C control powered by IRremoteESP8266.

The library itself is added from YAML via ``esphome: libraries:`` so that it also
works with ESPHome >= 2026.2 (Arduino libraries are disabled by default there).
"""

DOMAIN = "irremote_ac"
AUTO_LOAD = ["climate", "sensor", "select", "number", "preferences"]

import esphome.codegen as cg  # noqa: E402

irremote_ac_ns = cg.esphome_ns.namespace("irremote_ac")
