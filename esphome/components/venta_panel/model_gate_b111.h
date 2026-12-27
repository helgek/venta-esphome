#pragma once
#include "entity_bridge_b108.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <string_view>

namespace esphome::venta_panel::model_b111 {
using Digest=std::array<uint8_t,32>;
// App-image digest previously qualified in the original-return probe.
// It identifies one reference firmware, not a unique retail SKU.
inline constexpr Digest reference{{
  0xf1,0x43,0x1d,0x5e,0xe5,0x5c,0x0b,0x55,0x87,0x4f,0x2b,0x7e,0x24,0xcb,0x71,0xa0,
  0xac,0xc8,0x15,0xdf,0x41,0x70,0x2a,0x96,0x1c,0x1f,0xbb,0x5f,0xef,0xc6,0x23,0xa3}};
enum class State:uint8_t {NotChecked,LayoutMismatch,ReadError,UnknownImage,AwaitingLabel,Pending,Confirmed,OwnRisk};
struct Evidence {
  bool layout_ok=false,read_ok=false;
  Digest digest{};
};
inline State assess(const Evidence &e){
  if(!e.layout_ok)return State::LayoutMismatch;
  if(!e.read_ok)return State::ReadError;
  return e.digest==reference?State::AwaitingLabel:State::UnknownImage;
}
inline const char* status(State s){
  switch(s){
    case State::NotChecked:return "Not checked";
    case State::LayoutMismatch:return "Unexpected partition layout; controls locked";
    case State::ReadError:return "Original image unreadable; controls locked";
    case State::UnknownImage:return "Unknown original image; controls locked";
    case State::AwaitingLabel:return "AH5XX reference 1.0.0.6 recognized; confirm AH510 label";
    case State::Pending:return "Confirmation queued; checking original again";
    case State::Confirmed:return "AH510 label confirmed; RAM settings only";
    case State::OwnRisk:return "Unknown original image; controls unlocked at own risk";
  }
  return "Unknown";
}
inline bool reference_verified(State s){
  return s==State::AwaitingLabel||s==State::Pending||s==State::Confirmed;
}
// Controls may be used: recognised and confirmed, or unlocked at own risk (B136).
inline bool operable(State s){return s==State::Confirmed||s==State::OwnRisk;}
inline bool unrecognized(State s){return s==State::UnknownImage||s==State::LayoutMismatch||s==State::ReadError;}
// Per-boot CSRF check in addition to WebServerBase authentication.
// Refuse empty/uninitialized tokens; compare every byte of correctly sized token.
inline bool valid_nonce(std::string_view expected,std::string_view supplied){
  if(expected.size()!=32||supplied.size()!=32)return false;
  unsigned diff=0;for(size_t i=0;i<32;++i)diff|=unsigned(uint8_t(expected[i])^uint8_t(supplied[i]));
  return diff==0;
}
class Gate {
 public:
  State state()const{return state_.load();}
  // Main-loop-only. HTTP handler reads only the atomic presentation state.
  void boot(entity_b108::Bridge &bridge,const Evidence &e,uint32_t now){
    bridge.model(integrated_b107::Model::Unknown,now);publish(bridge,assess(e),now);
  }
  // HTTP thread: requests are queued only after the authenticated handler
  // checks its per-boot CSRF token. No Bridge access from HTTP callbacks.
  bool request(std::string_view label){
    if(label!="AH510")return false;
    State expected=State::AwaitingLabel;
    return state_.compare_exchange_strong(expected,State::Pending);
  }
  // Main-loop-only. Fresh original evidence required again.
  bool apply_pending(entity_b108::Bridge &bridge,const Evidence &e,uint32_t now){
    if(state()!=State::Pending)return false;
    const auto checked=assess(e);
    publish(bridge,checked==State::AwaitingLabel?State::Confirmed:checked,now);
    return checked==State::AwaitingLabel;
  }
  // Main-loop-only. Explicit owner decision for this boot only: an unrecognised device, or the
  // reviewed image on a device whose label shows another model.
  bool own_risk(entity_b108::Bridge &bridge,bool accept,uint32_t now){
    if(accept){
      if(!unrecognized(state())&&state()!=State::AwaitingLabel)return false;
      before_=state();publish(bridge,State::OwnRisk,now);return true;
    }
    if(state()!=State::OwnRisk)return false;
    publish(bridge,before_,now);return true;
  }
 private:
  State before_=State::UnknownImage;
  void publish(entity_b108::Bridge &bridge,State next,uint32_t now){
    using M=integrated_b107::Model;
    const auto m=operable(next)?M::Confirmed:next==State::AwaitingLabel?M::AwaitingConfirmation:next==State::UnknownImage||next==State::LayoutMismatch?M::Unsupported:M::Unknown;
    bridge.model(m,now);state_.store(next);
  }
  std::atomic<State> state_{State::NotChecked};
};
inline Gate &gate(){static Gate g;return g;}
}
