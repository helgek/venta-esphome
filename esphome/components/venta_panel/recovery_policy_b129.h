#pragma once
#include <cstdint>
namespace venta_b125 {
enum class Phase:uint8_t {NotStarted,SelectionRefused,FullSlotRefused,StorageRefused,Ready};
template<class Select,class Verify,class ArmDeadline,class Baseline>
Phase start(Select select,Verify verify,ArmDeadline arm,Baseline baseline){
  if(!select())return Phase::SelectionRefused;
  if(!verify())return Phase::FullSlotRefused;
  arm(); // Already selected and full slot verified; independent of network/baseline.
  if(!baseline())return Phase::StorageRefused;
  return Phase::Ready;
}
enum class Check:uint8_t {Verified,SelectionUnavailable,IntegrityRefused};
enum class DeadlineState:uint8_t {Disabled,Waiting,Retrying,Refused,RestartRequested};
class Deadline {
  DeadlineState state_=DeadlineState::Disabled;
  uint64_t next_=0;
  unsigned attempts_=0;
 public:
  static constexpr uint64_t duration_ms=1800000, retry_ms=1000;
  static constexpr unsigned max_attempts=3;
  DeadlineState state()const{return state_;}
  void arm(uint64_t now,bool timed){
    if(timed&&state_==DeadlineState::Disabled){state_=DeadlineState::Waiting;next_=now+duration_ms;}
  }
  uint64_t remaining(uint64_t now) const {return state_==DeadlineState::Waiting&&now<next_?next_-now:0;}
  bool shorten(uint64_t now){if(state_!=DeadlineState::Waiting)return false;if(now<next_)next_=now;return true;}
  // Longer running time chosen by the owner; never revives a deadline that has ended.
  bool postpone(uint64_t until){if(state_!=DeadlineState::Waiting)return false;next_=until;return true;}
  template<class Verify,class Restart>
  void tick(uint64_t now,Verify verify,Restart restart){
    if((state_!=DeadlineState::Waiting&&state_!=DeadlineState::Retrying)||now<next_)return;
    ++attempts_;
    const auto result=verify();
    if(result==Check::Verified){state_=DeadlineState::RestartRequested;restart();return;}
    if(result==Check::IntegrityRefused||attempts_>=max_attempts){state_=DeadlineState::Refused;return;}
    state_=DeadlineState::Retrying;next_=now+retry_ms;
  }
};
}
