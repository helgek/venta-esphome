#pragma once
#include "pulse_output.h"

// B63 dispatch-time protection boundary for Adapter. Independently
// qualifies sampled input and reads a new matched mask at dispatch.
// The scheduler remains single-threaded; only release callback is async.
namespace esphome::venta_panel::checked_motor_port {
using fan_model::Stage;
using fan_model::Intent;
using motor_adapter::Delivery;
using motor_adapter::PortState;
using pulse_output::Line;
template<class Driver> class Port {
 public:
  explicit Port(Driver &d):driver_(d){}
  PortState status()const{return driver_.status();}
  void observe(std::optional<uint8_t> raw,uint32_t now,bool permit) {
    qualifier_.observe(raw,now);permit_=permit;
  }
  bool acquire() {
    auto p=status();
    if(p.owned)return p.idle&&p.healthy;
    auto f=qualifier_.view(driver_.now_ms());
    if(!permit_||!driver_.permit_now()||!f.fresh||f.mask!=uint8_t(0)||
       f.stage!=Stage::Off||f.run!=false||driver_.read_mask()!=uint8_t(0))return false;
    return driver_.acquire();
  }
  Delivery submit(Intent intent) {
    const auto p=status();const auto now=driver_.now_ms();
    if(!p.owned||!p.idle||!p.healthy||
       (last_attempt_&&now==*last_attempt_))return Delivery::Uncertain;
    last_attempt_=now;
    const auto f=qualifier_.view(now);
    const auto raw=driver_.read_mask(); // new independently matched pair
    if(!raw||*raw>63)return Delivery::Uncertain;
    Line line=Line::Power;
    switch(intent){
      case Intent::StartCandidate:
        if(!normal_permit()||!f.fresh||f.stage!=Stage::Off||
           f.mask!=uint8_t(0)||*raw!=0)return Delivery::Uncertain;
        break;
      case Intent::StageChangeCandidate:
        if(!normal_permit()||!f.fresh||!f.stage||*f.stage==Stage::Off||
           f.mask!=raw||(*raw&0x30)||!(*raw&1))return Delivery::Uncertain;
        line=Line::Stage;break;
      case Intent::StopCandidate:
        // Normal operating permission and stage certainty must not block
        // a stop, but stable RUN and immediate raw RUN must both agree.
        if(f.run!=true||!(*raw&1))return Delivery::Uncertain;
        break;
      default:return Delivery::Uncertain;
    }
    return driver_.pulse(line)?Delivery::Queued:Delivery::Uncertain;
  }
 private:
  bool normal_permit()const{return permit_&&driver_.permit_now();}
  Driver &driver_;
  motor_feedback_qualification::Qualifier qualifier_;
  bool permit_=false;
  std::optional<uint32_t> last_attempt_;
};
template<class Driver> class LocalController {
 public:
  explicit LocalController(Driver &d):driver_(d),port_(d),adapter_(port_){}
  // Only a separate explicitly authorized call may acquire/arm.
  // This method is not exposed as an HA service by B63.
  bool arm(bool permit) {
    return permit&&driver_.permit_now()&&port_.acquire()&&adapter_.arm(driver_.now_ms(),true);
  }
  motor_adapter::Report tick(std::optional<Stage> demand,bool external_permit,bool explicit_off=false) {
    const auto now=driver_.now_ms();const auto raw=driver_.read_mask();
    const bool permit=external_permit&&driver_.permit_now();
    port_.observe(raw,now,permit);
    return adapter_.tick(raw,now,demand,permit,explicit_off);
  }
  bool acknowledge(bool permit){return adapter_.acknowledge(driver_.now_ms(),permit&&driver_.permit_now());}
 private:
  Driver &driver_;
  Port<Driver> port_;
  motor_adapter::Adapter<Port<Driver>> adapter_;
};
}
