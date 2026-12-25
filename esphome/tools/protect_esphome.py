"""Pinned ESPHome 2026.12.0 source hardening for isolated build containers.

Never run on a live device or modify an installed user's ESPHome package.
Patch all three exact upstream files or refuse; no fuzzy matching or fallback.
The qualification profile defaults to RAM-only core preferences, does not
enable normal OTA, and never authorizes an installation.
"""
import argparse
import hashlib
from pathlib import Path

EXPECTED = {
    "components/esp32/preferences.cpp": "510c7e68ebbb9237d8d4693f0f10cabebec37cdc9f82af1d40b1d9e3cf011c40",
    "components/wifi/wifi_component_esp_idf.cpp": "07f5d3f200857ed2d22d922d325f639eae79454edee3ca565e25f7da82cec396",
    "components/ota/ota_backend_esp_idf.cpp": "ce2ee3597912c3c1f0c22f2ee8900ac9c1db3ed42b1664a357a2bc21c8f83679",
}
MARKER = "VENTA_B39_PROTECTED_SOURCE"
OPEN = """void ESP32Preferences::open() {
  // VENTA_B39_PROTECTED_SOURCE: no automatic erase or format, even on incompatibility.
  this->nvs_handle = 0;
  esp_err_t err = nvs_flash_init();
  if (err != ESP_OK) { s_open_err = err; return; }
  nvs_stats_t stats{};
  err = nvs_get_stats("nvs", &stats);
  if (err != ESP_OK) { s_open_err = err; return; }
  // Conservative initial reserve; not proof of capacity or wear qualification.
  if (stats.free_entries < 64) { s_open_err = ESP_ERR_NVS_NOT_ENOUGH_SPACE; return; }
#ifndef VENTA_NVS_ENABLE_WRITES
  // Compile-only qualification profile: no preference namespace is created.
  return;
#else
  // Writer profile is deliberately separate and not enabled by this build.
  err = nvs_open(ESPHOME_NAMESPACE, NVS_READWRITE, &this->nvs_handle);
  if (err != ESP_OK) { s_open_err = err; this->nvs_handle = 0; return; }
  Metadata metadata{};
  err = nvs_get_u64(this->nvs_handle, METADATA_KEY, &metadata.raw);
  if (err == ESP_ERR_NVS_NOT_FOUND) {
    metadata.format = FORMAT_ADOPTED;
    if (FORMAT_ADOPTED != FORMAT_V1) {
      err = nvs_set_u64(this->nvs_handle, METADATA_KEY, metadata.raw);
    } else {
      err = ESP_OK;
    }
  } else if (err == ESP_OK &&
             (metadata.format < FORMAT_V1 || metadata.format > FORMAT_LATEST_SUPPORTED)) {
    err = ESP_ERR_NOT_SUPPORTED;
  }
  if (err != ESP_OK) {
    s_open_err = err;
    nvs_close(this->nvs_handle);
    this->nvs_handle = 0;
    return;
  }
  s_format = metadata.format;
#endif
}

"""
RESET = """bool ESP32Preferences::reset() {
  // VENTA_B39_PROTECTED_SOURCE: explicitly refuse every whole-partition reset.
  ESP_LOGW(TAG, "Factory reset disabled: preserve vendor NVS");
  return false;
}

"""
OTA_BEGIN = """OTAResponseTypes IDFOTABackend::begin(size_t image_size, ota::OTAType ota_type) {
  // VENTA_B39_PROTECTED_SOURCE: no built-in OTA from the replacement image.
  // app0 contains the vendor recovery app; no erase, boot change or lock acquired.
  (void) image_size;
  (void) ota_type;
  return OTA_RESPONSE_ERROR_UNSUPPORTED_OTA_TYPE;
}

"""
def replace_once(s, old, new):
    if s.count(old) != 1:
        raise ValueError("unexpected source anchor")
    return s.replace(old,new,1)

def replace_function(s, start, next_start, new):
    if s.count(start)!=1 or s.count(next_start)!=1:
        raise ValueError("ambiguous function boundary")
    a,b=s.index(start),s.index(next_start)
    if a>=b:
        raise ValueError("invalid function boundary")
    return s[:a]+new+s[b:]

