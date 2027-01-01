"""Checks a finished build: size, layout, only the guarded update function, no fixed key, nothing that opens the settings area
of the Venta Original Firmware. Usage: check_build.py <build directory>. Never contacts a device."""
import re,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).parent))
from check_image import inspect_image
from inspect_venta_partitions import assess,REFERENCE_FLASH
build=Path(sys.argv[1]);src=build/"src";name="venta-ah510"
app=(build/f"build/{name}.bin").read_bytes();lines=(src/"esphome/core/defines.h").read_text().splitlines()
defined=lambda word:[l for l in lines if l.startswith("#define ") and l.split()[1].startswith(word)]
assert defined("USE_OTA") and not defined("USE_OTA_PARTITIONS") and not defined("USE_OTA_ROLLBACK") and not any(l.split()[1]=="USE_WEBSERVER_OTA" for l in lines if l.startswith("#define ")),"update function"
ota=(src/"esphome/components/ota/ota_backend_esp_idf.cpp").read_text()
assert "VENTA_B139_GUARDED_UPDATE" in ota and "VENTA_UPDATE_LIMIT = 0x1DC000" in ota and "this->partition_->size)" not in ota,"unprotected update function"
main="\n".join(l for l in (src/"main.cpp").read_text().splitlines() if not l.lstrip().startswith("//"));assert "update_b139.h" in main and "safe_mode" not in main
assert not defined("VENTA_NVS_ENABLE_WRITES") and not defined("USE_WEBSERVER_CAPTIVE"),"unexpected function"
assert defined("USE_API_NOISE") and not defined("USE_API_NOISE_PSK_FROM_YAML"),"every device needs its own key"
pref=(src/"esphome/components/esp32/preferences.cpp").read_text();wifi=(src/"esphome/components/wifi/wifi_component_esp_idf.cpp").read_text()
assert "VENTA_B45_NO_NVS_INIT" in pref and "VENTA_B138_OWN_KEY_STORE" in pref
assert "VENTA_B39_PROTECTED_SOURCE" in wifi and "WIFI_STORAGE_RAM" in wifi
assert not re.search(r"nvs_flash_(init|erase)(_partition)?\s*\(|nvs_erase_all\s*\(",pref),"settings area of the Venta Original Firmware"
area=0x1e0000-0x4000 # the last 16 KiB of the slot hold the settings of this firmware
assert len(app)<=area,f"too large: {len(app)} of {area} bytes"
info=inspect_image(app)
layout=assess((build/"build/partition_table/partition-table.bin").read_bytes(),REFERENCE_FLASH,candidate_bytes=len(app),write_payload_bytes=len(app))
assert layout["layout_and_size_screen_pass"],"partition layout"
idf=app[144:176].split(b"\0",1)[0].decode("ascii")
assert re.fullmatch(r"v?5\.5\.6([-+].*)?",idf),idf
print(f"Build check passed: {len(app)} bytes, {area-len(app)} bytes free, ESP-IDF {idf}, sha256 {info['sha256']}")
