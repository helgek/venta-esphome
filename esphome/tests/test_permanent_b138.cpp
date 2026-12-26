// Settings store with a power cut at every single step, start decision, health and key hold.
#include "store_b138.h"
#include "start_guard_b138.h"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>
using namespace venta_b138;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
struct Cut{};
// Programming only clears bits, erasing sets them. A cut leaves the byte or block half done.
struct Flash {
  std::vector<uint8_t> d=std::vector<uint8_t>(area_size,0xff);long budget=-1;std::mt19937 rnd{5};int erases=0,programs=0;long bad=-1;bool refuse=false;
  bool step(){if(budget<0)return true;return budget--!=0;}
  bool read(uint32_t o,uint8_t *p,size_t n){CHECK(o+n<=d.size());std::memcpy(p,&d[o],n);return true;}
  bool program(uint32_t o,const uint8_t *p,size_t n){
    CHECK(o+n<=d.size());if(refuse)return false;++programs;
    for(size_t i=0;i<n;++i){CHECK(d[o+i]==0xff);if(!step()){budget=-1;d[o+i]&=uint8_t(p[i]|rnd());throw Cut{};}d[o+i]&=p[i];if(long(o+i)==bad)d[o+i]&=0x55;}
    return true;
  }
  bool erase(uint32_t o){
    CHECK(o<area_size&&o%block_size==0);if(refuse)return false;++erases;
    for(uint32_t i=0;i<block_size;++i){if(i%64==0&&!step()){budget=-1;for(uint32_t k=0;k<block_size;++k)d[o+k]|=uint8_t(rnd()&rnd());throw Cut{};}d[o+i]=0xff;}
    return true;
  }
};
using S_=Store<Flash>;
static bool ready(S_ &t){for(int i=0;i<6;++i){const auto r=t.prepare();if(r!=S_::Prepare::Again)return r==S_::Prepare::Done;}return false;}
static Settings make(unsigned i){
  Settings s;s.stage=uint8_t(1+i%3);s.target=uint8_t(30+i%41);s.remembered=uint8_t(1+i/3%3);s.brightness=uint8_t(i%11);s.sleep_display=uint8_t(i%3);s.restart_minutes=uint8_t(1+i%60);
  s.dim=i&1;s.restart=i&2;s.resume_power=i&4;s.was_on=i&8;s.model_confirmed=i&16;s.overwrite=uint8_t(i%3);s.running_black=i&32;s.service=0x5653010e00000000ull+i;s.good_build=i*977;s.operation=i*31;s.seen=i*7;s.wifi_chosen=i%7==0;s.auto_limit=uint8_t(1+i%3);s.key_lock=uint8_t(i%5%3);s.stay=uint8_t(i%3);s.gave_up=i%7==3;if(i%4)s.api_key.fill(uint8_t(i));s.fix_humidity=int8_t(i%21-10);s.fix_temperature=int8_t(10-i%21);if(i%3==0&&!s.ssid.empty())s.address={0xc0a80002u+i%200,0xffffff00u,0xc0a80001u,0x08080808u};
  if(i%4)s.access=std::string(8+i%56,char('a'+i%26));
  if(i%5){s.ssid=std::string(1+i%32,char('A'+i%26));s.key=std::string(i%65,'k');}
  return s;
}
int main(){
  for(unsigned i=0;i<3000;++i){const auto s=make(i);CHECK(valid(s));const auto e=decode(encode(s,i));CHECK(e&&e->settings==s&&e->generation==i);}
  // every single flipped bit is noticed
  {const auto r=encode(make(77),9);for(size_t b=0;b<record_size*8;++b){auto x=r;x[b/8]^=uint8_t(1<<b%8);CHECK(!decode(x));}}
  {Settings s;s.key="secret";CHECK(!valid(s));s={};s.target=33;CHECK(valid(s));s.target=71;CHECK(!valid(s));s={};s.access="short";CHECK(!valid(s));Flash f;Store<Flash> t(f);CHECK(t.save(s)==Save::Invalid&&!f.programs);}
  // ordinary life: nothing written without a change, erasing only when asked
  {Flash f;Store<Flash> t(f);CHECK(!t.load());int need=0;
   for(unsigned i=0;i<200;++i){auto r=t.save(make(i));if(r==Save::NeedsErase){++need;CHECK(*Store<Flash>(f).load()==make(i-1));CHECK(ready(t));r=t.save(make(i));}
     CHECK(r==Save::Saved&&t.save(make(i))==Save::Unchanged);CHECK(*Store<Flash>(f).load()==make(i));}
   CHECK(need>0&&f.erases==3*need&&f.programs==200);CHECK(t.forget()&&!Store<Flash>(f).load());}
  // prepared in time: 48 more changes always fit without erasing
  {Flash f;Store<Flash> t(f);for(unsigned i=0;i<500;++i){CHECK(ready(t));for(unsigned k=0;k<48;++k)CHECK(t.save(make(i*48+k))==Save::Saved);}}
  // generation overflow, damaged cells, refusing flash
  {Flash f;auto r=encode(make(1),0xffffffffu);std::memcpy(f.d.data(),r.data(),r.size());Store<Flash> t(f);CHECK(*t.load()==make(1)&&t.save(make(2))==Save::Saved&&*Store<Flash>(f).load()==make(2));}
  {Flash f;Store<Flash> t(f);t.save(make(1));f.bad=record_size+20;CHECK(t.save(make(3))==Save::Saved&&*Store<Flash>(f).load()==make(3));f.refuse=true;CHECK(t.save(make(4))==Save::Failed&&*Store<Flash>(f).load()==make(3));}
  // foreign content (rest of an older program) is neither read as settings nor overwritten unerased
  {Flash f;for(auto &b:f.d)b=uint8_t(f.rnd());Store<Flash> t(f);CHECK(!t.load()&&t.save(make(1))==Save::NeedsErase&&ready(t)&&t.save(make(1))==Save::Saved);}
  // power cut at every byte written and every step erased, twice in a row
  long cuts=0;
  for(long at=0;;at+=at<18000?1:23){Flash f;Settings last,next;bool any=false,cut=false;
    for(int round=0;round<2;++round){Store<Flash> t(f);const auto l=t.load();CHECK(!any||(l&&(*l==last||*l==next)));if(l){last=*l;any=true;}
      if(round==0)f.budget=at;else f.budget=long(f.rnd()%900);
      try{for(unsigned i=0;i<70;++i){next=make(round*100+i+1);auto r=t.save(next);if(r==Save::NeedsErase){CHECK(ready(t));r=t.save(next);}CHECK(r==Save::Saved);last=next;any=true;}}catch(Cut&){cut=true;++cuts;}
      f.budget=-1;}
    Store<Flash> t(f);const auto l=t.load();CHECK(!any||(l&&(*l==last||*l==next)));CHECK(ready(t)&&t.save(make(999))==Save::Saved&&*Store<Flash>(f).load()==make(999));
    if(!cut||at>30000)break;}
  CHECK(cuts>9000);
  // which firmware starts
  {CrashCount c{0x12345678,99,7};CHECK(c.get()==0&&start(Reset::PowerOn,c,true)==Start::Normal&&start(Reset::PowerOn,c,false)==Start::Guarded);
   CHECK(start(Reset::Crash,c,true)==Start::Guarded&&start(Reset::Crash,c,true)==Start::Guarded&&start(Reset::Crash,c,true)==Start::GiveUp);
   CHECK(start(Reset::Software,c,true)==Start::Normal&&c.get()==0);start(Reset::Crash,c,true);start(Reset::Crash,c,true);CHECK(start(Reset::PowerOn,c,true)==Start::Normal&&start(Reset::Crash,c,true)==Start::Guarded);}
  {Health h;uint32_t t=0xfffffff0u;for(int i=0;i<590;++i)CHECK(!h.tick(true,t+=100));CHECK(!h.tick(false,t+=100));int n=0,m=0;for(int i=0;i<7000;++i){n+=h.tick(true,t+=100);m+=h.calm(t);}CHECK(n==1&&m==1&&h.healthy());}
  {using P=PowerHold::Phase;PowerHold h;uint32_t t=0xffffff00u;auto hold=[&](uint32_t ms){P p=P::None;int fires=0;for(uint32_t i=0;i<ms;i+=20){p=h.tick(true,t+=20);fires+=p==P::Fire;}return std::pair<P,int>{p,fires};};
   CHECK((hold(4900)==std::pair<P,int>{P::Holding,0}));CHECK(h.tick(false,t+=20)==P::None);CHECK((hold(9900)==std::pair<P,int>{P::Warning,0}));h.tick(false,t+=20);CHECK(hold(30000).second==1);h.tick(false,t+=20);CHECK(hold(10100).second==1);}
  std::printf("permanent_b138 PASS (%ld power cuts)\n",cuts);
}
