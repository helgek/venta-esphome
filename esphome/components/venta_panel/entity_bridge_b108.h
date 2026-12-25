#pragma once
#include "integrated_runtime_b107.h"
#include <cmath>
#include <limits>
#include <string>
#include <string_view>

// One shared HA/Web entity state and command boundary. No hardware commands,
// GPIO, persistence, network configuration or model authorization from clients.
namespace esphome::venta_panel::entity_b108 {
using namespace integrated_b107;
enum class Result:uint8_t {None,Accepted,Invalid,ModelUnconfirmed,Inhibited};
constexpr const char *mode_name(Mode mode){
  switch(mode){case Mode::Manual:return "Manual";case Mode::Automatic:return "Automatic";case Mode::Sleep:return "Sleep";default:return "Off";}
}
constexpr const char *model_name(Model model){
  switch(model){case Model::Unsupported:return "Unsupported";case Model::AwaitingConfirmation:return "Awaiting confirmation";case Model::Confirmed:return "Confirmed (not motor authorization)";default:return "Not identified";}
}
constexpr const char *error_name(Error error){
  switch(error){case Error::Enclosure:return "E1";case Error::Motor:return "E2";case Error::NetworkSetup:return "E3";default:return "No qualified error";}
}
constexpr const char *network_name(network_display::State n){
  using N=network_display::State;
  switch(n){case N::Disabled:return "Disabled";case N::Connecting:return "Connecting";case N::Local:return "Connected";case N::Subscribed:return "Connected; API state subscriber";case N::Hotspot:return "Hotspot";case N::HotspotClient:return "Hotspot; device joined";case N::Contradictory:return "Inconsistent";default:return "Unknown";}
}
constexpr const char *refill_name(refill_b102::State s,bool water){
  using R=refill_b102::State;
  if(water)return s==R::ReadyManual?"Qualified; acknowledgement required":"WATER latched; awaiting positive qualification";
  return s==R::Cleared?"Latch cleared (not motor authorization)":"No qualified WATER latch; readiness unknown";
}
constexpr const char *result_name(Result r){
  switch(r){case Result::Accepted:return "Accepted";case Result::Invalid:return "Rejected: invalid value";case Result::ModelUnconfirmed:return "Rejected: model not confirmed";case Result::Inhibited:return "Rejected: operating request inhibited";default:return "No remote command";}
}
inline float unknown(){return std::numeric_limits<float>::quiet_NaN();}
inline float stage_value(std::optional<Stage> stage){return stage?float(*stage):unknown();}
struct Snapshot {
  View view{};
  Result result=Result::None;
  float temperature()const{return view.climate?view.climate->temperature:unknown();}
  float humidity()const{return view.climate?view.climate->humidity:unknown();}
  float observed_stage()const{return stage_value(view.indicated);}
  float hypothetical_stage()const{return stage_value(view.hypothetical);}
  float service_days()const{return float(view.service_remaining_ms)/86400000.0f;}
  const char *refill_status()const{return refill_name(view.refill_state,view.water_latched);}
  const char *error_status()const{return view.other_fault&&view.error==Error::None?"Other qualified fault":error_name(view.error);}
  std::string payload_hex()const{
    constexpr char h[]="0123456789ABCDEF";std::string str;str.reserve(10);
    for(auto byte:view.display.payload){str+=h[byte>>4];str+=h[byte&15];}return str;
  }
};
class Bridge {
 public:
  Bridge(){refresh(0);}
  static constexpr bool actuator_enabled(){return Runtime::actuator_enabled();}
  const Snapshot &state()const{return published_;}
  void refresh(uint32_t now){published_.view=runtime_.view(now);}
  // Only trusted internal acquisition/commissioning code may supply these.
  // The B108 YAML has no model or hardware observation producer.
  void model(Model m,uint32_t now){runtime_.model(m,now);refresh(now);}
  void observation(const Observation&o,uint32_t now){runtime_.observe(o,now);refresh(now);}
  void climate_temperature(float t,uint32_t now){runtime_.temperature(t,now);}
  void climate_humidity(float rh,uint32_t now){runtime_.humidity(rh,now);refresh(now);}
  void climate(float t,float rh,uint32_t now){climate_temperature(t,now);climate_humidity(rh,now);}
  void network(bool enabled,bool station,bool subscriber,bool ap,uint32_t now,bool client=false,bool joining=false){runtime_.network(enabled,station,subscriber,ap,now,client,joining);refresh(now);}
  void panel_begin(uint32_t now){runtime_.touch_begin(now);refresh(now);}
  void panel_cancel(uint32_t now){runtime_.cancel_panel_gesture(now);refresh(now);}
  std::optional<protocol::Gesture> take_wifi_gesture(uint32_t now){return runtime_.take_wifi_gesture(now);}
  bool panel_end(uint8_t key,protocol::Gesture gesture,uint32_t now){bool accepted=runtime_.touch_end(key,gesture,now);refresh(now);return accepted;}
  bool restore_standby(unsigned stage,unsigned target,Mode remembered,unsigned brightness,bool dim,uint32_t now){
    bool ok=runtime_.restore_standby(stage,target,remembered,brightness,dim,now);
    if(!ok)return reject(Result::Inhibited,now);
    published_.result=Result::Accepted;refresh(now);return true;
  }
  bool mode(std::string_view mode,uint32_t now){
    if(mode=="Off")return apply(Command::Off,0,now);
    if(mode=="Manual")return apply(Command::Manual,0,now);
    if(mode=="Automatic")return apply(Command::Automatic,0,now);
    if(mode=="Sleep")return apply(Command::Sleep,0,now);
    return reject(Result::Invalid,now);
  }
  bool target(float x,uint32_t now){return integer(Command::Target,x,30,70,1,now);}
  bool manual_stage(float x,uint32_t now){return integer(Command::Stage,x,1,3,1,now);}
  bool sleep_brightness(float x,uint32_t now){return integer(Command::SleepBrightness,x,0,10,1,now);}
  bool auto_dim(bool x,uint32_t now){return apply(Command::AutoDim,unsigned(x),now);}
  bool sleep_display(float x,uint32_t now){return integer(Command::SleepDisplay,x,0,2,1,now);}
  bool running_black(bool x,uint32_t now){return apply(Command::RunningBlack,unsigned(x),now);}
  bool auto_limit(float x,uint32_t now){return integer(Command::AutoLimit,x,1,3,1,now);}
  bool auto_restart(bool x,uint32_t now){return apply(Command::AutoRestart,unsigned(x),now);}
  bool restart_minutes(float x,uint32_t now){return integer(Command::RestartMinutes,x,1,60,1,now);}
  void connected_symbol_steady(bool on){runtime_.connected_symbol_steady(on);}
  void init_sleep_display(SleepDisplay d,uint32_t now){runtime_.init_sleep_display(d,now);refresh(now);}
  bool service_reset(uint32_t now){return apply(Command::ServiceReset,0,now);}
  uint64_t service_checkpoint()const{return runtime_.service_checkpoint();}
  bool restore_service(uint64_t v,uint32_t now){const bool ok=runtime_.restore_service(v,now);refresh(now);return ok;}
  void retry_allowed(bool ok,uint32_t now=0){runtime_.retry_allowed(ok,now);}
  bool take_retry(){return runtime_.take_retry();}
  bool refill_tick(bool still,bool failed,bool refilled,bool turning,uint32_t now){return runtime_.refill_tick(still,failed,refilled,turning,now);}
  bool trying()const{return runtime_.trying();}
  unsigned demand_stage(uint32_t now){return runtime_.demand_stage(now);}
  bool off(uint32_t now){return apply(Command::Off,0,now);}
 private:
  bool reject(Result r,uint32_t now){published_.result=r;refresh(now);return false;}
  bool integer(Command c,float x,unsigned low,unsigned high,unsigned step,uint32_t now){
    // Validate before unsigned conversion: NaN, infinity, fractional and
    // out-of-range client inputs cannot overflow or silently round.
    if(!std::isfinite(x)||x<float(low)||x>float(high)||std::floor(x)!=x)return reject(Result::Invalid,now);
    auto n=unsigned(x);if((n-low)%step)return reject(Result::Invalid,now);
    return apply(c,n,now);
  }
  bool apply(Command c,unsigned n,uint32_t now){
    if(runtime_.command(c,n,now)){published_.result=Result::Accepted;refresh(now);return true;}
    return reject(published_.view.model!=Model::Confirmed?Result::ModelUnconfirmed:Result::Inhibited,now);
  }
  Runtime runtime_;
  Snapshot published_;
};
// Single lazy RAM object: custom includes are visible at lambda bodies,
// without asking ESPHome codegen to declare a custom global type.
inline Bridge &shared(){static Bridge bridge;return bridge;}
} // namespace
