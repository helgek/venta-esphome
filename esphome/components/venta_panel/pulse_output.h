#pragma once
#include "motor_adapter.h"
#include <atomic>

// B63 source-only, backend-injected discrete output. A callback releases
// the line independently of appliance ticks. Timer-task scheduling and
// successful GPIO API return are NOT electrical or safety-rated proof.
namespace esphome::venta_panel::pulse_output {
enum class Line:uint8_t {Power,Stage};
template<class Backend> class Driver {
 public:
  static constexpr uint32_t pulse_ms=50; // inherited B56 trial choice
  explicit Driver(Backend &b):backend_(b){}
  Driver(const Driver&)=delete;
  Driver&operator=(const Driver&)=delete;
  // Backend and driver must have static lifetime on a target.
  motor_adapter::PortState status() const {
    return {owned_,active_.load()==-1&&!failed_.load(),!failed_.load()};
  }
  std::optional<uint8_t> read_mask(){return backend_.read_mask();}
  uint32_t now_ms()const{return backend_.now_ms();}
  bool permit_now()const{return backend_.permit_now();}
  bool acquire() {
    if(owned_||attempted_||!permit_now()||read_mask()!=uint8_t(0))return false;
    attempted_=true;
    if(!backend_.prepare_timer(release_callback,this))return acquisition_failed();
    // Both output latches high *before* either direction becomes output.
    if(!backend_.high(Line::Power)||!backend_.high(Line::Stage)||
       !backend_.output(Line::Power)||!backend_.output(Line::Stage))return acquisition_failed();
    owned_=true;return true;
  }
  bool pulse(Line line) {
    const auto p=status();
    if(!p.owned||!p.idle||!p.healthy)return false;
    if(line!=Line::Power&&line!=Line::Stage)return false;
    active_.store(int(line));
    if(!backend_.low(line)||!backend_.schedule(pulse_ms)){
      // Low or timer delivery may be uncertain. Release best effort and
      // permanently inhibit this driver instance, never retry a toggle.
      failed_.store(true);release();return false;
    }
    return true;
  }
 private:
  static void release_callback(void *arg){static_cast<Driver*>(arg)->release();}
  void release() {
    const int pin=active_.load();
    if(pin<0)return;
    if(!backend_.high(static_cast<Line>(pin)))failed_.store(true);
    active_.store(-1);
  }
  bool acquisition_failed(){
    failed_.store(true);
    (void)backend_.high(Line::Power);(void)backend_.high(Line::Stage);
    (void)backend_.input(Line::Power);(void)backend_.input(Line::Stage);
    return false;
  }
  Backend &backend_;
  std::atomic<int> active_{-1};
  std::atomic<bool> failed_{false};
  bool owned_=false,attempted_=false;
};
}
