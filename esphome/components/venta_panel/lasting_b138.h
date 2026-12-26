#pragma once
#include "start_guard_b138.h"
// How long this firmware stays. Host-testable: Port carries out, this class decides.
//   Trial  30 minutes, then back to the original      Day  24 hours, then back
//   Lasting  no limit; selected for the next start only after a healthy minute
// In Trial and Day the original is already selected, so a crash or a power cut ends there.
namespace venta_b138 {
enum class Stay:uint8_t {Trial=0,Day=1,Lasting=2};
enum class StayState:uint8_t {Trial,Day,Checking,Waiting,On,Failed};
inline constexpr uint64_t trial_ms=1800000,day_ms=86400000,lasting_ms=40ull*86400000; // lasting: renewed all the time
struct StartInfo {Stay wish=Stay::Trial;Reset why=Reset::PowerOn;bool proven=false;};
// Port: bool select_own(), bool select_original(), void run_for(uint64_t ms).
class Lasting {
 public:
  static constexpr uint32_t retry_ms=60000;static constexpr unsigned tries=3;
  // Before anything else at boot. Everything but Lasting starts guarded, exactly as before.
  Start begin(const StartInfo &i,CrashCount &c){
    const auto s=start(i.why,c,i.proven);wish_=i.wish;proven_=i.proven;crashes_=c.get();
    return begun_=i.wish!=Stay::Lasting?Start::Guarded:s;
  }
  void started(bool staying,uint64_t){on_=staying;fresh_=true;}
  bool given_up()const{return begun_==Start::GiveUp;}
  void choose(Stay s){if(s!=wish_){wish_=s;failed_=0;fresh_=true;}}
  Stay wish()const{return wish_;}
  bool on()const{return on_;}
  bool healthy()const{return health_.healthy();}
  StayState state()const{
    if(failed_>=tries)return StayState::Failed;
    if(wish_==Stay::Lasting)return on_?StayState::On:health_.healthy()?StayState::Waiting:StayState::Checking;
    return wish_==Stay::Day?StayState::Day:StayState::Trial;
  }
  // still: fan stands and nothing else is going on; choosing a start checks the whole program and takes a second.
  template<class Port> void tick(Port &p,CrashCount &c,bool good,bool still,uint32_t now){
    health_.tick(good,now);if(health_.calm(now))c.set(0);
    if(begun_==Start::GiveUp)return;
    const bool want=wish_==Stay::Lasting;
    if(want!=on_&&still&&(!want||health_.healthy())&&failed_<tries&&(!failed_||uint32_t(now-tried_)>=retry_ms)){
      tried_=now;if(want?p.select_own():p.select_original()){on_=want;failed_=0;fresh_=true;}else ++failed_;
    }
    if(on_)p.run_for(lasting_ms);
    else if(fresh_&&!want)p.run_for(wish_==Stay::Day?day_ms:trial_ms);
    fresh_=false;
  }
 private:
  Stay wish_=Stay::Trial;Start begun_=Start::Guarded;Health health_;
  bool on_=false,fresh_=false,proven_=false;uint32_t crashes_=0,tried_=0;unsigned failed_=0;
};
// Way back by a button in Home Assistant, which asks no question itself: the first press only explains,
// a second one within a minute goes. A double click counts once.
class ReturnAsk {
 public:
  static constexpr uint32_t gap_ms=1500,open_ms=60000;
  bool press(bool ready,uint32_t now){
    if(!ready){open_=false;return false;}
    if(!open(now)){open_=true;at_=now;return false;}
    if(uint32_t(now-at_)<gap_ms)return false;
    open_=false;return true;
  }
  bool open(uint32_t now){if(open_&&uint32_t(now-at_)>=open_ms)open_=false;return open_;}
 private:
  bool open_=false;uint32_t at_=0;
};
}
