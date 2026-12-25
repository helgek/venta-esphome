#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string_view>

namespace esphome::venta_panel::wifi_setup_b115 {
// Fixed IPv4 setup AP; a LAN connection and an unqualified AP are rejected.
// B137: 4.3.2.1. Newer Samsung phones open the sign-in window only when a name leads to a
// public address. It exists inside this isolated hotspot only, nothing is routed.
inline constexpr uint32_t setup_address=0x04030201u;
inline constexpr bool setup_socket(uint32_t local,uint32_t peer){
  return local==setup_address&&(peer&0xffffff00u)==(setup_address&0xffffff00u)&&
    (peer&255u)>1u&&(peer&255u)<255u;
}
inline bool valid(std::string_view ssid,std::string_view password){
  if(ssid.empty()||ssid.size()>32||password.size()<8||password.size()>63)return false;
  for(unsigned char c:ssid)if(c<32||c==127)return false;
  for(unsigned char c:password)if(c<32||c>126)return false;
  return true;
}
enum class State:uint8_t {Unavailable,Ready,Queued,Trying,Connected,RolledBack,Failed};
inline const char* status(State s){
  switch(s){
    case State::Ready:return "WLAN-Einrichtung ueber Setup-Hotspot verfuegbar";
    case State::Queued:return "Zugangsdaten zur RAM-Pruefung angenommen";
    case State::Trying:return "WLAN-Verbindung wird geprueft";
    case State::Connected:return "Verbunden; Einstellungen nur im RAM";
    case State::RolledBack:return "Verbindung nicht bestaetigt; vorheriges WLAN wiederhergestellt";
    case State::Failed:return "WLAN-Einrichtung abgebrochen";
    default:return "Nur am geschuetzten Setup-Hotspot verfuegbar";
  }
}
template<size_t N> inline void wipe(std::array<char,N>& a){volatile char *p=a.data();for(size_t i=0;i<N;++i)p[i]=0;}
class Setup {
 public:
  static constexpr uint32_t trial_ms=60000,settle_ms=2000;
  State state()const{return state_.load();}
  bool busy()const{return state()==State::Queued||state()==State::Trying;}
  // HTTP thread, only after authenticated/origin-checked route, nonce and
  // socket interface check. Do not retain or expose password beyond handoff.
  bool request(std::string_view ssid,std::string_view password,bool socket_ok){
    if(!socket_ok||!valid(ssid,password))return false;
    std::lock_guard<std::mutex> l(mutex_);
    State expected=State::Ready;
    if(!state_.compare_exchange_strong(expected,State::Queued))return false;
    wipe(ssid_);wipe(password_);
    for(size_t i=0;i<ssid.size();++i)ssid_[i]=ssid[i];
    for(size_t i=0;i<password.size();++i)password_[i]=password[i];
    return true;
  }
  // All radio actions run in the main loop, not the HTTP thread.
  template<class Port> void tick(Port &p,bool allowed,uint32_t now){
    auto s=state();
    if(s!=State::Queued&&s!=State::Trying){
      const bool ready=allowed&&p.provisioning_available();
      if(ready){state_.compare_exchange_strong(s,State::Ready);}
      else if(s==State::Ready){state_.compare_exchange_strong(s,State::Unavailable);}
      return;
    }
    if(s==State::Queued){
      std::lock_guard<std::mutex> l(mutex_);
      if(!allowed||!p.provisioning_available()){
        wipe(ssid_);wipe(password_);state_.store(State::Failed);return;
      }
      const bool started=p.begin_trial(ssid_.data(),password_.data());
      wipe(password_);
      if(!started){wipe(ssid_);state_.store(State::Failed);return;}
      start_=now;connected_since_=0;seen_=false;state_.store(State::Trying);return;
    }
    if(!allowed||uint32_t(now-start_)>=trial_ms){
      const bool restored=p.rollback_trial();wipe(ssid_);state_.store(restored?State::RolledBack:State::Failed);return;
    }
    if(p.connected_to(ssid_.data())){
      if(!seen_){seen_=true;connected_since_=now;}
      else if(uint32_t(now-connected_since_)>=settle_ms){
        p.finish_trial();wipe(ssid_);state_.store(State::Connected);
      }
    }else seen_=false;
  }
 private:
  std::atomic<State> state_{State::Unavailable};
  std::mutex mutex_;std::array<char,33> ssid_{};std::array<char,64> password_{};
  uint32_t start_=0,connected_since_=0;bool seen_=false;
};
inline Setup& setup(){static Setup s;return s;}
}
