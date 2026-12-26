#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
// Switch-off timer, history of the readings, correction of the readings, key lock. Host-testable.
namespace comfort_b138 {
// Runs only while the device is on; switching off by any other way ends it.
class OffTimer {
 public:
  static constexpr float max_hours=12;
  bool set(float hours,bool on,uint32_t now){
    if(!std::isfinite(hours)||hours<0||hours>max_hours)return false;
    if(hours==0){length_=0;return true;}
    if(!on)return false;
    length_=uint32_t(hours*3600000.0f);start_=now;return true;
  }
  // True exactly once: switch off now.
  bool tick(bool on,uint32_t now){
    if(!length_)return false;
    if(!on){length_=0;return false;}
    if(uint32_t(now-start_)<length_)return false;
    length_=0;return true;
  }
  float hours()const{return float(length_)/3600000.0f;}
  uint32_t left_minutes(uint32_t now)const{const uint32_t gone=now-start_;return length_&&gone<length_?(length_-gone+59999)/60000:0;}
 private:
  uint32_t length_=0,start_=0;
};
// Owner's correction against a better instrument. Automatic works with the corrected values.
struct Correction {
  int8_t humidity=0,temperature=0; // percent; half degrees
  static bool valid(int h,int t){return h>=-10&&h<=10&&t>=-10&&t<=10;}
  float rh(float v)const{return std::isfinite(v)?std::clamp(v+float(humidity),0.0f,100.0f):v;}
  float celsius(float v)const{return std::isfinite(v)?v+float(temperature)*0.5f:v;}
};
// 24 hours in steps of five minutes, in RAM only.
struct Point {uint8_t humidity=255,temperature=255,stage=0;bool known()const{return humidity!=255;}
  float rh()const{return float(humidity)/2;}float celsius()const{return float(temperature)/4-10;}};
class History {
 public:
  static constexpr uint32_t step_ms=300000,points=288;
  void tick(std::optional<float> rh,std::optional<float> celsius,unsigned stage,uint32_t now){
    if(!started_){started_=true;at_=now;}
    if(uint32_t(now-sample_)>=1000||!n_any_){
      sample_=now;n_any_=true;
      if(rh&&celsius&&std::isfinite(*rh)&&std::isfinite(*celsius)){h_+=*rh;t_+=*celsius;++n_;}
      stage_=std::max(stage_,uint8_t(std::min(stage,3u)));
    }
    while(uint32_t(now-at_)>=step_ms){
      Point p;
      if(n_){p.humidity=uint8_t(std::lround(std::clamp(h_/float(n_),0.0f,100.0f)*2));p.temperature=uint8_t(std::lround(std::clamp(t_/float(n_)+10,0.0f,63.0f)*4));}
      p.stage=stage_;ring_[next_]=p;next_=(next_+1)%points;count_=std::min(count_+1,points);h_=t_=0;n_=0;stage_=0;at_+=step_ms;
    }
  }
  uint32_t size()const{return count_;}
  Point get(uint32_t i)const{return i<count_?ring_[(next_+points-count_+i)%points]:Point{};} // oldest first
  uint32_t age_ms(uint32_t now)const{return started_?now-at_:0;}
 private:
  std::array<Point,points> ring_{};uint32_t next_=0,count_=0,at_=0,sample_=0;bool started_=false,n_any_=false;
  float h_=0,t_=0;uint32_t n_=0;uint8_t stage_=0;
};
// Locked keys, chosen by the owner: Power still switches on and off, or no key does anything.
// Holding Power for 10 s is read elsewhere and works in every case.
enum class Lock:uint8_t {Free,PowerOnly,All};
template<class Bridge> class Keys {
 public:
  Keys(Bridge &b,Lock lock,uint8_t power):b_(b),lock_(lock),power_(power){}
  void panel_begin(uint32_t t){b_.panel_begin(t);}
  void panel_cancel(uint32_t t){b_.panel_cancel(t);}
  template<class G> void panel_end(uint8_t code,G gesture,uint32_t t){
    if(lock_==Lock::All||(lock_==Lock::PowerOnly&&code!=power_))b_.panel_cancel(t);else b_.panel_end(code,gesture,t);
  }
  void refresh(uint32_t t){b_.refresh(t);}
  auto &state(){return b_.state();}
 private:
  Bridge &b_;Lock lock_;uint8_t power_;
};
}
