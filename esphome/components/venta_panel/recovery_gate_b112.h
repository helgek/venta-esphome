#pragma once
#include <atomic>
#include <cstdint>
#include <optional>
#include <string_view>

namespace esphome::venta_panel::recovery_b112 {
// Passive feedback only: all HIGH is an indication, not physical stop proof.
class Standby {
 public:
  static constexpr uint32_t stable_ms=2000,max_gap_ms=100;
  void reset(){first_.reset();last_.reset();}
  void observe(std::optional<uint8_t> mask,uint32_t now){
    if(!mask||*mask!=0){reset();return;}
    if(!last_||uint32_t(now-*last_)>max_gap_ms)first_=now;
    last_=now;
  }
  bool stable(uint32_t now)const{return first_&&last_&&uint32_t(now-*last_)<=max_gap_ms&&uint32_t(*last_-*first_)>=stable_ms;}
 private:
  std::optional<uint32_t> first_,last_;
};
enum class State:uint8_t {Unavailable,Ready,Queued,Checking,Waiting,Failed,Selected};
inline const char* status(State s){
  switch(s){
    case State::Ready:return "Bereit zur ausdruecklichen Rueckkehrbestaetigung";
    case State::Queued:return "Rueckkehr angefordert";
    case State::Checking:return "Originalpartition wird erneut geprueft";
    case State::Waiting:return "Warte auf frische Standby-Rueckmeldung";
    case State::Failed:return "Rueckkehr abgebrochen; kein automatischer Neustart";
    case State::Selected:return "Original ausgewaehlt; Neustart";
    default:return "Rueckkehr gesperrt: Profil, Original oder Standby nicht freigegeben";
  }
}
struct Conditions {
  bool release_profile=false,reference=false,requested_off=false,no_qualified_fault=false;
  bool passive_off_stable=false,passive_sample_off=false;
  bool base()const{return release_profile&&reference&&requested_off&&no_qualified_fault;}
  bool ready()const{return base()&&passive_off_stable&&passive_sample_off;}
};
class Gate {
 public:
  State state()const{return state_.load();}
  bool busy()const{auto s=state();return s!=State::Unavailable&&s!=State::Ready;}
  // Explicit local owner attestation, in addition to passive indication.
  // HTTP caller must already be authenticated and CSRF checked.
  bool request(std::string_view attestation){
    if(attestation!="assembled-filled-stopped")return false;
    State expected=State::Ready;
    return state_.compare_exchange_strong(expected,State::Queued);
  }
  // All port operations execute in the main loop, not HTTP task.
  // No automatic retries; no select/reboot before complete checks.
  template<class Port> void tick(Port &p){
    auto s=state();
    if(s==State::Unavailable||s==State::Ready){
      auto next=p.conditions().ready()?State::Ready:State::Unavailable;
      state_.compare_exchange_strong(s,next);return; // preserve concurrent POST
    }
    if(s==State::Queued){
      if(!p.conditions().ready()){fail();return;}
      state_.store(State::Checking);
      p.lock_requests();
      if(!p.verify_original()){fail();return;}
      p.reset_standby();waiting_since_=p.now();state_.store(State::Waiting);return;
    }
    if(s!=State::Waiting)return;
    const auto c=p.conditions();
    if(!c.base()||!c.passive_sample_off||uint32_t(p.now()-waiting_since_)>10000){fail();return;}
    if(!c.passive_off_stable)return;
    if(!p.select_verified_original()){fail();return;}
    state_.store(State::Selected);p.restart();
  }
 private:
  void fail(){state_.store(State::Failed);}
  std::atomic<State> state_{State::Unavailable};
  uint32_t waiting_since_=0;
};
inline Gate &gate(){static Gate g;return g;}
}
