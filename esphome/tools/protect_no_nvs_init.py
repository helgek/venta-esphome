"""Strict first-trial hardening: add no-NVS-init policy to the pinned B39 patch."""
import argparse
from pathlib import Path
import hashlib
from protect_esphome import apply, OPEN, replace_once

NO_INIT = """void ESP32Preferences::open() {
  // VENTA_B39_PROTECTED_SOURCE; VENTA_B45_NO_NVS_INIT
#ifdef VENTA_NVS_ENABLE_WRITES
#error "Strict initial diagnostic does not permit NVS writes"
#endif
  this->nvs_handle = 0;
  // Do not call nvs_flash_init(): initialization itself can alter shared pages.
  return;
}

"""
# Keep the marker and avoid even the call-like spelling in comments for CI.
NO_INIT = NO_INIT.replace("nvs_flash_init()", "NVS initialization")

def strict(root):
    root=Path(root)
    result=apply(root)
    path=root/"components/esp32/preferences.cpp"
    changed=replace_once(path.read_text(),OPEN,NO_INIT)
    for prohibited in ("nvs_flash_init(", "nvs_flash_init_partition(", "nvs_flash_erase(", "nvs_erase_all("):
        if prohibited in changed:
            raise ValueError("unexpected NVS initialization or erase path")
    path.write_text(changed)
    result["components/esp32/preferences.cpp"]=hashlib.sha256(changed.encode()).hexdigest()
    return result

if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("--package-root",type=Path,required=True)
    for rel,digest in strict(p.parse_args().package_root).items():print(f"Strict protected {rel}: {digest}")
