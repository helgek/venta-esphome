"""Third hardening step: the OTA backend of ESPHome asks the firmware before it erases anything, and never
writes behind 0x1dc000 of a program slot, where the settings of the Venta ESPHome Firmware lie.

Exact anchors or refusal. Bootloader and partition table updates are refused at build time (allow_partition_access)."""
MARK="VENTA_B139_GUARDED_UPDATE"
LIMIT="VENTA_UPDATE_LIMIT"
STEPS=[
('''std::unique_ptr<IDFOTABackend> make_ota_backend() {''',f'''// {MARK}: set by the firmware. Without them every update is refused.
bool (*venta_update_begin)(size_t size) = nullptr;
void (*venta_update_failed)() = nullptr;
static constexpr size_t {LIMIT} = 0x1DC000;  // the settings start here, never erase or write behind it
#ifdef USE_OTA_PARTITIONS
#error "The memory layout must stay as it is"
#endif

std::unique_ptr<IDFOTABackend> make_ota_backend() {{'''),
('''  if (image_size != 0 && image_size > this->partition_->size) {
    return OTA_RESPONSE_ERROR_ESP32_NOT_ENOUGH_SPACE;
  }
''',f'''  if (image_size == 0 || image_size > {LIMIT} || this->partition_->size != 0x1E0000) {{
    return OTA_RESPONSE_ERROR_ESP32_NOT_ENOUGH_SPACE;
  }}
  if (venta_update_begin == nullptr || venta_update_failed == nullptr || !venta_update_begin(image_size)) {{
    return OTA_RESPONSE_ERROR_UNSUPPORTED_OTA_TYPE;  // the reason is in the log
  }}
'''),
('''  if (this->written_ + len > this->partition_->size) {''',f'''  if (this->written_ + len > {LIMIT}) {{'''),
('''next_erase_end(end, this->partition_->size)''',f'''next_erase_end(end, {LIMIT})'''),
('''  this->written_ = 0;
  this->erased_end_ = 0;
}
''','''  this->written_ = 0;
  this->erased_end_ = 0;
  if (venta_update_failed != nullptr)
    venta_update_failed();
}
'''),
]
def patch(s):
    if MARK in s or "VENTA_B39_PROTECTED_SOURCE" in s:raise ValueError("already changed")
    for a,b in STEPS:
        if s.count(a)!=1:raise ValueError("unexpected source anchor: "+a.strip().split("\n")[0])
        s=s.replace(a,b)
    if s.count("esp_partition_erase_range(")!=1 or s.count("->size")!=1 or "esp_ota_begin(" in s.replace("esp_ota_begin()",""):
        raise ValueError("unexpected write path")
    if s.index("!venta_update_begin(image_size)")>s.index("esp_ota_resume(this->partition_"):raise ValueError("order")
    return s
