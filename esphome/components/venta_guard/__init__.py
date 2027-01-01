"""Builds the Venta ESPHome Firmware into an ESPHome project and protects the Venta Original Firmware.

* Adds the firmware sources (components/venta_panel/headers.txt) and the memory layout of the AH510.
* Hardens three ESPHome files, only in the build folder of this project; the installed ESPHome stays unchanged:
  - preferences and Wi-Fi never open, format or fill the settings area (NVS) of the Venta Original Firmware;
  - the update function asks the firmware first and never writes into the area that holds its settings.
  Every change needs its exact place in the ESPHome source. If ESPHome has changed there, the build stops.
* Refuses configurations that would bypass this.
"""
import hashlib
import logging
from pathlib import Path
import sys

import esphome.config_validation as cv
from esphome.components.esp32 import add_extra_build_file
from esphome.core import CORE, EsphomeError
from esphome.core.config import include_file
from esphome.coroutine import CoroPriority, coroutine_with_priority
import esphome.final_validate as fv
from esphome.loader import get_component

_LOGGER = logging.getLogger(__name__)
CONFIG_SCHEMA = cv.Schema({})
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
try:
    import guard_updates
    import keep_api_key
    import protect_esphome
    import protect_no_nvs_init
finally:
    sys.path.pop(0)

VERSION = (
    "This ESPHome version differs from the ones checked for the Venta ESPHome Firmware ({}: {}). Nothing was "
    "built. Look for a newer version of the project: https://github.com/helgek/venta-esphome"
)
UPDATE = "Not possible with the Venta ESPHome Firmware: {}. See docs/UPDATES.md of the project."


def _preferences(source):
    source = protect_esphome.patch_preferences(source)
    source = protect_esphome.replace_once(
        source, protect_esphome.OPEN, protect_no_nvs_init.NO_INIT
    )
    for old, new in keep_api_key.STEPS:
        source = protect_esphome.replace_once(source, old, new)
    for word in ("nvs_flash_init(", "nvs_flash_init_partition(", "nvs_flash_erase(", "nvs_erase_all("):
        if word in source:
            raise ValueError("access to the settings area remains")
    return source


FILES = {
    "components/esp32/preferences.cpp": _preferences,
    "components/wifi/wifi_component_esp_idf.cpp": protect_esphome.patch_wifi,
    "components/ota/ota_backend_esp_idf.cpp": guard_updates.patch,
}


def _hardened():
    """Name in the ESPHome source tree -> hardened text."""
    result = {}
    for name, patch in FILES.items():
        component = name.split("/")[1]
        path = Path(get_component(component).module.__file__).parent / name.rsplit("/", 1)[1]
        raw = path.read_bytes()
        try:
            result[name] = patch(raw.decode("utf-8"))
        except ValueError as err:
            raise ValueError(VERSION.format(name, err)) from err
        if hashlib.sha256(raw).hexdigest() != protect_esphome.EXPECTED[name]:
            _LOGGER.warning("%s is not the version checked for this firmware, but the protected places are the same", name)
    return result


def _final_validate(config):
    full = fv.full_config.get()
    platforms = full.get("ota") or []
    if [p.get("platform") for p in platforms] != ["esphome"]:
        raise cv.Invalid(UPDATE.format("exactly one 'ota: platform: esphome' is needed, otherwise no further update could be installed"))
    if platforms[0].get("allow_partition_access"):
        raise cv.Invalid(UPDATE.format("the memory layout and the bootloader have to stay as they are"))
    if not (full.get("safe_mode") or {"disabled": True}).get("disabled"):
        raise cv.Invalid(UPDATE.format("'safe_mode' has to stay disabled, this firmware has its own way back"))
    if full.get("web_server", {}).get("ota"):
        raise cv.Invalid(UPDATE.format("'web_server: ota' is not protected"))
    esp32 = full["esp32"]
    if "partitions" in esp32:
        raise cv.Invalid(UPDATE.format("the memory layout has to stay as it is"))
    if esp32["framework"]["advanced"].get("enable_ota_rollback"):
        raise cv.Invalid(UPDATE.format("'enable_ota_rollback' needs another bootloader"))
    try:
        _hardened()
    except ValueError as err:
        raise cv.Invalid(str(err)) from err
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


@coroutine_with_priority(CoroPriority.FINAL)
async def _add_sources():
    for name in (ROOT / "components/venta_panel/headers.txt").read_text(encoding="utf-8").split():
        path = ROOT / name
        if not path.is_file():
            raise EsphomeError(f"Missing file of the Venta ESPHome Firmware: {name}")
        include_file(path, Path(path.name))


async def to_code(config):
    CORE.add_job(_add_sources)
    add_extra_build_file("partitions.csv", ROOT / "venta-ah510-partitions.csv")
    # ESPHome first copies its own files into the build folder and then these over them.
    for name, text in _hardened().items():
        path = CORE.relative_build_path("venta_hardened", name.replace("/", "_"))
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        add_extra_build_file(f"src/esphome/{name}", path)
