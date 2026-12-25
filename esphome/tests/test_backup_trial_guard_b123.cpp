#include "backup_trial_guard_b123.h"
#include <cassert>
#include <iostream>
using esphome::venta_panel::backup_trial_b123::Gate;
static void samples(Gate &g,uint32_t first,uint32_t duration){
  for(uint32_t offset=0;offset<=duration;offset+=50)g.sample(uint8_t(0),first+offset);
}
int main(){
  Gate g;
  assert(!g.ready(0,true,300000,true));
  g.storage(true,100);
  samples(g,100,1950);
  assert(!g.ready(2050,true,298000,true));
  g.sample(0,2100);
  assert(g.ready(2100,true,298000,true));
  assert(!g.ready(2100,false,298000,true));
  assert(!g.ready(2100,true,14999,true));
  assert(g.ready(2100,true,15000,true));
  assert(!g.ready(2100,true,298000,false));
  assert(!g.ready(2601,true,297000,true));
  g.sample(0,2601);
  assert(!g.ready(2601,true,297000,true));
  samples(g,2601,2000);
  assert(g.ready(4601,true,295000,true));
  g.sample(std::nullopt,4651);
  assert(!g.ready(4651,true,295000,true));
  samples(g,4701,2000);
  assert(g.ready(6701,true,293000,true));
  g.sample(16,6751);
  samples(g,6801,2000);
  g.storage(true,8801);
  assert(!g.ready(8801,true,291000,true));
  Gate h;
  h.storage(true,100);
  samples(h,28000,2000);
  assert(h.ready(30000,true,270000,true));
  samples(h,30050,100);
  assert(!h.ready(30150,true,270000,true));
  h.storage(true,30150);
  assert(h.ready(30150,true,270000,true));
  h.storage(false,30200);
  h.storage(true,30250);
  assert(!h.ready(30250,true,270000,true));
  Gate wrap;
  wrap.storage(true,0xfffffb00u);
  samples(wrap,0xfffffb00u,2000);
  assert(wrap.ready(0xfffffb00u+2000u,true,290000,true));
  std::cout<<"Passive trial guard: PASS\n";
}
