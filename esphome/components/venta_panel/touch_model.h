#pragma once
#include "panel_protocol.h"

// Pure requested-UI model. No physical key confirmation, motor command,
// fault acknowledgement, persistence, network provisioning or hardware IO.
namespace esphome::venta_panel::touch_model {
enum class Mode:uint8_t {Off,Manual,Automatic,Sleep};
enum class Edit:uint8_t {None,Target,Brightness};
struct State {
  Mode mode=Mode::Off;
  Edit edit=Edit::None;
  unsigned stage=1;
  unsigned target=50;
  unsigned brightness=10;
  unsigned draft=0;
  bool service_due=false;
  // RAM-only setting for an explicit normal power toggle, never an operating permit.
  Mode standby_mode=Mode::Manual;
};
// Qualitative active-screen brightness, not PWM, visibility, or a new icon.
// The optional auto-dark/wake policy is independent. Standby brightness is unknown.
enum class BrightnessProfile:uint8_t {NotApplicable,Bright,Dimmed};
constexpr BrightnessProfile brightness_profile(const State &state) {
  switch(state.mode) {
    case Mode::Sleep:return BrightnessProfile::Dimmed;
    case Mode::Manual:
    case Mode::Automatic:return BrightnessProfile::Bright;
    default:return BrightnessProfile::NotApplicable;
  }
}
struct Result {State state; bool accepted; bool settings_committed; bool service_reset;};
constexpr unsigned bounded(int value,unsigned lo,unsigned hi) {
  return value<int(lo)?lo:value>int(hi)?hi:unsigned(value);
}
constexpr Result press(State s,uint8_t code,protocol::Gesture gesture,
                       bool inhibited,std::optional<unsigned> automatic_stage=std::nullopt) {
  auto no=[&](){return Result{s,false,false,false};};
  if(inhibited) {
    s.mode=Mode::Off;s.standby_mode=Mode::Manual;s.edit=Edit::None;s.draft=0;
    return no(); // touch never acknowledges/suppresses a safety fault
  }
  const auto id=protocol::decode_action(code,gesture);
  if(!id) return no();
  if(*id==0) {
    if(s.mode==Mode::Off) {
      // Only a new explicit power press may consume a remembered mode.
      s.mode=s.standby_mode==Mode::Off?Mode::Manual:s.standby_mode;
    } else {
      s.standby_mode=s.mode;
      s.mode=Mode::Off;
    }
    s.edit=Edit::None;s.draft=0;
    return {s,true,false,false};
  }
  if(s.mode==Mode::Off) return no();
  if(*id==7) {
    if(s.edit!=Edit::None) return no();
    s.service_due=false;return {s,true,false,true};
  }
  if(*id>=8) return no(); // no vendor network actions
  if(*id==3 || *id==4) {
    auto desired=*id==3?Edit::Target:Edit::Brightness;
    if(s.edit==desired) {
      if(desired==Edit::Target) s.target=s.draft;
      else s.brightness=s.draft;
      s.edit=Edit::None;s.draft=0;
      return {s,true,true,false};
    }
    if(s.edit!=Edit::None || (desired==Edit::Brightness&&s.mode!=Mode::Sleep)) return no();
    s.edit=desired;
    s.draft=desired==Edit::Target?bounded(int((s.target/5)*5),30,70):s.brightness;
    return {s,true,false,false};
  }
  if(*id==5 || *id==6) {
    const int direction=*id==6?1:-1;
    if(s.edit==Edit::Target) {
      s.draft=bounded(int(s.draft)+direction*5,30,70);return {s,true,false,false};
    }
    if(s.edit==Edit::Brightness) {
      s.draft=bounded(int(s.draft)+direction,0,10);return {s,true,false,false};
    }
    if(s.mode==Mode::Automatic) {
      if(!automatic_stage||*automatic_stage>3) return no();
      s.stage=bounded(int(*automatic_stage)+direction,1,3);
      s.mode=Mode::Manual;
    } else {
      // Original stage +/- cases 5/6 leave SleepMode intact and clamp at 3.
      // Live AH510 V3 status also reported stage 3 while SleepMode was 1.
      s.stage=bounded(int(s.stage)+direction,1,3);
    }
    return {s,true,false,false};
  }
  if(s.edit!=Edit::None) return no(); // explicit commit/cancel only
  if(*id==1) {
    if(s.mode==Mode::Sleep) s.mode=Mode::Manual;
    else {s.mode=Mode::Sleep;s.stage=1;}
    return {s,true,false,false};
  }
  if(*id==2) {
    s.mode=s.mode==Mode::Automatic?Mode::Manual:Mode::Automatic;
    return {s,true,false,false};
  }
  return no();
}
} // namespace esphome::venta_panel::touch_model

