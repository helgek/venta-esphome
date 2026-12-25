#pragma once
#include <cstdint>
#include <optional>

namespace esphome::venta_panel::irq_b110 {
// Counter snapshot is nondestructive. Unsigned subtraction tolerates rollover.
// A missing capture or long scheduling gap never counts as quiet.
enum class Status:uint8_t {NotReady,TooEarly,Valid,Lost};
struct Sample {Status status;std::optional<bool> edge;};
class Window {
 public:
  static constexpr uint32_t min_ms=20,max_ms=50;
  void begin(uint32_t count,uint32_t now){last_count_=count;last_ms_=now;ready_=true;lost_=false;}
  Sample consume(std::optional<uint32_t> count,uint32_t now){
    if(lost_)return {Status::Lost,std::nullopt};
    if(!ready_)return {Status::NotReady,std::nullopt};
    if(!count||uint32_t(now-last_ms_)>max_ms){lost_=true;return {Status::Lost,std::nullopt};}
    if(uint32_t(now-last_ms_)<min_ms)return {Status::TooEarly,std::nullopt};
    const bool edge=uint32_t(*count-last_count_)!=0;
    last_count_=*count;last_ms_=now;return {Status::Valid,edge};
  }
 private:
  uint32_t last_count_=0,last_ms_=0;bool ready_=false,lost_=false;
};
}
