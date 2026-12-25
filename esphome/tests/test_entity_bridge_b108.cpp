#include "entity_bridge_b108.h"
#include <cassert>
#include <iostream>
using namespace esphome::venta_panel;
using namespace entity_b108;
static void obs(Bridge&b,uint64_t id,uint32_t now,bool event=false,Evidence w=Evidence::Unknown,Evidence e=Evidence::Unknown,uint8_t mask=0){b.observation({{id,now,mask,w,e,true,true,false},event,Error::None},now);}
static Bridge confirmed(){Bridge b;b.model(Model::Confirmed,10);return b;}
int main(){
 static_assert(!Bridge::actuator_enabled());
 {Bridge b;assert(b.state().view.model==Model::Unknown);assert(!b.mode("Manual",1));assert(b.state().result==Result::ModelUnconfirmed);assert(!b.target(55,2));assert(!b.auto_dim(true,3));assert(b.off(4));assert(b.state().result==Result::Accepted);assert(b.state().view.settings.mode==Mode::Off);}
 {auto b=confirmed();assert(b.target(55,11));assert(b.manual_stage(3,12));assert(b.sleep_brightness(0,13));assert(b.state().view.settings.target==55&&b.state().view.settings.stage==3&&b.state().view.settings.brightness==0);for(float x:{NAN,INFINITY,-INFINITY,-100.f,50.5f,71.f,10000000000.f}){assert(!b.target(x,14));assert(b.state().view.settings.target==55);}assert(!b.manual_stage(2.5f,15));assert(!b.sleep_brightness(-1,15));assert(!b.mode("On",16));assert(b.state().result==Result::Invalid);}
 {auto b=confirmed();assert(b.mode("Manual",11));obs(b,1,12);assert(b.state().observed_stage()==0);assert(b.manual_stage(3,13));b.climate(22,45,14);b.climate(22,45,15);b.climate(22,45,16);assert(b.state().hypothetical_stage()==3&&b.state().observed_stage()==0);b.refresh(200);assert(std::isnan(b.state().observed_stage()));b.refresh(10000);assert(std::isnan(b.state().humidity())&&std::isnan(b.state().hypothetical_stage()));}
 {auto b=confirmed();assert(b.mode("Manual",11));b.panel_begin(12);assert(b.panel_end(0x0d,protocol::Gesture::Short,13));assert(b.state().view.settings.stage==2);assert(b.mode("Sleep",14));assert(b.state().view.settings.stage==1);assert(b.auto_dim(true,15));b.refresh(3015);assert(b.state().view.display.dark);b.panel_begin(3016);assert(!b.panel_end(0x17,protocol::Gesture::Short,3017));assert(b.state().view.settings.mode==Mode::Sleep&&!b.state().view.display.dark);assert(b.off(3018));assert(b.state().view.settings.mode==Mode::Off);}
 {auto b=confirmed();b.mode("Manual",11);obs(b,1,20,true);assert(b.state().view.water_latched);assert(!b.mode("Sleep",21));assert(b.state().result==Result::Inhibited);assert(b.state().view.settings.mode==Mode::Manual);for(unsigned i=2;i<=5;++i)obs(b,i,10+i*10);assert(b.state().view.water_latched);assert(b.off(61));for(unsigned i=6;i<=8;++i)obs(b,i,10+i*10,false,Evidence::Clear,Evidence::Clear);assert(!b.state().view.water_latched&&b.state().view.settings.mode==Mode::Off);}
 {auto b=confirmed();b.network(true,true,true,false,11);assert(b.state().view.network==network_display::State::Subscribed);b.model(Model::Unsupported,12);assert(!b.service_reset(13));assert(b.off(14));assert(b.state().payload_hex().size()==10);}
 {auto b=confirmed();b.refresh(14u*86400000u+10);assert(b.state().view.service_due);assert(b.service_reset(14u*86400000u+11));assert(!b.state().view.service_due);assert(b.state().service_days()==14.f);}
 std::cout<<"B108: 7 entity bridge scenarios passed\n";
}
