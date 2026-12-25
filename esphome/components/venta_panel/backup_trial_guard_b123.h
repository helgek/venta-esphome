#pragma once
#include <atomic>
#include <cstdint>
#include <optional>
namespace esphome::venta_panel::backup_trial_b123 {
// Passive raw OFF indication only; never positive mechanical qualification.
class Gate {
 public:
  void sample(std::optional<uint8_t> mask,uint32_t now){
    if(!mask||*mask!=0){if(mask&&*mask!=0)failed_.store(true);first_.reset();last_.reset();raw_.store(0);return;}
    if(!last_||uint32_t(now-*last_)>100u)first_=now;
    last_=now;
    raw_.store(first_&&uint32_t(now-*first_)>=2000u?(now|1u):0u);
  }
  void storage(bool ok,uint32_t now){
    if(!ok){failed_.store(true);storage_.store(0);return;}
    if(!failed_.load())storage_.store(now|1u);
  }
  bool ready(uint32_t now,bool timer_verified,uint32_t remaining,bool connected)const{
    const auto raw=raw_.load(),store=storage_.load();
    return !failed_.load()&&timer_verified&&remaining>=15000u&&connected&&raw&&store&&
      uint32_t(now-(raw&~1u))<=500u&&uint32_t(now-(store&~1u))<=30000u;
  }
 private:
  std::optional<uint32_t> first_,last_; // main-loop only
  std::atomic<uint32_t> raw_{0},storage_{0};
  std::atomic<bool> failed_{false};
};
}
