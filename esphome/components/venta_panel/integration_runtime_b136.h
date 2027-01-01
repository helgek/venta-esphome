#pragma once
#include "shared_bus_b136.h"
#include "panel_session_b138.h"
#include "backup_trial_guard_b123.h"
#include "backup_guard_b120.h"
#include "venta_backup_station.h"
#include "entity_bridge_b108.h"
#include "model_gate_b111.h"
#include "irq_capture_esp32_b110.h"
#include "wifi_setup_b115.h"
#include "wifi_esp32_b136.h"
#include "web_access_b135.h"
#include "captive_dns_esp32_b135.h"
#include "settings_exchange_b136.h"
#include "client_info_b136.h"
#include "recovery_gate_b112.h"
#include "motor_esp32_b137.h"
#include "keeper_b138.h"
#include "store_esp32_b138.h"
#include "start_guard_b138.h"
#include "venta_api_b138.h"
#include "venta_counters_b138.h"
#include "log_b138.h"
#include "comfort_b138.h"
#include "api_key_esp32_b138.h"
#include "update_esp32_b139.h"
#include <esp_system.h>
#include "esphome/core/log.h"
#include "esphome/components/logger/logger.h"
#include <esp_mac.h>
#include <esphome/core/version.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>
namespace venta_b136 {
using namespace esphome::venta_panel;
using venta_b138_panel::PanelState;
inline venta_b138_panel::PanelSession panel_session;
inline backup_trial_b123::Gate backup_gate;
inline backup_b120::Fresh backup_fresh,return_fresh,setup_fresh;
inline recovery_b112::Standby off_pattern;
inline std::atomic<bool> return_pending{false};
inline bool returning=false,initialized=false,irq_ready=false;
inline uint32_t climate_count=0,panel_restarts=0;
inline uint64_t raw_generation=0;
inline void wipe_string(std::string& s){volatile char* p=s.data();for(size_t i=0;i<s.size();++i)p[i]=0;s.clear();}
inline uint32_t ms(){return uint32_t(venta_b125::now());}
inline auto& bridge(){return entity_b108::shared();}
inline auto& lease_gate(){return venta_b125::shared;}
inline bool return_ready(){return !return_pending.load()&&return_fresh.valid(ms());}
inline bool return_busy(){return return_pending.load();}
inline bool request_return(std::string_view attestation){
  if(attestation!="assembled-filled-stopped"||!return_ready())return false;
  bool expected=false;return return_pending.compare_exchange_strong(expected,true);
}
inline bool backup_ready(){return !return_pending.load()&&backup_fresh.valid(ms());}
inline bool setup_ready(){return !return_pending.load()&&setup_fresh.valid(ms());}
// B138: lasting settings and the way out with the Power key.
inline venta_b138::FlashArea flash_area;
inline venta_b138::Keeper<venta_b138::FlashArea> keeper(flash_area);
// Operating time including the manufacturer firmware; like there it counts while the device has power.
inline uint32_t operation_base=0;
inline uint32_t operation_blocks(){return operation_base+uint32_t(venta_b125::now()/600000u);}
inline venta_b138::Settings chosen; // what should be kept; the parts shown by the bridge are added when saving
inline venta_b138::PowerHold power_hold;
inline venta_b138::PowerHold::Phase power_phase=venta_b138::PowerHold::Phase::None;
inline std::optional<uint32_t> exit_since,resume_since,restart_at;
inline bool settings_applied=false;
inline std::atomic<bool> resume_wish{false},erase_request{false},erased{false};
inline std::atomic<uint8_t> overwrite_state{0}; // 0 locked, 1 checked backup, 2 without backup
inline std::atomic<int> overwrite_request{-1};
// Fan: free as soon as the model is confirmed or unlocked at own risk (owner decision 2026-12-23).
inline bool fan_moving(){using P=venta_b137::Phase;const auto s=venta_b137::shared.get();return s.phase==P::Active||s.phase==P::Stopping||(s.mask<=63&&s.mask&1);}
inline bool operating_off(){
  const auto& v=bridge().state().view;
  return v.settings.mode==integrated_b107::Mode::Off&&!v.water_latched&&!v.other_fault&&v.error==integrated_b107::Error::None;
}
inline model_b111::Evidence model_evidence(){
  model_b111::Evidence e{};
  const auto* original=venta_backup::reviewed_original_partition(venta_backup::BootSelection::original_return);
  if(is_unknown()){
    // Never recognised by mistake: a matching program that failed another start check stays unknown.
    e.layout_ok=original||settings_nvs::reviewed_layout(settings_nvs::ProbeBoot::OriginalSelectedForReadOnlyReturn);
    e.read_ok=true;return e;
  }
  // Replaced by an update that the owner of a confirmed AH510 had allowed: the reference was checked
  // before that, and it is what this firmware was made for. The label question stays.
  if(alone()){e.layout_ok=settings_nvs::reviewed_table();e.read_ok=true;e.digest=model_b111::reference;return e;}
  e.layout_ok=original&&venta_b125::network_ready();
  if(e.layout_ok)e.read_ok=esp_partition_get_sha256(original,e.digest.data())==ESP_OK;
  return e;
}
inline void watch_fan(){if(venta_b127::capture.trace.active){venta_b127::capture.trace.running_ok=true;venta_b137::start();}}
inline bool update_begin(size_t size);inline void update_failed();
inline void init(){
  if(initialized||!page_ready())return;
  initialized=true;venta_b139::connect(update_begin,update_failed);
  if(!is_unknown())venta_b127::init(); // unknown: no pin is touched before the own-risk decision
  bridge().connected_symbol_steady(true);
  bridge().init_sleep_display(integrated_b107::SleepDisplay::Black,ms());
  model_b111::gate().boot(bridge(),model_evidence(),ms());
  if(!is_unknown()){backup_gate.storage(alone()||venta_b125::stable,ms());watch_fan();}
}
inline void storage_tick(){
  if(alone()){backup_gate.storage(true,ms());return;} // nothing left to compare
  if(!is_unknown()&&!venta_b125::guard_start())backup_gate.storage(false,ms());
}
inline void storage_slice(){
  if(is_unknown()||alone())return;
  if(venta_b125::monitor.status()==storage_b130::Status::Scanning){
    if(venta_b125::guard_slice())backup_gate.storage(true,ms());
    else if(!venta_b125::stable){backup_gate.storage(false,ms());backup_fresh.publish(false,ms());return_fresh.publish(false,ms());}
  }
}
inline void observe_raw(){
  venta_b127::tick();
  auto& t=venta_b127::capture.trace;
  auto mask=t.fresh(venta_b125::now());
  std::optional<uint8_t> v=mask<=63?std::optional<uint8_t>{mask}:std::nullopt;
  off_pattern.observe(v,ms());backup_gate.sample(v&&*v?std::nullopt:v,ms()); // turning only pauses downloads
  if(t.attempts!=raw_generation){
    raw_generation=t.attempts;
    integrated_b107::Observation o{};
    auto& fan=venta_b137::shared;const auto f=fan.get();using F=venta_b137::Problem;
    bridge().retry_allowed(f.clean&&f.problem!=F::Driver,ms()); // may execute a waiting key press
    if(bridge().take_retry())fan.acknowledge.fetch_add(1);
    const auto problem=f.acknowledged==fan.acknowledge.load()?f.problem:F::None; // answer still pending
    if(bridge().refill_tick(f.clean,problem==F::Water,f.refilled,f.phase==venta_b137::Phase::Active&&f.mask<=63&&f.mask&1,ms()))fan.acknowledge.fetch_add(1);
    o.qualified_water_event=problem==F::Water&&!bridge().state().view.water_latched;
    o.qualified_error=problem==F::Housing?integrated_b107::Error::Enclosure:problem==F::Motor||problem==F::Driver?integrated_b107::Error::Motor:integrated_b107::Error::None;
    o.refill.generation=raw_generation;o.refill.captured_ms=uint32_t(t.last);o.refill.paired_mask=v;
    // Negative/unknown only. No synthetic WATER or positive physical permit.
    bridge().observation(o,ms());
  }
}
inline void cancel_request(){resume_since.reset();backup_fresh.publish(false,ms());bridge().off(ms());}
inline bool command_allowed(){return initialized&&!return_pending.load()&&operating()&&!wifi_setup_b115::setup().busy();}
template<class Fn> inline bool command(Fn f){
  venta_backup::MutationGate::Lease locked(lease_gate());
  if(!locked()||!command_allowed())return false;
  backup_fresh.publish(false,ms());return f();
}
// One browser request at a time, executed by the main loop through the same guarded
// command path as Home Assistant. HTTP threads never touch the bridge directly.
enum class Web:uint8_t {None,Mode,Stage,Target,Brightness,Dim,Service,SleepDisplay,Press,Restart,RestartEvery,Resume,RunningBlack,Api,KeepAddress,LogLevel,Timer,AutoLimit,Lock,FixHumidity,FixTemperature};
inline std::mutex web_mutex;
inline venta_api_b138::Request api_request;
inline std::string api_state;
inline Web web_kind=Web::None;
inline float web_value=0;
inline std::string web_state;
inline std::atomic<uint32_t> web_done{0};
// Last network change through the page: 0 none, 1 joined, 2 failed and went back.
inline std::atomic<uint8_t> join_result{0};
inline std::atomic<bool> hotspot_client{false},hotspot_on{false};
inline std::vector<client_b136::Client> clients; // web_mutex
inline wifi_b136::Port::Link link;inline std::string known_network;inline client_b136::Lit lit; // main loop only
inline std::vector<client_b136::Client> client_snapshot(){std::lock_guard<std::mutex> l(web_mutex);return clients;}
// 0 nothing, 1 unlock at own risk, 2 lock again. Set by the password-protected page only.
inline std::atomic<uint8_t> risk_request{0};
inline bool request_risk(bool accept){
  // A device already confirmed as AH510 has nothing to unlock.
  if(return_pending.load()||(!is_unknown()&&!risk.load()&&model_b111::gate().state()!=model_b111::State::AwaitingLabel))return false;
  risk_request.store(accept?1:2);return true;
}
inline void own_risk_tick(){
  const auto want=risk_request.exchange(0);
  if(!want||(!is_unknown()&&chosen.model_confirmed))return;
  venta_backup::MutationGate::Lease locked(lease_gate());
  if(!locked()){risk_request.store(want);return;}
  // Pause the sensor only between two measurements, so it can continue after a later unlock.
  if(want==2){if(fan_moving()){bridge().off(ms());risk_request.store(want);return;}
    // The reviewed device keeps measuring while it waits for the label; only an unknown one stops.
    if(!is_unknown()){bridge().off(ms());if(model_b111::gate().own_risk(bridge(),false,ms()))risk.store(false);return;}
    using P=venta_b128::Step;if(climate.step!=P::Idle&&climate.step!=P::NotStarted&&climate.step!=P::Stopped){risk_request.store(want);return;}
    bridge().off(ms());model_b111::gate().own_risk(bridge(),false,ms());risk.store(false);return;}
  if(!model_b111::gate().own_risk(bridge(),true,ms()))return;
  risk.store(true);
  if(!is_unknown())return; // inputs and sensor are already being read
  // Fresh observation; commands stay refused until the inputs look like a stopped device.
  venta_b127::capture=venta_b127::Capture{};panel_session=venta_b138_panel::PanelSession{};
  venta_b127::init();watch_fan();
}
inline bool fan_free(){return model_b111::operable(model_b111::gate().state())&&hardware_allowed()&&!return_pending.load()&&!exit_since;}
inline const char *word_fan(){
  using P=venta_b137::Phase;const auto p=venta_b137::shared.get().phase;
  return p==P::Fault?"fault":p==P::Stopping?"stopping":p==P::Active?"running":fan_free()?"ready":"locked";
}
inline const char *word_water(){return bridge().state().view.water_latched?(bridge().trying()?"Checking for water":"Waiting for water"):fan_moving()?"Enough water":"Checked while the fan runs";}
// Publishes the wish for the fan task; the task itself checks and stops independently.
inline void fan_tick(){
  auto& f=venta_b137::shared;auto& b=bridge();const auto t=ms();
  const bool ok=fan_free();
  const auto rem=remaining();
  if((rem<20000||!ok)&&fan_moving()&&b.state().view.settings.mode!=integrated_b107::Mode::Off)b.off(t);
  const unsigned want=ok&&operating()&&rem>=20000?b.demand_stage(t):0;
  f.testing.store(b.trying());f.want.store(uint8_t(want));f.permit.store((ok||fan_moving())&&hardware_allowed()&&rem>15000);f.beat.store(t);
}
inline void light_tick(){
  const auto& v=bridge().state().view;auto d=v.display.backlight;using N=network_display::State;
  // Standby lights only the power symbol; a visible Wi-Fi symbol needs the running light too.
  if(d.profile==venta_display::Backlight::Standby&&v.network!=N::Local&&v.network!=N::Subscribed)d.channel0=live_display::kCurve[10];
  if(power_phase==venta_b138::PowerHold::Phase::Warning||exit_since){d.channel0=ms()/250%2?live_display::kCurve[10]:0;d.channel1=0;}
  venta_b137::backlight.set(d.channel0,d.channel1);
}
inline bool web_post(Web kind,float value){
  std::lock_guard<std::mutex> l(web_mutex);
  if(web_kind!=Web::None)return false;
  web_kind=kind;web_value=value;return true;
}
inline bool api_post(const venta_api_b138::Request &r){
  std::lock_guard<std::mutex> l(web_mutex);
  if(web_kind!=Web::None)return false;
  web_kind=Web::Api;api_request=r;return true;
}
inline std::string api_snapshot(){std::lock_guard<std::mutex> l(web_mutex);return api_state;}
inline std::string web_snapshot(){std::lock_guard<std::mutex> l(web_mutex);return web_state;}
// Fixed English words; the page translates them.
inline const char *word_network(network_display::State n){
  using N=network_display::State;
  switch(n){case N::Disabled:return "Disabled";case N::Connecting:return "Connecting";case N::Local:return "Connected";case N::Subscribed:return "Connected to Home Assistant";
    case N::Hotspot:case N::HotspotClient:return "Hotspot";default:return "Unknown";}
}
inline const char *word_error(const integrated_b107::View &v){
  using E=integrated_b107::Error;
  switch(v.error){case E::Enclosure:return "E1";case E::Motor:return "E2";case E::NetworkSetup:return "E3";default:return v.other_fault?"Other fault":"None";}
}
inline const char *word_model(model_b111::State m){
  using S=model_b111::State;
  switch(m){case S::Confirmed:return "AH510 confirmed";case S::OwnRisk:return is_unknown()?"Unknown model, own risk":"Other model, own risk";case S::AwaitingLabel:case S::Pending:return "Not confirmed";case S::NotChecked:return "Not checked yet";default:return "Unknown model";}
}
inline const char *word_result(entity_b108::Result r){
  using R=entity_b108::Result;return r==R::Accepted?"Accepted":r==R::None?"None":"Not accepted";
}
inline std::string link_json(){
  using namespace client_b136;const auto &k=link;if(!k.valid)return ",\"link\":null";
  static constexpr const char *phy[]={"","802.11b (Wi-Fi 1)","802.11g (Wi-Fi 3)","802.11n (Wi-Fi 4)"};
  static constexpr const char *auth[]={"Open","WEP","WPA","WPA2","WPA/WPA2","WPA2 Enterprise","WPA3","WPA2/WPA3"};
  const bool sta=k.rssi!=0;
  return ",\"link\":{\"ssid\":\""+escape(k.ssid)+"\",\"ip\":\""+dotted(k.ip)+"\",\"mac\":\""+mac_text(k.mac)+"\",\"mask\":\""+(sta?dotted(k.mask):"")+"\",\"gateway\":\""+(sta?dotted(k.gateway):"")+"\",\"dns\":\""+dotted(k.dns)+
    "\",\"bssid\":\""+(sta?mac_text(k.bssid):"")+"\",\"phy\":\""+phy[k.phy>3?0:k.phy]+"\",\"auth\":\""+(sta?(k.auth<8?auth[k.auth]:"Other"):"WPA2")+"\",\"rssi\":"+std::to_string(k.rssi)+",\"channel\":"+std::to_string(k.channel)+"}";
}
// Comfort functions of 2026-12-25. Only the main loop changes them; the history is also read by the page.
inline comfort_b138::OffTimer off_timer;
inline comfort_b138::Correction correction;
inline uint8_t key_lock=0; // 0 free, 1 only Power works, 2 none
inline std::mutex history_mutex;inline comfort_b138::History history;
// Fixed network address. The page only leaves a wish here, the main loop does the rest.
inline address_b138::Control address;
inline std::optional<address_b138::Plan> address_wish;   // guarded by web_mutex
inline std::atomic<uint8_t> address_phase{0},address_result{0};
inline std::atomic<uint32_t> address_done{0};
inline void address_tick(esphome::wifi::WiFiComponent *w){
  std::optional<address_b138::Plan> wish;{std::lock_guard<std::mutex> l(web_mutex);wish.swap(address_wish);}
  wifi_b136::AddressPort port(w,chosen.ssid,wifi_setup_b115::setup().busy());const auto t=ms();
  bool done=false;
  if(wish){done=address.request(*wish,port,t);if(!done)address_result.store(255);}
  address.tick(port,t);
  chosen.address=chosen.ssid.empty()?address_b138::Plan{}:address.saved();
  address_phase.store(uint8_t(address.phase()));if(!wish||done)address_result.store(uint8_t(address.result()));
  if(wish)address_done.fetch_add(1);
}
inline std::string address_json(){
  using R=address_b138::Result;static constexpr const char *word[]={"","Kept","Taken","NoAnswer","WrongNet","Router"};
  return ",\"address_fixed\":"+std::string(address.saved().set()?"true":"false")+",\"address_trial\":"+(address.on_trial()?"true":"false")+",\"address_result\":\""+word[std::min(unsigned(address.result()),unsigned(R::Router))]+"\",\"address_saved\":\""+(address.saved().set()?client_b136::dotted(address.saved().ip):"")+"\"";
}
inline std::atomic<int> stay_wish{0};
inline std::atomic<int> restart_request{0}; // 1 asked, 2 accepted, 3 refused
// The place of the original is written outside the main loop: the same exclusion as for an update.
// written: 1 the Venta Original Firmware is back and selected, 2 this firmware has moved to the second slot.
inline std::atomic<int> written{0};
inline bool restore_ready(){return alone()&&lasting.on()&&!updating.load()&&!leaving&&!written.load()&&!restart_at&&!restart_request.load()&&!erase_request.load()&&!exit_since&&backup_ready();}
// Home Assistant hands over its key: stored at once, or refused so that nobody relies on it.
inline std::atomic<int> key_reset{0}; // 1 asked, 2 done, 3 failed
inline bool key_keep(uint32_t preference,const uint8_t *data,size_t n){
  if(preference!=venta_b138::api_key_preference||n!=venta_b138::api_key_size)return false;
  auto next=chosen;std::copy(data,data+n,next.api_key.begin());
  if(!venta_b138::valid(next)||!keeper.now(next,!fan_moving()&&!venta_b137::shared.want.load(),ms()))return false;
  chosen.api_key=next.api_key;return true;
}
// Priority 1001, right after prepare(): the API starts long before the other settings are needed.
inline void key_offer(){
  const auto s=keeper.load(settled()&&flash_area.open());
  if(s&&!alone()&&lasting.given_up()){ // three crashes in a row: back to the original, permanent operation must be chosen again
    auto n=*s;n.stay=0;n.gave_up=true;keeper.now(n,true,ms());shorten(venta_b125::now());
  }
  venta_b138::api_key_offer(s?s->api_key:venta_b138::ApiKey{},key_keep);
}
inline void key_tick(){if(key_reset.load()==1)key_reset.store(venta_b138::api_key_forget()?2:3);}
inline const char *word_key(){return !venta_b138::api_key_exchange?"Fixed":chosen.api_key==venta_b138::ApiKey{}?"Open":"Set";}
// wifi_chosen: a network was joined, or the owner wants the hotspot only.
// wifi_auto: the network saved by the manufacturer firmware is being tried without asking
// (owner decision, 27 Dec 2026). It becomes the own setting only after it worked; until then
// ESPHome opens the hotspot after a minute, and the page asks.
inline std::atomic<bool> wifi_chosen{false},wifi_auto{false},wifi_none{false};
// From here on the network is an own setting, independent of the manufacturer firmware.
inline void wifi_keep(esphome::wifi::WiFiComponent *w){
  const auto a=w->get_sta();chosen.ssid=a.get_ssid().c_str();chosen.key=a.get_password().c_str();wifi_auto.store(false);wifi_chosen.store(true);
}
inline void wifi_auto_tick(esphome::wifi::WiFiComponent *w,wifi_b136::Port &radio){
  static uint32_t none_at=0;
  if(wifi_none.exchange(false)){wifi_chosen.store(true);if(wifi_auto.exchange(false)){none_at=ms();if(!none_at)none_at=1;}}
  if(wifi_setup_b115::setup().busy()){none_at=0;return;} // another network was entered meanwhile
  // The answer to the page leaves first; the hotspot then restarts once without the network.
  if(none_at&&uint32_t(ms()-none_at)>=1500){none_at=0;wifi_b135::control().handover_to_provisioning();radio.forget_station();}
  if(wifi_auto.load()&&w->is_connected())wifi_keep(w);
}
// Before the radio starts: password and own Wi-Fi. Everything else follows after the model check.
inline void wifi_start(esphome::wifi::WiFiComponent *w){
  const auto s=keeper.load(settled()&&flash_area.open());
  if(s)chosen=*s;
  if(alone()){chosen.stay=2;if(!chosen.overwrite)chosen.overwrite=2;stay_wish.store(2);overwrite_state.store(chosen.overwrite);} // the only mode without the Venta Original Firmware
  if(s){stay_wish.store(chosen.stay);address.load(s->address);resume_wish.store(s->resume_power);overwrite_state.store(chosen.overwrite);
    if(!s->access.empty())web_access_b135::access().change(s->access);}
  if(chosen.wifi_chosen||!chosen.ssid.empty())wifi_import_b136::look();
  else wifi_auto.store(wifi_import_b136::apply(w)==wifi_import_b136::Outcome::Imported);
  if(chosen.wifi_chosen||!chosen.ssid.empty())wifi_chosen.store(true);
  if(!chosen.ssid.empty()){esphome::wifi::WiFiAP a{};a.set_ssid(chosen.ssid.c_str());a.set_password(chosen.key.c_str());w->set_sta(a);}
  else if(!wifi_auto.load())w->clear_sta(); // the compiled network is only a placeholder
}
// Running time chosen by the owner. good: everything needed for control works.
inline void stay_tick(bool good){
  if(!settled()||!settings_applied)return;
  const auto t=ms();const bool still=!fan_moving()&&!venta_b137::shared.want.load()&&!return_pending.load()&&!exit_since&&!updating.load()&&!wifi_setup_b115::setup().busy();
  const auto want=venta_b138::Stay(stay_wish.load());
  venta_backup::MutationGate::Lease free(lease_gate()); // no download is running
  lasting.choose(want);
  if(want==venta_b138::Stay::Lasting&&lasting.healthy()&&chosen.good_build!=build_id())chosen.good_build=build_id();
  // The proof must be stored before this firmware may be selected.
  const bool stored=want!=venta_b138::Stay::Lasting||(keeper.kept().good_build==build_id()&&keeper.kept().stay==2);
  StayPort port;lasting.tick(port,crash_count,good,still&&stored&&free(),t);
  if(restart_request.load()==1){
    // Only where the next start is this firmware again; the fan stands.
    const bool ok=lasting.on()&&venta_b138::staying&&!leaving&&still&&free()&&operating_off()&&keeper.now(chosen,true,t);
    restart_request.store(ok?2:3);if(ok)restart_at=t;
  }
  if(const int w=written.load();w&&!leaving){
    leaving=true;restart_at=t; // "updating" stays set: nothing may select this firmware again
    if(w==1){auto n=chosen;n.overwrite=0;n.stay=0;keeper.now(n,true,t);} // a later installation starts protected and on trial
  }
  if(restart_at&&uint32_t(t-*restart_at)>=1200)esp_restart();
}
inline const char *word_stay(){
  using S=venta_b138::StayState;switch(lasting.state()){case S::Day:return "Day";case S::Checking:return "Checking";case S::Waiting:return "Waiting";case S::On:return "On";case S::Failed:return "Failed";default:return "Trial";}
}
inline void settings_tick(){
  auto &b=bridge();const auto t=ms();const auto &v=b.state().view;const auto &k=keeper.kept();using M=integrated_b107::Mode;
  if(!settled())return;
  if(chosen.model_confirmed&&!settings_applied&&model_b111::gate().state()==model_b111::State::AwaitingLabel)model_b111::gate().request("AH510");
  if(model_b111::gate().state()!=model_b111::State::Confirmed)return;
  if(!settings_applied){
    if(chosen.model_confirmed){
      if(!b.restore_standby(chosen.stage,chosen.target,M(chosen.remembered),chosen.brightness,chosen.dim,t))return;
      b.sleep_display(float(chosen.sleep_display),t);b.running_black(chosen.running_black,t);b.auto_limit(float(chosen.auto_limit),t);key_lock=chosen.key_lock;correction={chosen.fix_humidity,chosen.fix_temperature};b.auto_restart(chosen.restart,t);b.restart_minutes(float(chosen.restart_minutes),t);
      if(chosen.service)b.restore_service(chosen.service,t);
      if(chosen.resume_power&&chosen.was_on&&reset_kind()!=venta_b138::Reset::Crash)resume_since=t; // never by itself after a crash
    }
    operation_base=chosen.operation;
    if(const auto *p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_ANY,"eeprom");p&&!p->encrypted)
      if(const auto o=venta_counters_b138::read([p](uint32_t at,uint8_t *out,size_t n){return esp_partition_read(p,at,out,n)==ESP_OK;},p->size)){
        const uint64_t now=b.service_checkpoint();const auto m=venta_counters_b138::merge(chosen.operation,uint32_t(now),chosen.seen,*o);
        operation_base=m.operation;chosen.seen=m.seen;if(m.service!=uint32_t(now))b.restore_service((now&0xffffffff00000000ull)|m.service,t);
      }
    settings_applied=true;chosen.model_confirmed=true;
  }
  if(erase_request.load()&&!fan_moving()){
    // Without the Venta Original Firmware the next start has to know that this is intended.
    std::optional<venta_b138::Settings> rest;if(alone()){rest.emplace();rest->overwrite=chosen.overwrite;rest->stay=2;rest->good_build=chosen.good_build;}
    erase_request.store(false);erased.store(keeper.forget(rest));}
  // Only by explicit choice of the owner, once per start, and only while nobody switched anything.
  if(resume_since){
    if(v.settings.mode!=M::Off||uint32_t(t-*resume_since)>120000)resume_since.reset();
    else if((!alone()||lasting.on())&&fan_free()&&operating()&&venta_b137::shared.get().clean&&uint32_t(t-*resume_since)>=5000&&b.mode(entity_b108::mode_name(M(chosen.remembered)),t))resume_since.reset();
  }
  // Everything that ends this program switches the fan off itself; that is not the owner's choice.
  if(return_pending.load()||returning||exit_since||resume_since||updating.load()||remaining()<20000)return;
  auto &c=chosen;const bool on=v.settings.mode!=M::Off;
  c.stage=uint8_t(v.settings.stage);c.target=uint8_t(v.settings.target);c.remembered=uint8_t(on?v.settings.mode:v.settings.standby_mode);
  c.brightness=uint8_t(v.settings.brightness);c.dim=v.auto_dim;c.running_black=v.running_black;c.auto_limit=uint8_t(v.auto_limit);c.key_lock=key_lock;c.stay=uint8_t(stay_wish.load());if(c.stay==2)c.gave_up=false;c.fix_humidity=correction.humidity;c.fix_temperature=correction.temperature;if(v.sleep_display)c.sleep_display=uint8_t(*v.sleep_display);
  c.restart=v.auto_restart;c.restart_minutes=uint8_t(v.restart_minutes);c.service=b.service_checkpoint();c.operation=operation_blocks();c.wifi_chosen=wifi_chosen.load();
  c.resume_power=resume_wish.load();c.was_on=c.resume_power&&on;
  if(!venta_b138::valid(c)){c=k;return;}
  const bool still=!fan_moving()&&!venta_b137::shared.want.load();
  const int ask=overwrite_request.load();
  if(ask>=0){auto n=c;n.overwrite=uint8_t(ask);if(keeper.now(n,still,t)){c=n;overwrite_state.store(n.overwrite);}overwrite_request.store(-1);}
  keeper.tick(c,still,t);
}
// ---- Update over the network (ESPHome "Install"). Called by the hardened OTA backend in the main loop,
// before the first byte is erased. False: refused, nothing has changed.
inline bool update_begin(size_t size){
  venta_b139::Facts f;f.size=size;f.alone=alone();
  f.confirmed=boot==Boot::Known&&model_b111::gate().state()==model_b111::State::Confirmed;
  f.allowed=chosen.overwrite&&keeper.usable()&&keeper.kept().overwrite==chosen.overwrite;
  f.permanent=lasting.on()&&venta_b138::staying;
  venta_backup::MutationGate::Lease locked(lease_gate());
  f.busy=!locked()||leaving||updating.load()||return_pending.load()||restart_at||restart_request.load()||exit_since||wifi_setup_b115::setup().busy()||erase_request.load()||keeper.frozen();
  auto answer=venta_b139::check(f);
  using U=venta_b139::Update;
  if(answer==U::Go&&fan_moving()){ // the fan task stops the motor and reports when it stands
    const auto mode=bridge().state().view.settings.mode;const bool was=chosen.was_on;const auto since=ms();
    updating.store(true);bridge().off(since); // from here on the owner's choice "was on" is no longer changed
    while(fan_moving()&&uint32_t(ms()-since)<8000){fan_tick();venta_b139::wait(20);}
    updating.store(false);chosen.was_on=was;
    if(fan_moving()){answer=U::FanRuns;bridge().mode(entity_b108::mode_name(mode),ms());}
  }
  if(answer==U::Go&&!keeper.now(chosen,true,ms()))answer=U::NotStored;
  // An interrupted transfer must end in the running version.
  const auto *own=esp_ota_get_running_partition(),*next=esp_ota_get_boot_partition();
  if(answer==U::Go&&(!own||!next||(own->address!=next->address&&esp_ota_set_boot_partition(own)!=ESP_OK)))answer=U::Busy;
  if(answer!=U::Go){ESP_LOGW("venta","Update refused: %s",venta_b139::text(answer));return false;}
  ESP_LOGW("venta","%s",f.alone?"Update accepted. It replaces the previous version":"Update accepted. It replaces the Venta Original Firmware");
  updating.store(true);backup_fresh.publish(false,ms());return_fresh.publish(false,ms());setup_fresh.publish(false,ms());
  if(!alone()){boot=Boot::Alone;stay_wish.store(2);}
  return true;
}
inline void update_failed(){
  if(updating.exchange(false))ESP_LOGW("venta","Update not completed. This version stays in use");
}
inline const char *word_kept(){return erased.load()?"Erased":!keeper.usable()?"Not available":keeper.failed()?"Error":keeper.pending()?"Saving":"Saved";}
// Power held: warning light after 5 s, original firmware after 10 s. Works with every message
// on the display; the fan is stopped before the restart.
inline void power_tick(){
  using P=venta_b138::PowerHold::Phase;const auto t=ms();
  power_phase=power_hold.tick(panel_session.power_held(t),t);
  if(power_phase==P::Fire&&(can_return()||(alone()&&!updating.load()))&&!exit_since){exit_since=t;resume_since.reset();bridge().off(t);}
  if(exit_since&&alone()){ // previous version, if a complete one is stored; otherwise everything stays as it is
    if(uint32_t(t-*exit_since)<1500||fan_moving()){if(uint32_t(t-*exit_since)>=8000)exit_since.reset();return;}
    if(select_other()){leaving=true;esp_restart();}else ESP_LOGW("venta","No previous version to go back to");
    exit_since.reset();return;
  }
  if(exit_since&&(!fan_moving()||uint32_t(t-*exit_since)>=8000)&&uint32_t(t-*exit_since)>=1500)shorten(venta_b125::now()+500);
}
// Button in Home Assistant: same checks as on the web page, confirmed by the second press.
inline venta_b138::ReturnAsk return_ask;
inline const char *word_return(){
  if(alone())return "Not possible: updates have replaced the Venta Original Firmware";
  if(leaving||return_pending.load())return "Restarting with the Venta Original Firmware";
  if(return_ask.open(ms()))return "Please confirm: press again within 60 s. The device then restarts with the Venta Original Firmware. Web interface and entities of the Venta ESPHome Firmware go offline. The fan may start: device must be assembled and filled.";
  return can_return()&&return_ready()?"Possible. The first press only shows a notice":"Not possible right now. Switch the device off first";
}
inline void return_button(){
  if(return_ask.press(can_return()&&return_ready(),ms()))request_return("assembled-filled-stopped");
  ESP_LOGW("venta","Return to Venta Original Firmware: %s",word_return());
}
// Interface of the manufacturer firmware for ha-venta: same guarded command path as the web page.
inline venta_api_b138::State api_now(){
  using M=integrated_b107::Mode;const auto &c=bridge().state().view.settings;const bool on=c.mode!=M::Off;
  const auto m=on?c.mode:c.standby_mode;
  return {on,m==M::Automatic?venta_api_b138::Mode::Automatic:m==M::Sleep?venta_api_b138::Mode::Sleep:venta_api_b138::Mode::Manual,unsigned(c.stage),unsigned(c.target),unsigned(c.brightness)};
}
inline void api_publish(){
  std::string j;
  if(settled()){ // the interface describes this device family only
    const auto &v=bridge().state().view;using E=integrated_b107::Error;venta_api_b138::Info i;
    if(esp_read_mac(i.mac.data(),ESP_MAC_WIFI_STA)!=ESP_OK)return;
    i.version="ESPHome " ESPHOME_VERSION;i.temperature=bridge().state().temperature();i.humidity=bridge().state().humidity();
    i.operation=operation_blocks();i.service_blocks=unsigned(uint32_t(bridge().service_checkpoint()));i.service=v.service_due;
    i.water=v.water_latched;i.e1=v.error==E::Enclosure;i.e2=v.error==E::Motor;i.e3=v.error==E::NetworkSetup;
    j=venta_api_b138::render(api_now(),i);
  }
  std::lock_guard<std::mutex> l(web_mutex);api_state=std::move(j);
}
inline bool api_apply(const venta_api_b138::Request &r){
  using M=integrated_b107::Mode;auto &b=bridge();const auto t=ms();const auto old=api_now(),n=venta_api_b138::wanted(old,r);
  if(!n.on){
    if(old.on)cancel_request();
    if(n.mode==old.mode&&n.stage==old.stage&&n.target==old.target&&n.brightness==old.brightness)return true;
    return command([&](){return b.restore_standby(n.stage,n.target,M(unsigned(n.mode)),n.brightness,b.state().view.auto_dim,t);});
  }
  return command([&](){
    bool ok=true;
    if(!old.on||n.mode!=old.mode)ok=b.mode(entity_b108::mode_name(M(unsigned(n.mode))),t);
    if(ok&&unsigned(b.state().view.settings.stage)!=n.stage)ok=b.manual_stage(float(n.stage),t);
    if(ok&&n.target!=old.target)ok=b.target(float(n.target),t);
    if(ok&&n.brightness!=old.brightness)ok=b.sleep_brightness(float(n.brightness),t);
    return ok;
  });
}
inline void web_publish(){
  api_publish();
  const auto& st=bridge().state();const auto& v=st.view;const auto model=model_b111::gate().state();
  auto number=[](float f,int digits=1){if(!std::isfinite(f))return std::string("null");char b[20];std::snprintf(b,sizeof(b),"%.*f",digits,double(f));return std::string(b);};
  auto flag=[](bool b){return b?"true":"false";};
  auto text=[](const char *k,const std::string &t){return std::string(",\"")+k+"\":\""+t+"\"";};
  auto num=[](const char *k,unsigned long n){return std::string(",\"")+k+"\":"+std::to_string(n);};
  auto yes=[&](const char *k,bool b){return std::string(",\"")+k+"\":"+flag(b);};
  std::string j="\"temperature\":"+number(st.temperature())+",\"humidity\":"+number(st.humidity())+
    ",\"service_days\":"+number(st.service_days(),3)+",\"observed_stage\":"+number(st.observed_stage(),0)+",\"preview_stage\":"+number(st.hypothetical_stage(),0)+
    text("mode",entity_b108::mode_name(v.settings.mode))+num("stage",v.settings.stage)+num("target",v.settings.target)+num("brightness",v.settings.brightness)+
    yes("dim",v.auto_dim)+num("sleep_display",v.sleep_display?unsigned(*v.sleep_display):1u)+yes("restart",v.auto_restart)+yes("running_black",v.running_black)+yes("resume",resume_wish.load())+text("kept",word_kept())+num("overwrite",overwrite_state.load())+num("restart_every",v.restart_minutes)+yes("service_due",v.service_due)+yes("water",v.water_latched)+
    text("error",word_error(v))+text("network",word_network(v.network))+yes("climate_ok",v.climate.has_value())+
    text("fan",word_fan())+yes("pwm",venta_b137::backlight.active())+text("refill",word_water())+
    text("model",word_model(model))+text("last",word_result(st.result))+yes("visible",!v.display.dark)+text("payload",st.payload_hex())+text("lit",lit.any())+text("steady",lit.all())+text("known",client_b136::escape(known_network))+yes("hotspot_manual",wifi_b135::control().active())+link_json()+
    text("panel",panel_session.state()==PanelState::Active?"Active":"Not active")+text("trial","B138")+text("token",settings_b136::export_token(bridge()))+
    num("operation_hours",(unsigned long)(operation_blocks()/6))+num("return_minutes",(unsigned long)(remaining()/60000))+yes("can_return",can_return())+yes("alone",alone())+yes("hotspot",hotspot_on.load())+
    text("identity",is_unknown()?"unknown":"known")+yes("risk",risk.load())+yes("confirm_model",model==model_b111::State::AwaitingLabel)+
    yes("wifi_choice",!wifi_chosen.load())+address_json()+text("ha_key",word_key())+num("stay",(unsigned long)stay_wish.load())+text("stay_state",word_stay())+yes("gave_up",chosen.gave_up&&!alone())+yes("can_restart",lasting.on())+",\"timer\":"+number(off_timer.hours())+num("timer_left",off_timer.left_minutes(ms()))+num("auto_limit",v.auto_limit)+num("keys_locked",key_lock)+",\"fix_humidity\":"+std::to_string(correction.humidity)+",\"fix_temperature\":"+number(float(correction.temperature)*0.5f)+num("log_level",esphome::logger::global_logger->get_log_level())+
    yes("joining",wifi_setup_b115::setup().busy())+yes("join_failed",join_result.load()==2);
  std::lock_guard<std::mutex> l(web_mutex);web_state=std::move(j);
}
// Every change of these values becomes one line in the log.
inline const char *word_lock(){return key_lock==2?"No key works":key_lock==1?"Only Power works":"Free";}
inline void log_tick(){
  static constexpr const char *tag="venta";
  static std::array<std::string,40> last;size_t at=0; // room for more lines; one slot each
  auto note=[&](const char *name,std::string value){if(at>=last.size())return;auto &l=last[at++];if(l==value)return;l=value;ESP_LOGI(tag,"%s: %s",name,value.c_str());};
  auto alarm=[&](const char *name,std::string value,const char *fine){
    if(at>=last.size())return;
    auto &l=last[at++];if(l==value)return;
    if(value==fine){if(!l.empty())ESP_LOGI(tag,"%s: %s",name,value.c_str());}else ESP_LOGW(tag,"%s: %s",name,value.c_str());
    l=value;
  };
  const auto &v=bridge().state().view;using R=address_b138::Result;const auto r=address.result();
  note("Mode",entity_b108::mode_name(v.settings.mode));
  note("Fan speed set",std::to_string(v.settings.stage));
  note("Target humidity",std::to_string(v.settings.target)+" %");
  note("Fan",word_fan());
  alarm("Water",v.water_latched?"Refill needed":"No warning","No warning");
  alarm("Message",word_error(v),"None");
  note("Network",word_network(v.network));
  note("Address",link.valid?client_b136::dotted(link.ip)+(address.on_trial()?" (on trial)":address.phase()==address_b138::Phase::Fixed?" (fixed)":""):"none");
  alarm("Fixed address",r==R::Taken?client_b136::dotted(wifi_b136::rival.ip)+" already used by another device ("+client_b136::mac_text(wifi_b136::rival.mac)+")":r==R::WrongNet?"does not fit this network":r==R::NoAnswer?"not confirmed, previous address in use":"No problem","No problem");
  note("Model",word_model(model_b111::gate().state()));
  note("Highest speed in Automatic",std::to_string(v.auto_limit));
  note("Switch-off timer",off_timer.hours()>0?std::to_string(int(off_timer.hours()*60+0.5f))+" min":"Off");
  note("Keys",word_lock());
  note("Correction",[]{char b[32];std::snprintf(b,sizeof(b),"%d %%, %.1f C",int(correction.humidity),double(correction.temperature)*0.5);return std::string(b);}());
  alarm("Settings",keeper.failed()?"could not be saved":"Saved","Saved");
  note("Running time",word_stay());
  // Every setting, so that a change can be followed in the log.
  auto on=[](bool b){return b?"On":"Off";};
  note("Display in sleep mode",!v.sleep_display||unsigned(*v.sleep_display)==1?"Dimmed":unsigned(*v.sleep_display)==0?"Bright":"Black");
  note("Display brightness when dimmed",std::to_string(v.settings.brightness));
  note("Display black while running",on(v.running_black));
  note("Display black when switched off",on(v.auto_dim));
  note("Continue after refilling",v.auto_restart?"On, every "+std::to_string(v.restart_minutes)+" min":"Off");
  note("Continue after power failure",on(resume_wish.load()));
  // Debug: what the device does by itself.
  const auto &st=bridge().state();
  auto detail=[&](const char *name,std::string value){if(at>=last.size())return;auto &l=last[at++];if(l==value)return;l=value;ESP_LOGD(tag,"%s: %s",name,value.c_str());};
  detail("Last command",word_result(st.result));
  detail("Measured fan speed",std::isfinite(st.observed_stage())?std::to_string(int(st.observed_stage())):"unknown");
  detail("Water check",word_water());
  detail("Display right now",v.display.dark?"dark":"on");
  static uint32_t minute=0;
  if(uint32_t(ms()-minute)>=60000){minute=ms();
    if(v.climate)ESP_LOGD(tag,"Readings: %.1f %%, %.1f C",double(st.humidity()),double(st.temperature()));else ESP_LOGD(tag,"Readings: none");}
  note("Power button",power_phase==venta_b138::PowerHold::Phase::Fire?"held 10 s, back to the Venta Original Firmware":"No long press");
}
inline void climate_forward(){
  if(climate.valid(venta_b125::now()))bridge().climate(correction.celsius(climate.temperature/1000.0f),correction.rh(climate.humidity/1000.0f),ms());
}
inline bool timer_set(float hours){return off_timer.set(hours,bridge().state().view.settings.mode!=integrated_b107::Mode::Off,ms());}
inline bool fix_set(float humidity,float half_degrees){
  if(humidity!=std::floor(humidity)||half_degrees!=std::floor(half_degrees)||!comfort_b138::Correction::valid(int(humidity),int(half_degrees)))return false;
  correction={int8_t(humidity),int8_t(half_degrees)};climate_forward();return true;
}
inline void comfort_tick(){
  const auto &v=bridge().state().view;const auto t=ms();const bool on=v.settings.mode!=integrated_b107::Mode::Off;
  if(off_timer.tick(on,t))cancel_request();
  const auto stage=bridge().state().observed_stage();
  std::lock_guard<std::mutex> l(history_mutex);
  history.tick(v.climate?std::optional<float>(v.climate->humidity):std::nullopt,v.climate?std::optional<float>(v.climate->temperature):std::nullopt,std::isfinite(stage)?unsigned(stage):0,t);
}
inline std::string history_json(){
  std::lock_guard<std::mutex> l(history_mutex);std::string h,t,s;char b[12];
  for(uint32_t i=0;i<history.size();++i){
    const auto p=history.get(i);const char *c=i?",":"";
    if(p.known()){std::snprintf(b,sizeof(b),"%s%.1f",c,double(p.rh()));h+=b;std::snprintf(b,sizeof(b),"%s%.2f",c,double(p.celsius()));t+=b;}else{h+=c;h+="null";t+=c;t+="null";}
    s+=c;s+=char('0'+p.stage);
  }
  return "{\"step\":300,\"age\":"+std::to_string(history.age_ms(ms())/1000)+",\"h\":["+h+"],\"t\":["+t+"],\"s\":["+s+"]}";
}
inline const char *word_reset(){
  switch(esp_reset_reason()){
    case ESP_RST_POWERON:return "Power on";case ESP_RST_SW:return "Restart by software";case ESP_RST_PANIC:return "Crash";
    case ESP_RST_INT_WDT:case ESP_RST_TASK_WDT:case ESP_RST_WDT:return "Watchdog";case ESP_RST_BROWNOUT:return "Low voltage";default:return "Unknown";
  }
}
inline void web_execute(){
  Web kind;float x;
  venta_api_b138::Request api;
  {std::lock_guard<std::mutex> l(web_mutex);kind=web_kind;x=web_value;api=api_request;web_kind=Web::None;}
  if(kind==Web::None)return;
  if(kind==Web::LogLevel){if(x==1||x==2||x==3||x==5)esphome::logger::global_logger->set_log_level(uint8_t(x));web_publish();web_done.fetch_add(1);return;}
  if(kind==Web::KeepAddress){address.confirm();web_publish();web_done.fetch_add(1);return;}
  if(kind==Web::Api){api_apply(api);web_publish();web_done.fetch_add(1);return;}
  if(kind==Web::Mode&&x==0)cancel_request();
  else command([&](){
    auto& b=bridge();const auto t=ms();
    switch(kind){
      case Web::Mode:return x==1?b.mode("Manual",t):x==2?b.mode("Automatic",t):x==3?b.mode("Sleep",t):false;
      case Web::Stage:return b.manual_stage(x,t);
      case Web::Target:return b.target(x,t);
      case Web::Brightness:return b.sleep_brightness(x,t);
      case Web::Dim:return (x==0||x==1)&&b.auto_dim(x==1,t);
      case Web::Service:return b.service_reset(t);
      case Web::SleepDisplay:return b.sleep_display(x,t);
      case Web::Restart:return (x==0||x==1)&&b.auto_restart(x==1,t);
      case Web::RestartEvery:return b.restart_minutes(x,t);
      case Web::RunningBlack:return (x==0||x==1)&&b.running_black(x==1,t);
      case Web::Timer:return timer_set(x);
      case Web::AutoLimit:return b.auto_limit(x,t);
      case Web::Lock:if(x!=0&&x!=1&&x!=2)return false;key_lock=uint8_t(x);return true;
      case Web::FixHumidity:return fix_set(x,correction.temperature);
      case Web::FixTemperature:return fix_set(correction.humidity,x*2);
      case Web::Resume:if(x!=0&&x!=1)return false;resume_wish.store(x==1);return true;
      case Web::Press:{ // same path as a real touch, including "first touch only wakes"
        const auto v=unsigned(x);b.panel_begin(t);
        return b.panel_end(uint8_t(v>>1),v&1?protocol::Gesture::Long:protocol::Gesture::Short,t);}
      default:return false;
    }
  });
  web_publish();web_done.fetch_add(1);
}
// ESPHome sets its own name when the radio starts; the search for the network afterwards takes far
// longer than one tick, so the router is asked for an address under the familiar name.
inline void network_name_tick(){
  auto *n=esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");const char *h=nullptr;
  if(n&&esp_netif_get_hostname(n,&h)==ESP_OK&&h&&std::strcmp(h,venta_api_b138::network_name)!=0)esp_netif_set_hostname(n,venta_api_b138::network_name);
}
inline void tick(esphome::wifi::WiFiComponent* wifi){
  if(!initialized)return;
  network_name_tick();
  storage_slice();
  observe_raw();
  const bool qualified=venta_b127::cached_qualified()&&venta_b127::capture.trace.active;
  // An unknown model has no sensor access before the own-risk decision; asking would lock the probe for good.
  if(!is_unknown()||risk.load()){climate.tick(bus,qualified,operating());
    static uint64_t stopped=0;const auto t=venta_b125::now();
    if(climate.step!=venta_b128::Step::Stopped)stopped=0;else if(!stopped)stopped=t;else if(t-stopped>=10000&&climate.retry(t))stopped=0;}
  if(climate.valid(venta_b125::now())&&climate.pairs!=climate_count){
    climate_count=climate.pairs;climate_forward();
  }else if(!climate.valid(venta_b125::now())&&climate_count){
    climate_count=0;bridge().climate(entity_b108::unknown(),entity_b108::unknown(),ms());
  }
  bridge().refresh(ms());
  lit.add(bridge().state().view.display.payload,ms());
  web_execute();
  settings_tick();
  comfort_tick();
  key_tick();
  stay_tick(hardware_allowed()&&climate.valid(venta_b125::now())&&panel_session.state()==PanelState::Active&&qualified&&!keeper.failed()&&(wifi->is_connected()||wifi->is_ap_active()));
  power_tick();
  fan_tick();
  static uint32_t web_at=0;
  if(uint32_t(ms()-web_at)>=500){web_at=ms();log_tick();web_publish();}
  static wifi_b136::Port radio(wifi);
  own_risk_tick();
  static uint32_t clients_at=0;
  if(uint32_t(ms()-clients_at)>=1000){clients_at=ms();auto c=radio.clients(ms());link=radio.link();known_network=radio.known_network();std::lock_guard<std::mutex> l(web_mutex);clients.swap(c);}
  address_tick(wifi);
  hotspot_on.store(radio.ap_active());hotspot_client.store(radio.ap_client());
  captive_dns_b135::server().tick(radio.ap_active());
  {std::string changed;if(web_access_b135::access().take_changed(changed)){radio.ap_password(changed.c_str());chosen.access=changed==web_access_b135::default_password?std::string():changed;wipe_string(changed);}}
  const auto model=model_b111::gate().state();
  const auto rem=remaining();
  const bool unk=is_unknown();
  const bool usable=standby()&&rem>15000,running=operating()&&rem>15000;
  return_fresh.publish((unk?can_return():usable&&off_pattern.stable(ms()))&&operating_off()&&!wifi_setup_b115::setup().busy(),ms());
  const auto& view=bridge().state().view;
  const bool no_fault=!view.water_latched&&!view.other_fault&&view.error==integrated_b107::Error::None;
  // Setup is radio-only; retain physical standby, reference, storage and return guards.
  // Unknown models: radio and read-only copies only, no hardware evidence available.
  const bool can_setup=unk?!return_pending.load()&&!wifi_setup_b115::setup().busy()&&(wifi->is_connected()||wifi->is_ap_active()):usable&&no_fault&&!return_pending.load()&&
    !wifi_setup_b115::setup().busy()&&(model_b111::reference_verified(model)||risk.load())&&
    model!=model_b111::State::Pending&&backup_gate.ready(ms(),true,uint32_t(rem),wifi->is_connected()||wifi->is_ap_active());
  setup_fresh.publish(can_setup,ms());
  backup_fresh.publish(wifi_b135::backup_permitted(can_setup,operating_off()),ms());
  venta_backup::MutationGate::Lease locked(lease_gate());
  if(!locked())return; // do not mutate panel/model/radio while backup reads
  if(return_pending.load()){
    backup_fresh.publish(false,ms());
    if(!returning){
      if((unk?can_return():usable&&off_pattern.stable(ms()))&&operating_off()&&!wifi_setup_b115::setup().busy()){
        returning=true;bridge().off(ms());
        shorten(venta_b125::now()+750);
      }else return_pending.store(false);
    }
    return;
  }
  if(model==model_b111::State::Pending){
    backup_fresh.publish(false,ms());
    if(usable)model_b111::gate().apply_pending(bridge(),model_evidence(),ms());
    return;
  }
  if(model_b111::operable(model)&&running&&climate.pairs){
    if(!bus.panel_attempted){irq_ready=irq_b110::capture().begin();if(irq_ready)bus.init_panel();else bus.panel_attempted=true;}
  }
  const bool panel_allowed=running&&model_b111::operable(model)&&irq_ready&&bus.panel;
  if(panel_allowed)light_tick();
  // A failed transfer restarts the touch check after two calm seconds instead of ending it.
  static uint32_t panel_fault=0;
  if(panel_session.state()!=PanelState::Fault||!panel_allowed)panel_fault=ms();
  else if(uint32_t(ms()-panel_fault)>=2000){auto n=venta_b138_panel::PanelSession{};n.gaps=panel_session.gaps;n.frames=panel_session.frames;n.events=panel_session.events;panel_session=n;++panel_restarts;}
  // Do not decode during credential trial, but keep the link state. A skipped
  // window will discard the pending gesture and require quiet requalification.
  if(!wifi_setup_b115::setup().busy())
    {comfort_b138::Keys keys(bridge(),comfort_b138::Lock(key_lock),uint8_t(0x17));
    panel_session.tick(keys,bus,panel_allowed,irq_b110::capture().snapshot(),ms());}
  const bool setup_allowed=unk||wifi_b135::setup_permitted(running,true,model_b111::reference_verified(model)||risk.load()); // radio only
  wifi_setup_b115::setup().tick(radio,setup_allowed,ms());
  // These states last for one pass only.
  {const auto s=wifi_setup_b115::setup().state();using S=wifi_setup_b115::State;
   if(s==S::Connected){join_result.store(1);if(chosen.ssid!=wifi->get_sta().get_ssid().c_str())address.other_network();wifi_keep(wifi);}else if(s==S::RolledBack||s==S::Failed)join_result.store(2);}
  wifi_auto_tick(wifi,radio);
  if(!wifi_setup_b115::setup().busy())
    wifi_b135::control().tick(radio,setup_allowed&&(unk||(panel_allowed&&panel_session.state()!=PanelState::Fault)),
      panel_session.state()==PanelState::Active&&panel_allowed,
      bridge().take_wifi_gesture(ms()),ms());
  if(!operating_off()||(!wifi->is_connected()&&!wifi->is_ap_active())||wifi_setup_b115::setup().busy())backup_fresh.publish(false,ms());
}
inline std::string status(){
  return "B138,boot="+std::to_string(unsigned(boot))+",risk="+std::to_string(risk.load())+",wifi_import="+std::to_string(unsigned(wifi_import_b136::last()))+",panel="+std::to_string(unsigned(panel_session.state()))+
    ",irq="+std::to_string(irq_ready)+",panel_bus="+std::to_string(bus.panel!=nullptr)+
    ",frames="+std::to_string(panel_session.frames)+",events="+std::to_string(panel_session.events)+
    ",gaps="+std::to_string(panel_session.gaps)+",backup="+std::to_string(backup_ready())+
    ",return_remaining_ms="+std::to_string(remaining())+",stay="+word_stay()+",staying="+std::to_string(venta_b138::staying)+",crashes="+std::to_string(crash_count.get())+
    ",storage="+std::to_string(unsigned(venta_b125::monitor.status()))+
    ",wifi_result="+std::to_string(unsigned(wifi_b135::control().result()))+
    ",wifi_end="+std::to_string(unsigned(wifi_b135::control().end()))+
    ",wifi_ap="+std::to_string(wifi_b135::control().active())+
    ",wifi_last_ap_end="+std::to_string(unsigned(wifi_b135::control().last_ap_end()))+
    ",wifi_short="+std::to_string(wifi_b135::control().shorts())+
    ",wifi_long="+std::to_string(wifi_b135::control().longs())+
    ",wifi_ap_requests="+std::to_string(wifi_b135::control().ap_requests())+
    ",wifi_client="+std::to_string(hotspot_client.load())+
    ",dns="+std::to_string(captive_dns_b135::server().answered())+
    ",wifi_ap_seen="+std::to_string(wifi_b135::control().ap_seen_count())+
    ",panel_restarts="+std::to_string(panel_restarts)+",fan="+word_fan()+",fan_problem="+std::to_string(unsigned(venta_b137::shared.get().problem))+",fan_want="+std::to_string(venta_b137::shared.want.load())+",mask="+std::to_string(venta_b137::shared.get().mask)+",pwm="+std::to_string(venta_b137::backlight.active())+",kept="+word_kept()+",power_hold="+std::to_string(unsigned(power_phase))+",exit="+std::to_string(exit_since.has_value())+",reset="+std::to_string(int(esp_reset_reason()));
}
inline std::mutex diagnostic_mutex;
inline std::string diagnostic_snapshot;
inline void update_diagnostics(){
  std::string snapshot=status()+"\n"+venta_b125::status()+"\n"+venta_b127::snapshot()+"\n"+climate.status(venta_b125::now())+"\n"+venta_b137::shared.text();
  std::lock_guard<std::mutex> l(diagnostic_mutex);diagnostic_snapshot=std::move(snapshot);
}
// What answered on the shared bus; without permission nothing is asked at all.
struct Seen {bool touched=false,display=false,climate=false;std::string id;};
inline Seen parts_seen(){
  Seen s;s.touched=hardware_allowed();s.display=bus.panel!=nullptr&&panel_session.frames>0;s.climate=climate.pairs>0;
  char b[24];std::snprintf(b,sizeof(b),"id 0x%04x",unsigned(climate.id));s.id=b;return s;
}
inline std::string diagnostics(){
  std::lock_guard<std::mutex> l(diagnostic_mutex);return diagnostic_snapshot;
}

}
