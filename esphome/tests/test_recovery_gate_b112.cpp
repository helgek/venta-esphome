#include "recovery_gate_b112.h"
#include <cassert>
#include <iostream>
using namespace esphome::venta_panel::recovery_b112;
struct Fake {
 Conditions c{true,true,true,true,true,true};uint32_t t=0;unsigned locked=0,verified=0,selected=0,restarted=0;
 bool image_ok=true,select_ok=true;
 Conditions conditions(){return c;}
 uint32_t now(){return t;}
 void lock_requests(){locked++;}
 bool verify_original(){verified++;return image_ok;}
 void reset_standby(){c.passive_off_stable=false;}
 bool select_verified_original(){selected++;return select_ok;}
 void restart(){restarted++;}
};
static void queue(Gate &g,Fake &p){g.tick(p);assert(g.state()==State::Ready);assert(!g.request("no"));assert(g.request("assembled-filled-stopped"));assert(!g.request("assembled-filled-stopped"));}
int main(){
 {Standby s;for(uint32_t t=0;t<=2000;t+=50)s.observe(0,t);assert(s.stable(2000));assert(!s.stable(2101));s.observe(0,2150);assert(!s.stable(2150));s.observe(1,2200);assert(!s.stable(2200));}
 {Gate g;Fake p;p.c.release_profile=false;g.tick(p);assert(!g.request("assembled-filled-stopped")&&p.selected==0);}
 {Gate g;Fake p;queue(g,p);p.c.passive_sample_off=false;g.tick(p);assert(g.state()==State::Failed&&p.verified==0&&p.selected==0);}
 {Gate g;Fake p;queue(g,p);p.image_ok=false;g.tick(p);assert(g.state()==State::Failed&&p.locked==1&&p.selected==0);}
 {Gate g;Fake p;queue(g,p);g.tick(p);assert(g.state()==State::Waiting&&p.selected==0);g.tick(p);assert(p.selected==0);p.c.passive_off_stable=true;p.t=2000;g.tick(p);assert(g.state()==State::Selected&&p.selected==1&&p.restarted==1);g.tick(p);assert(p.restarted==1);}
 {Gate g;Fake p;queue(g,p);g.tick(p);p.t=10001;g.tick(p);assert(g.state()==State::Failed&&p.selected==0);}
 {Gate g;Fake p;queue(g,p);g.tick(p);p.c.passive_sample_off=false;g.tick(p);assert(g.state()==State::Failed&&p.selected==0);}
 {Gate g;Fake p;queue(g,p);g.tick(p);p.c.passive_off_stable=true;p.select_ok=false;g.tick(p);assert(g.state()==State::Failed&&p.selected==1&&p.restarted==0);g.tick(p);assert(p.selected==1);}
 std::cout<<"B112: 8 new recovery authorization scenarios passed\n";
}
