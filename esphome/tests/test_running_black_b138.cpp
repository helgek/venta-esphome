// Black display in Manual and Auto: only by choice, wakes on touch, never hides a message.
#include "integrated_runtime_b107.h"
#include <cstdio>
#include <cstdlib>
using namespace esphome::venta_panel;using namespace integrated_b107;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
int main(){
  Runtime r;uint32_t t=1000;r.model(Model::Confirmed,t);r.init_sleep_display(SleepDisplay::Dimmed,t);
  auto lit=[&]{const auto v=r.view(t);bool any=false;for(auto x:v.display.payload)any|=x!=0;return any;};
  auto run=[&](uint32_t ms){for(uint32_t i=0;i<ms;i+=100){t+=100;r.tick(t);}};
  for(auto mode:{Command::Manual,Command::Automatic}){
    CHECK(r.command(Command::RunningBlack,0,t)&&r.command(mode,0,t));run(60000);CHECK(lit()); // off by default
    CHECK(r.command(Command::RunningBlack,1,t)&&r.view(t).running_black);CHECK(lit());run(14000);CHECK(lit());run(1200);CHECK(!lit());
    // the first touch only wakes, the second one acts
    const auto m=r.view(t).settings.mode;r.touch_begin(t);CHECK(lit());t+=60;CHECK(!r.touch_end(0x17,protocol::Gesture::Short,t)&&r.view(t).settings.mode==m);run(5000);CHECK(lit());run(11000);CHECK(!lit());
    // switching off and on again starts visibly
    r.command(Command::Off,0,t);CHECK(lit());run(60000);CHECK(lit());CHECK(r.command(mode,0,t)&&lit());run(16000);CHECK(!lit());
    // sleep mode keeps its own choice
    CHECK(r.command(Command::Sleep,0,t));run(30000);CHECK(lit());CHECK(r.command(mode,0,t)&&lit());run(16000);CHECK(!lit());
    // hotspot keeps the display on
    r.connected_symbol_steady(true);r.network(true,false,false,true,t);run(30000);CHECK(lit());r.network(true,true,true,false,t);run(16000);CHECK(!lit());
    CHECK(r.command(Command::RunningBlack,0,t)&&lit());
  }
  std::puts("running_black_b138 PASS");
}
