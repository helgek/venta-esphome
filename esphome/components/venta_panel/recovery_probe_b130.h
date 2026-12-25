#pragma once
#include "recovery_policy_b129.h"
#include "backup_return_b123.h"
#include "app0_integrity_esp32.h"
#include "shared_monitor_b130.h"
#include <esp_system.h>
#include <esp_timer.h>
#include <string>
namespace venta_b125 {
using namespace esphome::venta_panel;
inline venta_backup::MutationGate shared;
inline venta_backup::TrialReturnB123 recovery(shared);
inline storage_b130::Monitor<app0_integrity::Sha256> monitor;
inline Deadline deadline;
inline Phase phase=Phase::NotStarted;
inline bool attempted=false;
inline bool stable=false;
inline bool full_slot_match=false;
inline uint64_t now(){return uint64_t(esp_timer_get_time())/1000;}
inline bool selected(){return recovery.ready()&&settings_nvs::reviewed_layout(settings_nvs::ProbeBoot::OriginalSelectedForReadOnlyReturn);}
inline bool baseline(bool initial){
  using namespace settings_nvs;
  const esp_partition_t *parts[]={
    esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_NVS,"nvs"),
    esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,"eeprom"),
    esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,"spiffs")};
  const auto allowed=[&](){return full_slot_match&&selected()&&
    exact(parts[0],ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_NVS,0x9000,0x5000,"nvs")&&
    exact(parts[1],ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,0x3d0000,0x8000,"eeprom")&&
    exact(parts[2],ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,0x3d8000,0x28000,"spiffs");};
  const auto reader=[&](size_t region,uint32_t off,uint8_t*p,size_t n){
    if(region>=3||!parts[region])return false;
    const auto limit=shared_read_monitor::region_sizes[region];
    return off<=limit&&n<=limit-off&&esp_partition_read(parts[region],off,p,n)==ESP_OK;};
  using S=storage_b130::Status;
  if(initial){
    if(!monitor.start(true,uint32_t(now())))return false;
    while(monitor.status()==S::Scanning)monitor.step(reader,allowed,uint32_t(now()));
  }else if(monitor.status()==S::Scanning)monitor.step(reader,allowed,uint32_t(now()));
  return monitor.status()==S::Stable||(!initial&&monitor.status()==S::Scanning);
}
inline void prepare(bool timed){
  if(attempted)return;
  attempted=true;
  // B101 order: exact layout, raw/native app verification and preselection;
  // one full slot check before any networking, then one shared baseline.
  phase=start([](){return venta_b138::staying?settings_nvs::reviewed_layout()&&recovery.arm_staying():
      settings_nvs::reviewed_layout()&&recovery.arm(venta_backup::ReturnPolicy::manual_passive);},
    [](){full_slot_match=selected()&&app0_integrity::verify_live(settings_nvs::ProbeBoot::OriginalSelectedForReadOnlyReturn)==app0_integrity::Result::Match;return full_slot_match;},
    [timed](){deadline.arm(now(),timed);},
    [](){stable=baseline(true);return stable;});
}
inline bool network_ready(){return phase==Phase::Ready&&full_slot_match&&stable&&selected();}
inline bool guard_start(){
  if(!stable)return false;
  if(!monitor.start(false,uint32_t(now()))){stable=false;return false;}
  return true;
}
inline bool guard_slice(){
  if(stable&&monitor.status()==storage_b130::Status::Scanning)stable=baseline(false);
  return stable&&monitor.status()==storage_b130::Status::Stable;
}
inline Check return_check(){
  if(!full_slot_match)return Check::IntegrityRefused;
  if(venta_b138::staying){ // leaving permanent operation: select the original, from here on strict checks
    const auto *p=venta_backup::reviewed_original_partition(venta_backup::BootSelection::original_return);
    if(!p||esp_ota_set_boot_partition(p)!=ESP_OK)return Check::SelectionUnavailable;
    venta_b138::staying=false;
  }
  if(!selected())return Check::SelectionUnavailable;
  // No re-selection or write. Full-slot digest includes the raw application.
  const auto result=app0_integrity::verify_live(settings_nvs::ProbeBoot::OriginalSelectedForReadOnlyReturn);
  if(result==app0_integrity::Result::Denied)return Check::SelectionUnavailable;
  if(result!=app0_integrity::Result::Match)return Check::IntegrityRefused;
  if(!selected())return Check::SelectionUnavailable;
  return Check::Verified;
}
inline void tick(){deadline.tick(now(),return_check,[](){esp_restart();});}
inline std::string status(){
  return "B130,phase="+std::to_string(unsigned(phase))+",preselection_qualified="+std::to_string(full_slot_match)+
    ",full="+std::to_string(full_slot_match)+",stable="+std::to_string(stable)+
    ",deadline="+std::to_string(unsigned(deadline.state()))+",uptime_ms="+std::to_string(now());
}
}