def patch_preferences(s):
    s=replace_once(s,'ESPHOME_NAMESPACE[] = "esphome"','ESPHOME_NAMESPACE[] = "venta_esphome"')
    s=replace_function(s,"void ESP32Preferences::open() {",
                       "ESPPreferenceObject ESP32Preferences::make_preference(size_t length, uint32_t type, bool in_flash)",OPEN)
    s=replace_function(s,"bool ESP32Preferences::reset() {","static ESP32Preferences s_preferences;",RESET)
    for prohibited in ("nvs_flash_erase(", "nvs_erase_all(", "nvs_flash_erase_partition("):
        if prohibited in s:
            raise ValueError("destructive preference path remains")
    return s

def patch_wifi(s):
    old='''  if (global_preferences->nvs_handle == 0) {
    ESP_LOGW(TAG, "starting wifi without nvs");
    cfg.nvs_enable = false;
  }'''
    s=replace_once(s,old,"  // VENTA_B39_PROTECTED_SOURCE: never use the vendor WiFi NVS namespace.\n  cfg.nvs_enable = false;")
    old='''    if (err != ESP_OK) {
      ESP_LOGW(TAG, "esp_wifi_set_storage failed: %s", esp_err_to_name(err));
    }
    err = esp_wifi_start();'''
    return replace_once(s,old,old.replace('      ESP_LOGW(TAG, "esp_wifi_set_storage failed: %s", esp_err_to_name(err));','      ESP_LOGW(TAG, "esp_wifi_set_storage failed: %s", esp_err_to_name(err));\n      return;'))

def patch_ota(s):
    s=replace_function(s,"OTAResponseTypes IDFOTABackend::begin(size_t image_size, ota::OTAType ota_type) {",
                       "void IDFOTABackend::set_update_md5(",OTA_BEGIN)
    s=replace_function(s,"OTAResponseTypes IDFOTABackend::write(uint8_t *data, size_t len) {",
                       "OTAResponseTypes IDFOTABackend::erase_ahead_(size_t len) {",
                       "OTAResponseTypes IDFOTABackend::write(uint8_t *data, size_t len) { (void)data; (void)len; return OTA_RESPONSE_ERROR_UNSUPPORTED_OTA_TYPE; }\n\n")
    s=replace_function(s,"OTAResponseTypes IDFOTABackend::erase_ahead_(size_t len) {",
                       "OTAResponseTypes IDFOTABackend::end() {",
                       "OTAResponseTypes IDFOTABackend::erase_ahead_(size_t len) { (void)len; return OTA_RESPONSE_ERROR_UNSUPPORTED_OTA_TYPE; }\n\n")
    s=replace_function(s,"OTAResponseTypes IDFOTABackend::end() {","void IDFOTABackend::abort() {",
                       "OTAResponseTypes IDFOTABackend::end() { return OTA_RESPONSE_ERROR_UNSUPPORTED_OTA_TYPE; }\n\n")
    s=replace_function(s,"void IDFOTABackend::abort() {","}  // namespace esphome::ota",
                       "void IDFOTABackend::abort() {}\n\n")
    for prohibited in ("esp_ota_resume(", "esp_ota_write(", "esp_ota_set_boot_partition(", "esp_partition_erase_range("):
        if prohibited in s:
            raise ValueError("destructive OTA path remains")
    return s

def apply(root):
    root=Path(root)
    originals={}
    for rel,expected in EXPECTED.items():
        raw=(root/rel).read_bytes()
        if hashlib.sha256(raw).hexdigest()!=expected:
            raise ValueError(f"unreviewed upstream source: {rel}")
        originals[rel]=raw.decode("utf-8")
    modifications=[patch_preferences,patch_wifi,patch_ota]
    changed={rel:fn(originals[rel]) for rel,fn in zip(EXPECTED,modifications)}
    for rel,s in changed.items():
        if MARKER not in s:
            raise ValueError("protection marker absent")
    for rel,s in changed.items():
        (root/rel).write_bytes(s.encode("utf-8"))
    return {rel:hashlib.sha256(s.encode("utf-8")).hexdigest() for rel,s in changed.items()}

if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("--package-root",type=Path,required=True)
    for rel,digest in apply(p.parse_args().package_root).items():
        print(f"Protected {rel}: {digest}")
