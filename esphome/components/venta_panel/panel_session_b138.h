#pragma once
#include "panel_buttons_b138.h"
#include <optional>
#include <cstdint>
namespace venta_b138_panel {
using namespace esphome::venta_panel;
enum class PanelState:uint8_t {Idle,Quiet,Active,Fault};
// Temporary scheduling gaps cancel a gesture, never synthesize release.
// Wait for eleven observed quiet windows before accepting any new touch.
class PanelSession {
 public:
  PanelState state()const{return state_;}
  uint32_t gaps=0,frames=0,events=0;
  // Power key held without a break, also across short scheduling gaps (the touch chip keeps
  // reporting while a finger rests on it).
  bool power_held(uint32_t now){if(power_at_&&uint32_t(now-*power_at_)>400)power_at_.reset();return power_at_.has_value();}
  template<class Bridge,class Port> void tick(Bridge& b,Port& p,bool allowed,std::optional<uint32_t> counter,uint32_t now){
    if(state_==PanelState::Fault)return;
    if(!allowed||!counter){
      if(state_!=PanelState::Idle){b.panel_cancel(now);state_=PanelState::Fault;}
      return;
    }
    if(state_==PanelState::Idle){state_=PanelState::Quiet;last_=now;count_=*counter;return;}
    uint32_t dt=now-last_;
    if(dt<20)return;
    const bool edge=*counter!=count_;count_=*counter;last_=now;
    if(edge&&power_at_&&uint32_t(now-*power_at_)<=400)power_at_=now;
    if(dt>50){
      ++gaps;keys_=protocol::TimedButtonTrackerB138{};quiet_=0;state_=PanelState::Quiet;b.panel_cancel(now);return;
    }
    if(state_==PanelState::Quiet){
      quiet_=edge?0:quiet_+1;
      if(quiet_>=protocol::kRearmQuietTicksB134)state_=PanelState::Active;
    }else{
      std::optional<uint8_t> sample;
      if(edge){
        uint8_t selector=protocol::kButtonReadSelector,raw=0;
        if(!p.panel_write(&selector,1)||!p.panel_read(&raw)){fault(b,now);return;}
        sample=raw;
        if(raw==0x17)power_at_=now;else power_at_.reset();
      }
      auto before=keys_.state();auto event=keys_.tick(edge,sample,now);auto after=keys_.state();
      if(before==protocol::TimedKeyState::Idle&&after==protocol::TimedKeyState::Tracking)b.panel_begin(now);
      if(event){++events;b.panel_end(event->code,event->gesture,now);}
      else if(before==protocol::TimedKeyState::Tracking&&after!=protocol::TimedKeyState::Tracking)b.panel_cancel(now);
    }
    b.refresh(now);
    auto payload=b.state().view.display.payload;
    if(acked_&&*acked_==payload)return;
    for(auto &tx:protocol::encode_frame(payload))if(!p.panel_write(tx.data(),tx.size())){fault(b,now);return;}
    acked_=payload;++frames;
  }
 private:
  template<class Bridge> void fault(Bridge& b,uint32_t now){b.panel_cancel(now);acked_.reset();state_=PanelState::Fault;}
  PanelState state_=PanelState::Idle;
  uint32_t last_=0,count_=0,quiet_=0;std::optional<uint32_t> power_at_;
  protocol::TimedButtonTrackerB138 keys_;
  std::optional<protocol::Payload> acked_;
};
}
