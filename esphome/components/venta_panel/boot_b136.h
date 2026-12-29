#pragma once
#include "recovery_probe_b130.h"
#include "unknown_boot_b136.h"
#include "lasting_b138.h"
#include "store_esp32_b138.h"
#include "update_b139.h"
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
inline bool alone(){return boot==Boot::Alone;}
inline bool settled(){return boot==Boot::Known||alone();} // a device this firmware knows
inline std::atomic<bool> updating{false}; // an update is being received or waits for its restart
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
// The other program slot, once both belong to this firmware.
inline bool select_other(){OtherApp o;return o.other_app()&&o.other_valid()&&o.select_other();}
inline venta_b139::First first_slot(){
  const auto *p=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_0,"app0");
  if(!p)return venta_b139::First::Unreadable;
  uint8_t d[32];
  for(int i=0;i<2;++i)if(esp_partition_get_sha256(p,d)==ESP_OK) // checks the whole program
    return std::memcmp(d,venta_backup::TrialReturnB123::native_digest,sizeof(d))?venta_b139::First::Other:venta_b139::First::Reference;
  return venta_b139::First::Unreadable;
}
inline bool same_project(){
  const auto *p=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_0,"app0");esp_app_desc_t d{};
  return p&&esp_ota_get_partition_description(p,&d)==ESP_OK&&!std::strncmp(d.project_name,esp_app_get_description()->project_name,sizeof(d.project_name));
}
inline bool original_gone(bool allowed){
  const auto *run=esp_ota_get_running_partition();
  if(!run||!esphome::venta_panel::settings_nvs::reviewed_table())return false;
  if(run->address==0x10000)return true;
  if(run->address!=venta_b138::slot_at)return false;
  const bool same=same_project();
  return (allowed||same)&&venta_b139::original_gone(false,first_slot(),allowed,same); // no extra check while it is protected
}
struct StayPort {
  bool select_own(){
    if(alone())return !leaving&&!updating.load()&&esp_ota_set_boot_partition(esp_ota_get_running_partition())==ESP_OK;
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
    if(alone()||leaving||!venta_b138::staying)return false;
    const auto *o=venta_backup::reviewed_original_partition(venta_backup::BootSelection::original_return);
    if(!o||esp_ota_set_boot_partition(o)!=ESP_OK)return false;
    venta_b138::staying=false;return venta_b125::selected();
  }
  void run_for(uint64_t ms){if(!leaving&&!alone())venta_b125::deadline.postpone(venta_b125::now()+ms);}
  static bool settings_nvs_own(){return esphome::venta_panel::settings_nvs::reviewed_layout(esphome::venta_panel::settings_nvs::ProbeBoot::ReplacementSelected);}
};
// Start without the Venta Original Firmware. It must not run through the checks below: they would
// select the first slot as if the original were still there.
inline void prepare_alone(venta_b138::StartInfo i){
  boot=Boot::Alone;venta_b138::staying=true;i.wish=venta_b138::Stay::Lasting;
  const auto s=lasting.begin(i,crash_count);
  const auto pick=venta_b139::pick(s==venta_b138::Start::GiveUp,i.proven,s!=venta_b138::Start::Normal&&[]{OtherApp o;return o.other_app()&&o.other_valid();}());
  if(s==venta_b138::Start::GiveUp){crash_count.set(0);if(pick==venta_b139::Pick::OtherNow&&select_other()){esp_restart();return;}
    i.why=venta_b138::Reset::PowerOn;lasting.begin(i,crash_count);}
  if(pick==venta_b139::Pick::Other){lasting.started(!select_other(),0);return;}
  const auto *own=esp_ota_get_running_partition(),*next=esp_ota_get_boot_partition();
  lasting.started((next&&next->address==own->address)||esp_ota_set_boot_partition(own)==ESP_OK,0);
}
inline void prepare(){
  if(boot!=Boot::NotStarted)return;
  {
    venta_b138::FlashArea area;venta_b138::StartInfo i;i.why=reset_kind();bool allowed=false;
    if(area.open()){venta_b138::Store<venta_b138::FlashArea> store(area);if(const auto s=store.load()){i.wish=venta_b138::Stay(s->stay);i.proven=s->good_build==build_id();allowed=s->overwrite!=0;}}
    if(original_gone(allowed)){prepare_alone(i);return;}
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
inline bool page_ready(){return boot==Boot::Known?venta_b125::network_ready():is_unknown()||alone();}
inline uint64_t remaining(){
  const auto t=venta_b125::now();
  return boot==Boot::UnknownStay||alone()?venta_b125::Deadline::duration_ms:boot==Boot::UnknownReturn?deadline.remaining(t):venta_b125::deadline.remaining(t);
}
inline bool can_return(){return boot==Boot::Known||(boot==Boot::UnknownReturn&&original.other_selected());}
inline void shorten(uint64_t at){if(alone())return;leaving=true;if(boot==Boot::UnknownReturn)deadline.shorten(at);else venta_b125::deadline.shorten(at);}
inline void tick(){
  if(alone())return;
  if(!is_unknown()){venta_b125::tick();return;}
  using C=venta_b125::Check;
  deadline.tick(venta_b125::now(),[](){return original.other_selected()?C::Verified:C::SelectionUnavailable;},[](){esp_restart();});
}
// Hardware may be observed: reviewed device, or an unknown one unlocked at own risk.
inline bool hardware_allowed(){
  if(alone())return true;
  if(is_unknown())return risk.load()&&(boot==Boot::UnknownStay||deadline.state()==venta_b125::DeadlineState::Waiting);
  return venta_b125::phase==venta_b125::Phase::Ready&&venta_b125::full_slot_match&&venta_b125::stable&&
    venta_b125::deadline.state()==venta_b125::DeadlineState::Waiting;
}
}
