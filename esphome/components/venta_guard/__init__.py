"""Build check that protects the Venta Original Firmware and its settings.

Stops the build
* as soon as an update function is added: ESPHome always writes an update into the other program slot, and
  that is where the Venta Original Firmware is stored;
* if ESPHome has not been hardened by tools/build.sh: an unchanged ESPHome opens the settings area (NVS) of the
  Venta Original Firmware, may format it and stores its own Wi-Fi data there.
"""
from pathlib import Path

import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.loader import get_component

CONFIG_SCHEMA = cv.Schema({})

UPDATE = (
    "This would overwrite the original Venta firmware. ESPHome always writes an update into the "
    "other program slot, and that is where the original is stored. Remove '{}' and install new "
    "versions through the update page of the Venta Original Firmware, see docs/INSTALL.md."
)
HARDEN = (
    "ESPHome is not hardened: '{}' could change the settings of the Venta Original Firmware. "
    "Build with tools/build.sh instead of compiling this file directly."
)
# File of the ESPHome installation -> marks left by the three hardening scripts in esphome/tools.
MARKS = {
    ("esp32", "preferences.cpp"): ("VENTA_B45_NO_NVS_INIT", "VENTA_B138_OWN_KEY_STORE"),
    ("wifi", "wifi_component_esp_idf.cpp"): ("VENTA_B39_PROTECTED_SOURCE",),
}


def _final_validate(config):
    full = fv.full_config.get()
    # http_request / web_server updates and Improv-style installers all need an 'ota:' section.
    for key in ("ota", "safe_mode"):
        if key in full:
            raise cv.Invalid(UPDATE.format(key + ":"))
    if full.get("web_server", {}).get("ota"):
        raise cv.Invalid(UPDATE.format("web_server: ota"))
    for (component, name), marks in MARKS.items():
        source = (Path(get_component(component).module.__file__).parent / name).read_text(encoding="utf-8")
        if not all(mark in source for mark in marks):
            raise cv.Invalid(HARDEN.format(name))
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


async def to_code(config):
    pass
