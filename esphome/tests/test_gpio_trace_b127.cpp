#include "gpio_trace_b127.h"
#include <cassert>
#include <string>
#include <iostream>
using namespace venta_b127;
int main(){
  unsigned cfg=0,reads=0;
  auto config=[&](){++cfg;return true;};
  auto bad_config=[&](){++cfg;return false;};
  auto read=[&](){++reads;return std::optional<uint8_t>{0};};
  Capture denied;denied.init(10,false,config);denied.init(20,true,config);denied.tick(30,true,read);
  assert(cfg==0&&reads==0&&std::string(denied.trace.status)=="denied");
  Capture failed;failed.init(10,true,bad_config);failed.init(20,true,config);failed.tick(30,true,read);
  assert(cfg==1&&reads==0&&std::string(failed.trace.status)=="init_failed");
  Capture good;good.init(100,true,config);good.init(101,true,config);
  assert(cfg==2&&good.trace.active);
  good.tick(120,true,read);
  assert(reads==1&&good.trace.matched==1&&good.trace.fresh(220)==0&&good.trace.fresh(221)==255);
  good.tick(240,true,read);assert(good.trace.gaps==1);
  good.tick(260,true,[]{return std::optional<uint8_t>{};});
  assert(good.trace.gaps==2&&good.trace.fresh(260)==255);
  good.tick(280,true,[]{return std::optional<uint8_t>{48};});
  assert(good.trace.low13==1&&good.trace.low35==1&&good.trace.active&&good.trace.fresh(280)==48);
  good.tick(300,true,[]{return std::optional<uint8_t>{1};});
  assert(!good.trace.active&&std::string(good.trace.status)=="nonstandby"&&good.trace.fresh(300)==255);
  auto count=reads;good.tick(320,true,read);assert(reads==count);
  Capture guard;guard.init(100,true,config);guard.tick(120,true,read);
  count=reads;guard.tick(140,false,read);guard.tick(160,true,read);
  assert(reads==count&&!guard.trace.active&&std::string(guard.trace.status)=="guard_lost");
  Capture clock;clock.init(100,true,config);clock.tick(90,true,read);
  assert(!clock.trace.active&&std::string(clock.trace.status)=="clock_fault");
  assert(good.snapshot(320).find("B127,1,nonstandby,")==0);
  assert(good.snapshot(320).find("??????")!=std::string::npos);
  std::cout<<"B127 input-only trace gate and freshness PASS\n";
}
