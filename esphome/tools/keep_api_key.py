"""Second, separate step after protect_no_nvs_init.py (pinned ESPHome 2026.12.0 build containers only).

Home Assistant hands a new device its key; ESPHome would write it to NVS, which belongs to the Venta Original
Firmware and stays closed. This step passes the value to the firmware instead, which keeps it in its own area.
Exact anchors or refusal; nothing here opens, initialises, writes or erases NVS.
"""
import argparse
from pathlib import Path
MARK="VENTA_B138_OWN_KEY_STORE"
STEPS=[
("""bool ESP32Preferences::sync_key(uint32_t key) {
  if (this->nvs_handle == 0)
    return false;
""","""// VENTA_B138_OWN_KEY_STORE: set by the firmware; true when the value is safely stored in its own area.
bool (*venta_keep_preference)(uint32_t key, const uint8_t *data, size_t len) = nullptr;

bool ESP32Preferences::sync_key(uint32_t key) {
  if (this->nvs_handle == 0) {
    if (venta_keep_preference == nullptr)
      return false;
    for (const auto &save : s_pending_save) {
      if (save.key == key)
        return venta_keep_preference(key, save.data.data(), save.data.size());  // stays queued, load() reads it here
    }
    return true;
  }
"""),
("""  if (this->nvs_handle == 0) {
    s_pending_save.clear();
    return false;
  }
""","""  if (this->nvs_handle == 0)
    return false;  // VENTA_B138_OWN_KEY_STORE: queued values stay readable, one entry per key
"""),
]
def apply(root):
    p=Path(root)/"components/esp32/preferences.cpp";s=p.read_text()
    if "VENTA_B45_NO_NVS_INIT" not in s or MARK in s:raise ValueError("expected the protected source, once")
    for a,b in STEPS:
        if s.count(a)!=1:raise ValueError("unexpected source anchor")
        s=s.replace(a,b)
    for bad in("nvs_flash_init(","nvs_flash_erase(","nvs_erase_all("):
        if bad in s:raise ValueError("unexpected NVS path")
    p.write_text(s)
if __name__=="__main__":
    q=argparse.ArgumentParser();q.add_argument("--package-root",type=Path,required=True);apply(q.parse_args().package_root);print("Own key store connected")
