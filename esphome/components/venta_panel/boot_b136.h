#pragma once
#include "recovery_probe_b130.h"
#include "unknown_boot_b136.h"
#include "lasting_b138.h"
#include "store_esp32_b138.h"
#include <esp_attr.h>
#include <atomic>
#include <esp_image_format.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
namespace venta_b136 {
struct OtherApp {
  const esp_partition_t *part=nullptr;
  bool other_app(){
    const auto *run=esp_ota_get_running_partition();
    part=run?esp_ota_get_next_update_partition(run):nullptr;
    return part&&part->address!=run->address;
  }
  bool other_valid(){
    esp_partition_pos_t pos{part->address,part->size};esp_image_metadata_t meta{};
    return esp_image_verify(ESP_IMAGE_VERIFY_SILENT,&pos,&meta)==ESP_OK;
  }
  bool select_other(){return esp_ota_set_boot_partition(part)==ESP_OK;}
  bool other_selected()const{const auto *s=esp_ota_get_boot_partition();return part&&s&&s->address==part->address;}
};
inline OtherApp original;
inline Boot boot=Boot::NotStarted;
inline venta_b125::Deadline deadline; // unknown models only
inline std::atomic<bool> risk{false};
inline bool is_unknown(){return unknown(boot);}
// Permanent operation. The counter lies in memory that survives a crash, but no power cut.
RTC_NOINIT_ATTR inline venta_b138::CrashCount crash_count;
inline venta_b138::Lasting lasting;
inline bool leaving=false; // a return has been requested: nothing may prolong the running time any more
inline venta_b138::Reset reset_kind(){
  switch(esp_reset_reason()){
    case ESP_RST_SW:return venta_b138::Reset::Software;
    case ESP_RST_PANIC:case ESP_RST_INT_WDT:case ESP_RST_TASK_WDT:case ESP_RST_WDT:case ESP_RST_BROWNOUT:return venta_b138::Reset::Crash;
    default:return venta_b138::Reset::PowerOn;
  }
}
inline uint32_t build_id(){const auto *d=esp_app_get_description();uint32_t v=0;std::memcpy(&v,d->app_elf_sha256,4);return v?v:1;}
struct StayPort {
  bool select_own(){
    if(leaving||venta_b138::staying||!venta_b125::network_ready())return false;
    const auto *own=esp_ota_get_running_partition();
    if(!own||own->address!=venta_b138::slot_at)return false;
    venta_b138::staying=true; // accepted from now on, whichever of the two is selected
    if(esp_ota_set_boot_partition(own)==ESP_OK&&settings_nvs_own())return true;
    // Undo: the original must be selected, exactly as before.
    if(const auto *o=venta_backup::reviewed_original_partition(venta_backup::BootSelection::original_return))esp_ota_set_boot_partition(o);
    venta_b138::staying=false;return false;
  }
  bool select_original(){
    if(leaving||!venta_b138::staying)return false;
    const auto *o=venta_backup::reviewed_original_partition(venta_backup::BootSelection::original_return);
    if(!o||esp_ota_set_boot_partition(o)!=ESP_OK)return false;
    venta_b138::staying=false;return venta_b125::selected();
  }
  void run_for(uint64_t ms){if(!leaving)venta_b125::deadline.postpone(venta_b125::now()+ms);}
  static bool settings_nvs_own(){return esphome::venta_panel::settings_nvs::reviewed_layout(esphome::venta_panel::settings_nvs::ProbeBoot::ReplacementSelected);}
};
inline void prepare(){
  if(boot!=Boot::NotStarted)return;
  {
    venta_b138::FlashArea area;venta_b138::StartInfo i;i.why=reset_kind();
    if(area.open()){venta_b138::Store<venta_b138::FlashArea> store(area);if(const auto s=store.load()){i.wish=venta_b138::Stay(s->stay);i.proven=s->good_build==build_id();}}
    venta_b138::staying=lasting.begin(i,crash_count)==venta_b138::Start::Normal;
  }
  venta_b125::prepare(true);
  boot=decide(venta_b125::network_ready(),venta_b125::deadline.state()==venta_b125::DeadlineState::Waiting,original);
  if(boot==Boot::UnknownReturn)deadline.arm(venta_b125::now(),true);
  if(boot!=Boot::Known&&venta_b138::staying){ // something is not as expected: next start is the original
    if(const auto *o=venta_backup::reviewed_original_partition(venta_backup::BootSelection::original_return))esp_ota_set_boot_partition(o);
    venta_b138::staying=false;
  }
  lasting.started(boot==Boot::Known&&venta_b138::staying,0);
}
inline bool page_ready(){return boot==Boot::Known?venta_b125::network_ready():is_unknown();}
inline uint64_t remaining(){
  const auto t=venta_b125::now();
  return boot==Boot::UnknownStay?venta_b125::Deadline::duration_ms:boot==Boot::UnknownReturn?deadline.remaining(t):venta_b125::deadline.remaining(t);
}
inline bool can_return(){return boot==Boot::Known||(boot==Boot::UnknownReturn&&original.other_selected());}
inline void shorten(uint64_t at){leaving=true;if(boot==Boot::UnknownReturn)deadline.shorten(at);else venta_b125::deadline.shorten(at);}
inline void tick(){
  if(!is_unknown()){venta_b125::tick();return;}
  using C=venta_b125::Check;
  deadline.tick(venta_b125::now(),[](){return original.other_selected()?C::Verified:C::SelectionUnavailable;},[](){esp_restart();});
}
// Hardware may be observed: reviewed device, or an unknown one unlocked at own risk.
inline bool hardware_allowed(){
  if(is_unknown())return risk.load()&&(boot==Boot::UnknownStay||deadline.state()==venta_b125::DeadlineState::Waiting);
  return venta_b125::phase==venta_b125::Phase::Ready&&venta_b125::full_slot_match&&venta_b125::stable&&
    venta_b125::deadline.state()==venta_b125::DeadlineState::Waiting;
}
}
