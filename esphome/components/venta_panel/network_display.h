#pragma once
#include "panel_display.h"

// Display-only interpretation of actual ESPHome network observations.
// Simulated requests are kept distinct and never call Wi-Fi APIs.
namespace esphome::venta_panel::network_display {
enum class State:uint8_t {Unknown,Disabled,Connecting,Local,Subscribed,Hotspot,HotspotClient,Contradictory};
enum class Request:uint8_t {None,Enable,Disable,Hotspot};
// joining: credentials from the setup page are being tried. client: a device has
// joined the setup hotspot. Both default to the pre-B135 behaviour.
constexpr State classify(bool enabled,bool station,bool subscriber,bool ap,bool client=false,bool joining=false) {
  if(!enabled) return station||subscriber||ap?State::Contradictory:State::Disabled;
  if(joining&&!station) return State::Connecting;
  if(ap) return client?State::HotspotClient:State::Hotspot;
  if(!station) return subscriber?State::Contradictory:State::Connecting;
  return subscriber?State::Subscribed:State::Local;
}
constexpr unsigned elements(State state,uint32_t elapsed) {
  switch(state) {
    case State::Disabled:return 1;
    case State::Subscribed:return 4;
    case State::HotspotClient:return 4; // steady: setup device joined
    case State::Connecting:return (elapsed/250)%2?0:4; // candidate 500ms cycle
    case State::Local:return (elapsed/500)%2?0:4; // candidate 1s cycle
    case State::Hotspot:return 1+(elapsed/250)%4;
    default:return 0;
  }
}
constexpr protocol::Payload overlay(protocol::Payload p,unsigned count) {
  for(unsigned i=0;i<4;++i)
    protocol::set_element(p,uint8_t(0x22+i),i<count&&count<=4);
  return p;
}
class Display {
 public:
  void observe(bool enabled,bool station,bool subscriber,bool ap,uint32_t now,bool client=false,bool joining=false) {
    tick(now);
    const auto next=classify(enabled,station,subscriber,ap,client,joining);
    if(next!=state_) {state_=next;age_=0;}
  }
  void tick(uint32_t now) {
    if(last_) age_+=uint32_t(now-*last_);
    last_=now;
  }
  State state() const {return state_;}
  unsigned count() const {return elements(state_,uint32_t(age_%1000));}
  Request last_request() const {return request_;}
  void simulate_toggle() {
    const bool modeled_enabled=request_==Request::None?
      (state_!=State::Unknown&&state_!=State::Disabled&&state_!=State::Contradictory):
      request_!=Request::Disable;
    request_=modeled_enabled?Request::Disable:Request::Enable;
  }
  void simulate_hotspot() {request_=Request::Hotspot;}
  const char *state_name() const {
    switch(state_) {
      case State::Disabled:return "Wi-Fi disabled";
      case State::Connecting:return "Wi-Fi connecting";
      case State::Local:return "Wi-Fi connected; no native API state subscriber";
      case State::Subscribed:return "Wi-Fi connected; native API state subscriber";
      case State::Hotspot:return "Wi-Fi access point active";
      case State::HotspotClient:return "Wi-Fi access point active; device joined";
      case State::Contradictory:return "Inconsistent network observation";
      default:return "Network not observed";
    }
  }
  const char *request_name() const {
    switch(request_) {
      case Request::Enable:return "Enable Wi-Fi (simulated)";
      case Request::Disable:return "Disable Wi-Fi (simulated)";
      case Request::Hotspot:return "Enable hotspot (simulated)";
      default:return "No simulated network request";
    }
  }
 private:
  State state_=State::Unknown;
  Request request_=Request::None;
  std::optional<uint32_t> last_;
  uint64_t age_=0;
};
} // namespace esphome::venta_panel::network_display
