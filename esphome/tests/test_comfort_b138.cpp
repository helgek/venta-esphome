// Switch-off timer, history, correction, key lock and the highest speed in Automatic.
#include "comfort_b138.h"
#include "entity_bridge_b108.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace comfort_b138;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
struct Fake {int begin=0,cancel=0,end=0;int s=0;void panel_begin(uint32_t){++begin;}void panel_cancel(uint32_t){++cancel;}void panel_end(uint8_t,int,uint32_t){++end;}void refresh(uint32_t){}int &state(){return s;}};
int main(){
  for(uint32_t t0:{0u,0xfff00000u}){OffTimer o;uint32_t t=t0;
    CHECK(!o.set(1,false,t)&&!o.set(-1,true,t)&&!o.set(13,true,t)&&!o.set(std::numeric_limits<float>::quiet_NaN(),true,t)&&o.left_minutes(t)==0);
    CHECK(o.set(1,true,t)&&o.left_minutes(t)==60&&o.hours()==1);CHECK(!o.tick(true,t+3599999)&&o.left_minutes(t+3599999)==1);CHECK(o.tick(true,t+3600000)&&!o.tick(true,t+3600001)&&o.hours()==0);
    CHECK(o.set(12,true,t)&&!o.tick(false,t+5)&&!o.tick(true,t+43200001u)); // switched off by hand: gone
    CHECK(o.set(2,true,t)&&o.set(0,true,t)&&!o.tick(true,t+9000000)&&o.left_minutes(t)==0);CHECK(o.set(.5f,true,t)&&o.left_minutes(t)==30);}
  {Correction c{-10,3};CHECK(c.rh(5)==0&&c.rh(50)==40&&c.celsius(20)==21.5f&&std::isnan(c.rh(std::numeric_limits<float>::quiet_NaN())));CHECK((Correction{10,0}.rh(95)==100));
   CHECK(Correction::valid(10,-10)&&!Correction::valid(11,0)&&!Correction::valid(0,-11));}
  for(uint32_t t0:{0u,0xffff0000u}){History h;uint32_t t=t0;CHECK(h.size()==0&&!h.get(0).known());
    for(int i=0;i<3000;++i){h.tick(i<1500?40.f:60.f,22.3f,i==10?2:1,t);t+=100;} // five minutes, half and half
    h.tick(60.f,22.3f,0,t);CHECK(h.size()==1);auto p=h.get(0);CHECK(p.rh()==50&&std::fabs(p.celsius()-22.25f)<.01f&&p.stage==2);
    for(int i=0;i<3000;++i){t+=100;h.tick(std::nullopt,std::nullopt,0,t);}CHECK(h.size()==2&&h.get(0).known());
    for(int i=0;i<3000;++i){t+=100;h.tick(std::nullopt,std::nullopt,0,t);}CHECK(h.size()==3&&!h.get(2).known()&&h.get(2).stage==0);
    t+=History::step_ms*3;h.tick(50.f,-3.f,0,t);CHECK(h.size()==6); // gap without samples stays a gap
    for(uint32_t i=0;i<400*300;++i){t+=1000;h.tick(float(i/300%100),20.f,0,t);}CHECK(h.size()==288);CHECK(std::fabs(h.get(287).rh()-99)<2&&h.age_ms(t)<History::step_ms);}
  {Fake f;const uint8_t P=0x17;
   {Keys k(f,Lock::Free,P);k.panel_begin(1);k.panel_end(0x22,0,2);CHECK(f.begin==1&&f.end==1&&!f.cancel);}
   {Keys k(f,Lock::PowerOnly,P);k.panel_begin(1);k.panel_end(0x22,0,2);CHECK(f.end==1&&f.cancel==1);k.panel_end(P,0,3);CHECK(f.end==2);}
   {Keys k(f,Lock::All,P);k.panel_end(P,0,3);k.panel_end(0x22,0,4);CHECK(f.end==2&&f.cancel==3);}}
  {using namespace esphome::venta_panel::integrated_b107;Runtime r;uint32_t t=1000;r.model(Model::Confirmed,t);CHECK(r.command(Command::AutoLimit,1,t)&&!r.command(Command::AutoLimit,0,t)&&!r.command(Command::AutoLimit,4,t));
   CHECK(r.command(Command::Target,70,t)&&r.command(Command::Automatic,0,t));unsigned top=0;
   auto run=[&](int n){unsigned m=0;for(int i=0;i<n;++i){t+=1000;r.temperature(22,t);r.humidity(30,t);r.tick(t);m=std::max(m,r.demand(t));}return m;};
   top=run(120);CHECK(top==1);CHECK(r.command(Command::AutoLimit,3,t));CHECK(run(120)==3);CHECK(r.command(Command::AutoLimit,2,t)&&r.demand(t)==2&&r.view(t).auto_limit==2);
   CHECK(r.command(Command::Stage,3,t)&&r.command(Command::Manual,0,t)&&r.demand(t)==3);} // only Automatic is limited
  std::puts("comfort_b138 PASS");
}
