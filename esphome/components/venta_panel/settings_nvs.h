#pragma once
#ifdef USE_ESP32
#include "boot_choice_b138.h"
#include "settings_journal.h"
#include <cstring>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <nvs.h>

// Shared NVS adapter for a protected build only. Never initializes, erases, or
// reformats NVS. A separate qualified core initializes the existing partition.
// No application, EEPROM, SPIFFS, partition table or OTA write path here.
namespace esphome::venta_panel::settings_nvs {
using namespace settings_journal;
inline constexpr const char *partition="nvs",*journal_namespace="venta_pref",*core_namespace="venta_esphome";
inline constexpr unsigned reserve_entries=64;
enum class Presence:uint8_t {Absent, Present, Unknown};
struct Probe {bool layout_ok=false,stats_ok=false;unsigned free_entries=0;Presence core=Presence::Unknown,journal=Presence::Unknown;};
inline bool exact(const esp_partition_t *p,esp_partition_type_t type,esp_partition_subtype_t subtype,
                  uint32_t address,uint32_t size,const char *label) {
  return p&&p->type==type&&p->subtype==subtype&&p->address==address&&p->size==size&&!std::strcmp(p->label,label);
}
enum class ProbeBoot:uint8_t {ReplacementSelected, OriginalSelectedForReadOnlyReturn};
// The table alone, whichever of the two programs runs or is selected.
inline bool reviewed_table() {
  auto *n=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_NVS,partition);
  auto *a=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_0,"app0");
  auto *o=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_OTA,"otadata");
  auto *e=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,"eeprom");
  auto *s=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,"spiffs");
  return exact(n,ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_NVS,0x9000,0x5000,partition)&&
     exact(o,ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_OTA,0xe000,0x2000,"otadata")&&
     exact(e,ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,0x3d0000,0x8000,"eeprom")&&
     exact(s,ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,0x3d8000,0x28000,"spiffs")&&
     exact(a,ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_0,0x10000,0x1e0000,"app0")&&
     exact(esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_1,"app1"),ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_1,0x1f0000,0x1e0000,"app1");
}
inline bool reviewed_layout(ProbeBoot mode=ProbeBoot::ReplacementSelected) {
  return reviewed_table()&&
     exact(esp_ota_get_running_partition(),ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_1,0x1f0000,0x1e0000,"app1")&&
     (mode==ProbeBoot::ReplacementSelected
       ? exact(esp_ota_get_boot_partition(),ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_1,0x1f0000,0x1e0000,"app1")
       : mode==ProbeBoot::OriginalSelectedForReadOnlyReturn &&
         (exact(esp_ota_get_boot_partition(),ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_0,0x10000,0x1e0000,"app0")||
          (venta_b138::staying&&exact(esp_ota_get_boot_partition(),ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_1,0x1f0000,0x1e0000,"app1"))));
}
inline Presence presence(const char *ns) {
  nvs_handle_t h=0;
  auto err=nvs_open_from_partition(partition,ns,NVS_READONLY,&h);
  if(err==ESP_ERR_NVS_NOT_FOUND)return Presence::Absent;
  if(err!=ESP_OK)return Presence::Unknown;
  nvs_close(h);return Presence::Present;
}
inline Probe probe(ProbeBoot mode=ProbeBoot::ReplacementSelected) {
  Probe p;p.layout_ok=reviewed_layout(mode);
  if(!p.layout_ok)return p;
  nvs_stats_t s{};
  p.stats_ok=nvs_get_stats(partition,&s)==ESP_OK;
  if(p.stats_ok)p.free_entries=s.free_entries;
  p.core=presence(core_namespace);p.journal=presence(journal_namespace);
  return p;
}
// Qualification evidence must be verified by a separately reviewed caller.
// These bits are not themselves a hash, safety proof, or ownership attestation.
struct Evidence {bool original_hash_verified=false,namespace_ownership_verified=false,coexistence_qualified=false;};
class Backend {
 public:
  explicit Backend(Evidence evidence={}):evidence_(evidence) {}
  ~Backend(){if(pending_)nvs_close(pending_);}
  Backend(const Backend &)=delete;
  Backend &operator=(const Backend &)=delete;
  Read read(unsigned i) {
    if(i>1||pending_||!reviewed_layout())return {ReadStatus::IoError};
    nvs_handle_t handle=0;
    auto err=nvs_open_from_partition(partition,journal_namespace,NVS_READONLY,&handle);
    if(err==ESP_ERR_NVS_NOT_FOUND)return {ReadStatus::Missing};
    if(err!=ESP_OK)return {ReadStatus::IoError};
    Record r{};size_t len=0;
    err=nvs_get_blob(handle,key(i),nullptr,&len);
    if(err==ESP_ERR_NVS_NOT_FOUND){nvs_close(handle);return {ReadStatus::Missing};}
    // Unknown type/length means ownership uncertainty: refuse, not overwrite.
    if(err!=ESP_OK||len!=r.size()){nvs_close(handle);return {ReadStatus::IoError};}
    err=nvs_get_blob(handle,key(i),r.data(),&len);
    nvs_close(handle);
    if(err!=ESP_OK||len!=r.size())return {ReadStatus::IoError};
    return {ReadStatus::Present,r};
  }
  bool write(unsigned i,const Record &r) {
#ifndef VENTA_NVS_ENABLE_WRITES
    (void)i;(void)r;return false;
#else
    if(i>1||pending_||!decode(r)||!evidence_.original_hash_verified||
       !evidence_.namespace_ownership_verified||!evidence_.coexistence_qualified)return false;
    auto p=probe();
    if(!p.layout_ok||!p.stats_ok||p.free_entries<reserve_entries||
       p.journal==Presence::Unknown)return false;
    nvs_handle_t h=0;
    if(nvs_open_from_partition(partition,journal_namespace,NVS_READWRITE,&h)!=ESP_OK)return false;
    if(nvs_set_blob(h,key(i),r.data(),r.size())!=ESP_OK){nvs_close(h);return false;}
    pending_=h;return true;
#endif
  }
  bool sync() {
    if(!pending_)return false;
    auto h=pending_;pending_=0;
    if(!reviewed_layout()){nvs_close(h);return false;}
    const auto result=nvs_commit(h);
    nvs_close(h);return result==ESP_OK;
  }
 private:
  static const char *key(unsigned i){return i?"slot1":"slot0";}
  Evidence evidence_;
  nvs_handle_t pending_=0;
};
}
#endif // USE_ESP32
