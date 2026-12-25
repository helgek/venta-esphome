#pragma once
#include "panel_protocol.h"
#include <atomic>
namespace esphome::venta_panel::wifi_b135 {
// Radio setup intentionally ignores requested operating mode. Firmware
// backups remain a separate Off-only operation with the same physical guard.
constexpr bool setup_permitted(bool physical_ok,bool no_fault,bool model_ok){return physical_ok&&no_fault&&model_ok;}
constexpr bool backup_permitted(bool setup_ok,bool requested_off){return setup_ok&&requested_off;}
enum class Result:uint8_t {Idle,Denied,Enabled,Disabled,APRequested,APActive,APRestored,Failed};
enum class End:uint8_t {None,Guard,StartTimeout,SessionTimeout,Gesture,APLost};
class Control {
 public:
  // ESPHome's fallback AP timer is 60 s. Allow 15 s additional startup margin.
  // Five minutes without a joined device end the session. While a device is joined
  // it stays up; the trial deadline and every guard still end it.
  static constexpr uint32_t ap_start_timeout=75000,ap_session_timeout=300000,ap_loss_timeout=5000;
  Result result()const{return result_;}
  End end()const{return end_;}
  bool active()const{return manual_;}
  End last_ap_end()const{return last_ap_end_;}
  uint32_t shorts()const{return shorts_;}
  uint32_t longs()const{return longs_;}
  uint32_t ap_requests()const{return ap_requests_;}
  uint32_t ap_seen_count()const{return ap_seen_count_;}
  // Web request (password checked by the caller); consumed by the main loop with
  // exactly the same guards as a three-second touch.
  void request_hotspot(){remote_.store(true);}
  // Leave the hotspot and rejoin the network used before (password-protected page).
  void request_end(){end_remote_.store(true);}
  void handover_to_provisioning(){manual_=false;result_=Result::Idle;end_=End::None;}
  template<class Port> void tick(Port &p,bool session_safe,bool gesture_ready,std::optional<protocol::Gesture> g,uint32_t now){
    const bool remote=remote_.exchange(false),leave=end_remote_.exchange(false);
    if(g&&gesture_ready){if(*g==protocol::Gesture::Long)++longs_;else ++shorts_;}
    if(manual_){
      // A quiet-rearm window is not a guard failure. Only fresh, qualified
      // gestures can end an existing session; real guard loss still restores.
      if(p.ap_active()){if(!seen_ap_)++ap_seen_count_;seen_ap_=true;last_ap_=now;result_=Result::APActive;if(p.ap_client())idle_since_=now;}
      End why=End::None;
      if(!session_safe)why=End::Guard;
      else if(leave)why=End::Gesture;
      else if(uint32_t(now-idle_since_)>=ap_session_timeout)why=End::SessionTimeout;
      else if(!seen_ap_&&uint32_t(now-start_)>=ap_start_timeout)why=End::StartTimeout;
      else if(seen_ap_&&!p.ap_active()&&uint32_t(now-last_ap_)>=ap_loss_timeout)why=End::APLost;
      // Do not abort setup on a stray short event after radio reconfiguration.
      // An independently qualified three-second hold is the explicit cancel.
      else if(gesture_ready&&g==protocol::Gesture::Long&&uint32_t(now-start_)>=6000)why=End::Gesture;
      if(why!=End::None){manual_=false;end_=why;last_ap_end_=why;result_=p.restore_station()?Result::APRestored:Result::Failed;}
      return;
    }
    if(remote&&!g){
      if(!session_safe){result_=Result::Denied;return;}
      end_=End::None;begin(p,now);return;
    }
    if(!g)return;
    if(!session_safe||!gesture_ready){result_=Result::Denied;return;}
    end_=End::None;
    if(*g==protocol::Gesture::Short){
      if(p.disabled()){p.enable();result_=Result::Enabled;}
      else {p.disable();result_=Result::Disabled;}
      return;
    }
    begin(p,now);
  }
 private:
  template<class Port> void begin(Port &p,uint32_t now){
    if(p.ap_active()){result_=Result::APRequested;return;}
    if(!p.enter_ap_only()){result_=Result::Denied;return;}
    ++ap_requests_;manual_=true;seen_ap_=false;start_=now;last_ap_=now;idle_since_=now;result_=Result::APRequested;
  }
  std::atomic<bool> remote_{false},end_remote_{false};
  bool manual_=false,seen_ap_=false;
  uint32_t start_=0,last_ap_=0,idle_since_=0;
  Result result_=Result::Idle;
  End end_=End::None,last_ap_end_=End::None;
  uint32_t shorts_=0,longs_=0,ap_requests_=0,ap_seen_count_=0;
};
inline Control& control(){static Control c;return c;}
}
