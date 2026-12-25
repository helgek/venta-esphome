#pragma once
#include "touch_model.h"
#include "panel_live_renderer.h"
#include "night_display.h"
#include "sensor_pair.h"
#include "humidity_model.h"
#include "network_display.h"
#include "service_timer.h"
#include "refill_coordinator_b102.h"
#include <algorithm>

// Common, pure application state for future native API/web/panel bindings.
// Outputs are presentation and hypothetical policy recommendations. This class
// has no actuator, transport, flash, network configuration or boot authority.
namespace esphome::venta_panel::integrated_b107 {
using Mode=touch_model::Mode;
using Stage=fan_model::Stage;
using Error=venta_display::Error;
using Evidence=refill_b102::Evidence;
enum class Model:uint8_t {Unknown,Unsupported,AwaitingConfirmation,Confirmed};
enum class Command:uint8_t {Off,Manual,Automatic,Sleep,Target,Stage,SleepBrightness,AutoDim,ServiceReset,SleepDisplay,AutoRestart,RestartMinutes,RunningBlack,AutoLimit};
// B136 owner choice for Sleep: as bright as usual, dimmed, or completely black after 3 s.
enum class SleepDisplay:uint8_t {Bright,Dimmed,Black};
struct Observation {
  refill_b102::Observation refill;
  bool qualified_water_event=false;
  Error qualified_error=Error::None; // qualified externally, never synthesize E2/E3 from raw pins
};
struct View {
  touch_model::State settings;
  Model model;
  bool water_latched,auto_dim,other_fault;
  Error error;
  std::optional<sensor_pair::Sample> climate;
  std::optional<Stage> indicated,hypothetical;
  refill_b102::State refill_state;
  network_display::State network;
  bool service_due;
  uint64_t service_remaining_ms;
  live_display::Plan display;
  std::optional<SleepDisplay> sleep_display{};
  bool auto_restart=false;unsigned restart_minutes=5;bool running_black=false;unsigned auto_limit=3;
};
class Runtime {
 public:
  static constexpr bool actuator_enabled(){return false;}
  void model(Model next,uint32_t now){
    if(model_==next)return;
    model_=next; wifi_gesture_.reset(); force_off(); refill_.cancel_auto(); cancel_touch(now); sync_context(now);
  }
  // All remote sources pass through one command boundary. OFF is always
  // accepted, even when the model, climate or water observations are unknown.
  bool command(Command c,unsigned value,uint32_t now){
    if(c==Command::Off){wifi_gesture_.reset();force_off();refill_.request_off();cancel_touch(now);sync_context(now);return true;}
    if(model_!=Model::Confirmed)return false;
    if((c==Command::Manual||c==Command::Automatic||c==Command::Sleep)&&(water_||error_!=Error::None))clear_by_person(now);
    auto next=state_;
    switch(c){
      case Command::Manual:case Command::Automatic:case Command::Sleep:
        if(water_||error_!=Error::None||other_fault_)return false;
        next.mode=c==Command::Manual?Mode::Manual:c==Command::Automatic?Mode::Automatic:Mode::Sleep;
        if(next.mode==Mode::Sleep&&state_.mode!=Mode::Sleep)next.stage=1;
        next.edit=touch_model::Edit::None;next.draft=0;break;
      case Command::Target:if(value<30||value>70)return false;next.target=value;next.edit=touch_model::Edit::None;next.draft=0;break;
      case Command::Stage:if(value<1||value>3)return false;next.stage=value;next.edit=touch_model::Edit::None;next.draft=0;break;
      case Command::SleepBrightness:if(value>10)return false;next.brightness=value;next.edit=touch_model::Edit::None;next.draft=0;break;
      case Command::AutoDim:if(value>1)return false;cancel_touch(now);night_.set_enabled(value!=0,now);wake_visible_=false;sync_context(now);return true;
      case Command::SleepDisplay:if(value>2)return false;cancel_touch(now);sleep_display_=SleepDisplay(value);night_.set_sleep_blackout(value==2,now);wake_visible_=false;sync_context(now);return true;
      case Command::RunningBlack:if(value>1)return false;cancel_touch(now);night_.set_running_blackout(value!=0,now);wake_visible_=false;sync_context(now);return true;
      case Command::AutoRestart:if(value>1)return false;restart_on_=value!=0;return true;
      case Command::RestartMinutes:if(value<1||value>60)return false;restart_minutes_=value;return true;
      case Command::AutoLimit:if(value<1||value>3)return false;auto_limit_=value;return true;
      case Command::ServiceReset:advance_service(now);service_.acknowledge_cleaning();state_.service_due=false;cancel_touch(now);return true;
      default:return false;
    }
    if(water_&&(next.stage!=state_.stage||next.target!=state_.target))refill_.cancel_auto();
    cancel_touch(now);apply(next,now);return true;
  }
  // B136 start value; before this call Sleep follows the common dimming switch.
  // B137 owner choices: steady symbol for any home connection, visible display in hotspot mode.
  void connected_symbol_steady(bool on){steady_=on;}
  void init_sleep_display(SleepDisplay d,uint32_t now){sleep_display_=d;night_.set_sleep_blackout(d==SleepDisplay::Black,now);}
  // Atomic standby preference restore; never applies a live mode or permit.
  bool restore_standby(unsigned stage,unsigned target,Mode remembered,unsigned brightness,bool auto_dim,uint32_t now){
    if(model_!=Model::Confirmed||state_.mode!=Mode::Off||water_||other_fault_||error_!=Error::None||
       stage<1||stage>3||target<30||target>70||brightness>10||
       (remembered!=Mode::Manual&&remembered!=Mode::Automatic&&remembered!=Mode::Sleep))return false;
    force_off();refill_.cancel_auto();cancel_panel_gesture(now);
    state_.stage=stage;state_.target=target;state_.standby_mode=remembered;state_.brightness=brightness;
    night_.set_enabled(auto_dim,now);wake_visible_=false;sync_context(now);
    return true;
  }
  void temperature(float t,uint32_t now){sensor_.temperature(t,now);}
  void humidity(float rh,uint32_t now){
    if(!sensor_.humidity(rh,now)){hypothetical_.reset();controller_.disable();configured_=false;return;}
    evaluate(now);
  }
  void network(bool enabled,bool station,bool subscriber,bool ap,uint32_t now,bool client=false,bool joining=false){network_.observe(enabled,station,subscriber,ap,now,client,joining);if(steady_)night_.hold_visible(ap,now);}
  // One paired observation stream; missing, contradictory or stale feedback
  // is never presented as a stopped motor. Positive refill evidence stays
  // entirely external; the current appliance has no qualified producer.
  void observe(const Observation &o,uint32_t now,bool acknowledge_refill=false){
    const auto &s=o.refill;
    const bool fresh=uint32_t(now-s.captured_ms)<=refill_b102::Coordinator::max_gap_ms;
    const bool new_sample=!last_generation_||s.generation>*last_generation_;
    if(!fresh||!s.paired_mask||*s.paired_mask>63||!new_sample){
      indicated_.reset();feedback_at_.reset();
      // A stale or duplicate sample cannot clear or resume.
      // The caller must report any qualified events with fresh observations.
      if(water_){auto invalid=s;invalid.other_guards_clear=false;refill_state_=refill_.observe(invalid,now).state;}
      return;
    }
    last_generation_=s.generation;feedback_at_=s.captured_ms;
    auto mask=*s.paired_mask;if(mask&1)turning_at_=s.captured_ms;else turning_at_.reset();
    indicated_=fan_model::decode({bool(mask&1),bool(mask&2),bool(mask&4),bool(mask&8),bool(mask&16),bool(mask&32),true}).stage;
    const auto before=error_;const bool other_before=other_fault_;
    error_=o.qualified_error;other_fault_=s.other_fault_latched;
    // Only when the fault appears: a standing message must not swallow every touch.
    if((error_!=Error::None&&error_!=before)||(other_fault_&&!other_before)){refill_.cancel_auto();force_off();cancel_touch(now);}
    if(o.qualified_water_event){
      refill_.latch_water(error_==Error::None&&!s.other_fault_latched,demand());water_=true;
      hypothetical_.reset();controller_.disable();configured_=false;cancel_touch(now);
    }
    if(water_){
      auto qualified=s;
      if(o.qualified_water_event||error_!=Error::None||model_!=Model::Confirmed)qualified.other_guards_clear=false;
      if(error_!=Error::None)qualified.other_fault_latched=true;
      auto result=refill_.observe(qualified,now,acknowledge_refill);
      refill_state_=result.state;
      if(result.clear_water_latch){
        water_=false;force_off();
        if(result.reevaluate&&model_==Model::Confirmed){
          auto d=*result.reevaluate;auto next=state_;next.stage=d.stage;next.target=d.target;
          next.mode=d.mode==refill_b102::Mode::Automatic?Mode::Automatic:d.sleep?Mode::Sleep:Mode::Manual;
          apply(next,now);
        }
      }
    }
    sync_context(now);
  }
  void touch_begin(uint32_t now){
    if(touch_held_)return;
    tick(now);touch_held_=true;const bool dark=!night_.visible();night_.touch_begin(now);
    if(dark)wake_visible_=true;
  }
  void cancel_panel_gesture(uint32_t now){
    wifi_gesture_.reset();
    if(touch_held_){night_.cancel_touch(now);night_.touch_end(now);touch_held_=false;}
  }
  bool touch_end(uint8_t code,protocol::Gesture gesture,uint32_t now){
    if(!touch_held_)return false;
    touch_held_=false;const bool dispatch=night_.touch_end(now);
    if(!dispatch||model_!=Model::Confirmed)return false;
    auto id=protocol::decode_action(code,gesture);
    if(!id)return false;
    // While inhibited, the only operating request accepted from the panel
    // is explicit OFF; the first dark-screen gesture remains wake-only.
    // The keys accept the same as the web page: switch off always, switch on again after a
    // message (kept for a few seconds until the fan has come to rest), settings while waiting.
    if(*id==0&&(water_||error_!=Error::None||other_fault_)){
      if(state_.mode!=Mode::Off)return command(Command::Off,0,now);
      if(!clear_by_person(now)){if(other_fault_)return false;pending_on_=now;return true;}
    }
    if(*id==8||*id==9){
      if(state_.edit!=touch_model::Edit::None||wifi_gesture_)return false;
      wifi_gesture_=gesture;wifi_gesture_at_=now;return true;
    }
    auto r=touch_model::press(state_,code,gesture,false,hypothetical_?std::optional<unsigned>(unsigned(*hypothetical_)):std::nullopt);
    if(!r.accepted)return false;
    if(r.service_reset){advance_service(now);service_.acknowledge_cleaning();}
    apply(r.state,now);return true;
  }
  // Private hardware-consumer boundary: one local, already wake-filtered
  // gesture, never a remote entity command. Drop stale or newly inhibited work.
  std::optional<protocol::Gesture> take_wifi_gesture(uint32_t now){
    auto g=wifi_gesture_;wifi_gesture_.reset();
    if(model_!=Model::Confirmed||uint32_t(now-wifi_gesture_at_)>2000)return std::nullopt;
    return g;
  }
  // B137. Set with every observation: the fan stands still and all inputs are quiet.
  void retry_allowed(bool ok,uint32_t now=0){
    retry_allowed_=ok;
    if(!pending_on_)return;
    if(state_.mode!=Mode::Off||(!water_&&error_==Error::None)||uint32_t(now-*pending_on_)>10000){pending_on_.reset();return;}
    if(!ok)return;
    pending_on_.reset();const auto m=state_.standby_mode;
    command(m==Mode::Automatic?Command::Automatic:m==Mode::Sleep?Command::Sleep:Command::Manual,0,now);
  }
  bool take_retry(){const bool r=retry_taken_;retry_taken_=false;return r;}
  // Stage the fan should turn at now, 0 = stand still. Release, time limit and inputs are
  // checked elsewhere. A short gap in the sensor data keeps the last automatic stage.
  // Owner decision 2026-12-23: after WATER the fan tries again by itself. Standing still the
  // device cannot see water, and the fan board keeps its water fault until it is switched again, so a short run at stage 1 is the test, as the original does before
  // it latches WATER. The warning stays on until the fan has turned undisturbed for 5 s.
  // Optional and off by default: the original firmware does not do this (owner decision 2026-12-23).
  static constexpr uint32_t try_ok_ms=5000;
  bool trying()const{return trying_;}
  // still: stopped with quiet inputs; failed: the fan reported missing water; returns true to try now.
  bool refill_tick(bool still,bool failed,bool refilled,bool turning,uint32_t now){
    if(!water_||state_.mode==Mode::Off||error_!=Error::None||other_fault_||model_!=Model::Confirmed){water_since_.reset();trying_=false;return false;}
    if(!water_since_){water_since_=try_at_=now;trying_=false;}
    if(!restart_on_){trying_=false;try_at_=now;return false;}
    if(trying_){
      if(failed){trying_=false;try_at_=now;}
      else if(!turning)turning_since_.reset();
      else if(!turning_since_)turning_since_=now;
      else if(uint32_t(now-*turning_since_)>=try_ok_ms){water_=trying_=false;water_since_.reset();refill_.clear_by_person();refill_state_=refill_b102::State::Idle;sync_context(now);}
      return false;
    }
    if(!still||!failed||uint32_t(now-try_at_)<(refilled?3000:restart_minutes_*60000u))return false;
    trying_=true;turning_since_.reset();return true;
  }
  unsigned demand_stage(uint32_t now){return shown_stage_=demand(now);}
  unsigned demand(uint32_t now){
    if(trying_&&water_&&model_==Model::Confirmed&&state_.mode!=Mode::Off&&!other_fault_&&error_==Error::None){auto_at_.reset();return auto_stage_=1;}
    if(model_!=Model::Confirmed||state_.mode==Mode::Off||water_||other_fault_||error_!=Error::None){auto_at_.reset();return auto_stage_=0;}
    if(state_.mode!=Mode::Automatic){auto_at_.reset();return auto_stage_=state_.stage;}
    if(!auto_at_){auto_at_=auto_since_=now;} // starts with the stage wanted so far
    // The first decision needs three measurements; do not stop a turning fan before that.
    if(hypothetical_&&(*hypothetical_!=Stage::Off||uint32_t(now-auto_since_)>=15000)){auto_stage_=unsigned(*hypothetical_);auto_at_=now;}
    else if(uint32_t(now-*auto_at_)>=60000)auto_stage_=0;
    return std::min(auto_stage_,auto_limit_); // quiet Automatic: owner's highest stage
  }
  uint64_t service_checkpoint()const{return service_.checkpoint();}
  bool restore_service(uint64_t v,uint32_t now){advance_service(now);const bool ok=service_.restore(v);state_.service_due=service_.due();return ok;}
  void tick(uint32_t now){
    advance_service(now);network_.tick(now);
    if(sensor_.expire(now)){hypothetical_.reset();controller_.disable();configured_=false;}
    if(feedback_at_&&uint32_t(now-*feedback_at_)>refill_b102::Coordinator::max_gap_ms){indicated_.reset();feedback_at_.reset();}
    sync_context(now);night_.tick(now);if(!night_.visible())wake_visible_=false;
  }
  View view(uint32_t now){
    tick(now);venta_display::Input in;
    in.supply=night_.visible()||error_!=Error::None;
    in.power=state_.mode!=Mode::Off;in.automatic=state_.mode==Mode::Automatic;
    in.sleep=state_.mode==Mode::Sleep;in.auto_dim=in.sleep&&sleep_display_?*sleep_display_!=SleepDisplay::Bright:night_.enabled();in.touch_wake=wake_visible_;
    in.target_preview=target_preview_&&uint32_t(now-target_preview_at_)<live_display::kPreviewDurationMs;in.water_warning=water_;in.service_due=service_.due();in.error=error_;
    in.target=uint8_t(state_.edit==touch_model::Edit::Target?state_.draft:state_.target);
    in.sleep_brightness=uint8_t(state_.edit==touch_model::Edit::Brightness?state_.draft:state_.brightness);
    if(state_.edit==touch_model::Edit::Target)in.edit=venta_display::Edit::Target;
    if(state_.edit==touch_model::Edit::Brightness)in.edit=venta_display::Edit::Brightness;
    // The fan board only switches 1-2-3-1. While it passes other stages, show the chosen one.
    if(indicated_)in.observed_stage=uint8_t(*indicated_);
    if(shown_stage_&&turning_at_&&uint32_t(now-*turning_at_)<=500)in.observed_stage=uint8_t(shown_stage_);
    auto climate=sensor_.current(now);if(climate)in.humidity=uint8_t(climate->humidity);
    switch(network_.state()){
      case network_display::State::Disabled:in.wifi=venta_display::Wifi::Disabled;break;
      case network_display::State::Local:in.wifi=steady_?venta_display::Wifi::ControllerConnected:venta_display::Wifi::LocalConnected;break;
      case network_display::State::Subscribed:in.wifi=venta_display::Wifi::ControllerConnected;break;
      case network_display::State::Hotspot:in.wifi=venta_display::Wifi::Hotspot;break;
      // Same steady four segments as a completed connection.
      case network_display::State::HotspotClient:in.wifi=venta_display::Wifi::ControllerConnected;break;
      default:in.wifi=venta_display::Wifi::Disconnected;break;
    }
    auto plan=display_.update(in,now);
    // Unknown/contradictory observation is not a connecting indication.
    if(network_.state()==network_display::State::Unknown||network_.state()==network_display::State::Contradictory){plan.payload=network_display::overlay(plan.payload,0);plan.transactions=protocol::encode_frame(plan.payload);}
    return {state_,model_,water_,night_.enabled(),other_fault_,error_,climate,indicated_,hypothetical_,refill_state_,network_.state(),service_.due(),service_.remaining_ms(),plan,sleep_display_,restart_on_,restart_minutes_,night_.running_blackout(),auto_limit_};
  }
 private:
  bool clear_by_person(uint32_t now){
    if((!water_&&error_==Error::None)||other_fault_||!retry_allowed_)return false;
    water_=false;error_=Error::None;refill_.clear_by_person();refill_state_=refill_b102::State::Idle;
    force_off();retry_allowed_=false;retry_taken_=true;sync_context(now);return true;
  }
  void advance_service(uint32_t now){if(service_at_&&int32_t(now-*service_at_)<0)return; /* late caller, not 49 days */ if(service_at_)service_.advance(uint32_t(now-*service_at_));service_at_=now;state_.service_due=service_.due();}
  void cancel_touch(uint32_t now){night_.cancel_touch(now);}
  void sync_context(uint32_t now){
    const auto c=error_!=Error::None?night_display::Context::Fault:state_.mode==Mode::Off?night_display::Context::Standby:state_.mode==Mode::Sleep&&state_.edit==touch_model::Edit::None?night_display::Context::Sleep:state_.mode!=Mode::Sleep&&state_.edit==touch_model::Edit::None&&!water_?night_display::Context::Running:night_display::Context::Normal;
    if(c!=context_){context_=c;wake_visible_=false;night_.set_context(c,now);}
  }
  void force_off(){if(state_.mode!=Mode::Off)state_.standby_mode=state_.mode;state_.mode=Mode::Off;target_preview_=false;state_.edit=touch_model::Edit::None;state_.draft=0;controller_.disable();configured_=false;hypothetical_.reset();}
  refill_b102::Demand demand() const {return {state_.mode==Mode::Off?refill_b102::Mode::Off:state_.mode==Mode::Automatic?refill_b102::Mode::Automatic:refill_b102::Mode::Manual,state_.stage,state_.target,state_.mode==Mode::Sleep};}
  void apply(touch_model::State next,uint32_t now){
    if(next.mode!=state_.mode || (next.stage!=state_.stage && next.mode!=Mode::Automatic)){
      configured_=false;controller_.disable();hypothetical_.reset();
    } else if(next.target!=state_.target){
      if(configured_)controller_.set_target(next.target);
      hypothetical_.reset();
    }
    if(next.mode!=state_.mode){target_preview_=next.mode==Mode::Automatic;target_preview_at_=now;}
    if(next.edit!=touch_model::Edit::None)target_preview_=false;
    state_=next;sync_context(now);
    // Settings changes do not count as a new humidity measurement.
  }
  void evaluate(uint32_t now){
    auto c=sensor_.current(now);
    if(!c||state_.mode==Mode::Off||water_||error_!=Error::None||other_fault_||model_!=Model::Confirmed){hypothetical_.reset();return;}
    humidity_model::Reading r{c->humidity,true,true}; // abstract calculation only
    if(!configured_){controller_.set_target(state_.target);configured_=controller_.enable(state_.mode==Mode::Automatic?humidity_model::Mode::Automatic:humidity_model::Mode::Manual,r,Stage(state_.stage));}
    if(configured_)hypothetical_=controller_.evaluate_virtual_original(r,now).recommended;
  }
  std::optional<SleepDisplay> sleep_display_;bool steady_=false,retry_allowed_=false,retry_taken_=false;
  unsigned shown_stage_=0;std::optional<uint32_t> turning_at_,pending_on_;
  bool restart_on_=false;unsigned restart_minutes_=5;
  bool trying_=false;std::optional<uint32_t> water_since_,turning_since_;uint32_t try_at_=0;
  std::optional<uint32_t> auto_at_;uint32_t auto_since_=0;unsigned auto_stage_=0,auto_limit_=3;
  std::optional<protocol::Gesture> wifi_gesture_;uint32_t wifi_gesture_at_=0;
  uint32_t target_preview_at_=0;
  Model model_=Model::Unknown; touch_model::State state_{};Error error_=Error::None;
  bool target_preview_=false,water_=false,other_fault_=false,touch_held_=false,wake_visible_=false,configured_=false;
  std::optional<uint64_t> last_generation_;std::optional<uint32_t> feedback_at_,service_at_;
  std::optional<Stage> indicated_,hypothetical_;
  refill_b102::State refill_state_=refill_b102::State::Idle;
  night_display::Context context_=night_display::Context::Standby;
  night_display::Policy night_; sensor_pair::Tracker sensor_; humidity_model::Controller controller_;
  network_display::Display network_;service_timer::Timer service_;refill_b102::Coordinator refill_;live_display::Pipeline display_;
};
} // namespace
