#pragma once
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>

namespace venta_b128 {
// SHTC3 manufacturer protocol: CRC8 polynomial 0x31, init 0xff.
// Integer milli-units, denominator 2^16. Both words come from one frame.
constexpr uint8_t crc(uint8_t a,uint8_t b){
  uint8_t v=0xff;
  for(uint8_t x:{a,b}){
    v^=x;
    for(unsigned i=0;i<8;++i)v=uint8_t((v&0x80)?(v<<1)^0x31:v<<1);
  }
  return v;
}
constexpr uint16_t word(const uint8_t* d){return uint16_t((uint16_t(d[0])<<8)|d[1]);}
constexpr bool good_word(const uint8_t* d){return crc(d[0],d[1])==d[2];}
constexpr int32_t temperature_mC(uint16_t w){return int32_t((uint64_t(w)*175000+32768)/65536)-45000;}
constexpr uint32_t humidity_mPct(uint16_t w){return uint32_t((uint64_t(w)*100000+32768)/65536);}
enum class Step:uint8_t {NotStarted,WakeId,IdCommand,IdRead,IdSleep,Idle,MeasureCommand,MeasureRead,MeasureSleep,Stopped};
enum class Fault:uint8_t {None,Guard,Init,Transfer,Crc,Identity,Timing};
class Probe {
 public:
  static constexpr uint16_t sensor_id=0x0887; // Previously observed on this unit.
  static constexpr uint64_t settle_ms=20, sample_ms=4000, phase_max_late_ms=500, freshness_ms=10000;
  Step step=Step::NotStarted;
  Fault fault=Fault::None;
  uint16_t id=0;
  uint32_t pairs=0;
  int32_t temperature=0;
  uint32_t humidity=0;
  uint64_t sample_at=0;
  bool valid(uint64_t now) const {return step!=Step::Stopped&&pairs&&now>=sample_at&&now-sample_at<=freshness_ms;}
  void stop(Fault why){step=Step::Stopped;fault=why;}
  template<class Bus>
  void tick(Bus& bus,bool qualified,bool fresh_standby){
    if(step==Step::Stopped)return;
    const auto now=bus.now();
    if(!qualified){stop(Fault::Guard);return;}
    if(step==Step::NotStarted){
      if(!fresh_standby)return;
      if(!bus.init()){stop(Fault::Init);return;}
      advance(bus,Step::WakeId,settle_ms);
      return;
    }
    if(now<due_)return;
    if(!fresh_standby){
      if(step!=Step::Idle&&now-due_>phase_max_late_ms)stop(Fault::Timing);
      return;
    }
    // A delayed idle merely delays a new measurement, never catches up.
    if(step!=Step::Idle&&now-due_>phase_max_late_ms){stop(Fault::Timing);return;}
    uint8_t data[6]{};
    switch(step){
      case Step::WakeId: send(bus,0x3517,Step::IdCommand);break;
      case Step::IdCommand: send(bus,0xefc8,Step::IdRead);break;
      case Step::IdRead:
        if(!bus.read(data,3)){stop(Fault::Transfer);break;}
        if(!good_word(data)){stop(Fault::Crc);break;}
        id=word(data);
        if(id!=sensor_id){stop(Fault::Identity);break;}
        advance(bus,Step::IdSleep,settle_ms);break;
      case Step::IdSleep: send(bus,0xb098,Step::Idle);break;
      case Step::Idle: send(bus,0x3517,Step::MeasureCommand);break;
      case Step::MeasureCommand: send(bus,0x7866,Step::MeasureRead);break;
      case Step::MeasureRead:
        if(!bus.read(data,6)){stop(Fault::Transfer);break;}
        if(!good_word(data)||!good_word(data+3)){stop(Fault::Crc);break;}
        pending_t_=temperature_mC(word(data));
        pending_h_=humidity_mPct(word(data+3));
        advance(bus,Step::MeasureSleep,settle_ms);break;
      case Step::MeasureSleep:
        if(!bus.write(0xb098)){stop(Fault::Transfer);break;}
        temperature=pending_t_;humidity=pending_h_;sample_at=bus.now();++pairs;
        advance(bus,Step::Idle,sample_ms);break;
      default:break;
    }
  }
  std::string status(uint64_t now) const{
    const bool fresh=valid(now);
    // Invalid pairs are never represented as numeric readings.
    return "B128,step="+std::to_string(unsigned(step))+",fault="+std::to_string(unsigned(fault))+
      ",id="+std::to_string(id)+",pairs="+std::to_string(pairs)+",valid="+std::to_string(fresh)+
      ",temp_mC="+(fresh?std::to_string(temperature):"?")+",rh_mPct="+(fresh?std::to_string(humidity):"?")+
      ",age_ms="+(pairs&&now>=sample_at?std::to_string(now-sample_at):"?");
  }
 // B137: a single bad transfer must not end the measurement for good.
  bool retry(uint64_t now){
    if(step!=Step::Stopped||(fault!=Fault::Transfer&&fault!=Fault::Crc&&fault!=Fault::Timing))return false;
    step=Step::WakeId;fault=Fault::None;due_=now+settle_ms;return true;
  }
 private:
  uint64_t due_=0;
  int32_t pending_t_=0;
  uint32_t pending_h_=0;
  template<class Bus> void advance(Bus& bus,Step next,uint64_t delay){step=next;due_=bus.now()+delay;}
  template<class Bus> void send(Bus& bus,uint16_t cmd,Step next){
    if(!bus.write(cmd)){stop(Fault::Transfer);return;}
    advance(bus,next,settle_ms);
  }
};
}
