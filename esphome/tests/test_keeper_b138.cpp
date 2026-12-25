// When settings are written: only after a change, never erased while the fan turns.
#include "keeper_b138.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace venta_b138;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
struct Flash{std::vector<uint8_t> d=std::vector<uint8_t>(area_size,0xff);int w=0,e=0;bool still=true,broken=false;
  bool read(uint32_t o,uint8_t *p,size_t n){std::memcpy(p,&d[o],n);return true;}
  bool program(uint32_t o,const uint8_t *p,size_t n){if(broken)return false;++w;for(size_t i=0;i<n;++i)d[o+i]&=p[i];return true;}
  bool erase(uint32_t o){CHECK(still);if(broken)return false;++e;std::fill(d.begin()+o,d.begin()+o+block_size,0xff);return true;}};
int main(){
  Flash f;Keeper<Flash> k(f);Settings s;uint32_t t=0xffffff00u;
  auto run=[&](uint32_t ms,bool still){f.still=still;for(uint32_t i=0;i<ms;i+=20)k.tick(s,still,t+=20);};
  run(5000,true);CHECK(!f.w);k.load(true);run(5000,true);CHECK(f.w==1&&!k.pending());run(100000,true);CHECK(f.w==1&&!f.e);
  // a slider moved for a while is written once
  for(int i=0;i<30;++i){s.target=uint8_t(30+5*(i%9));run(200,true);}CHECK(f.w==1&&k.pending());run(3100,true);CHECK(f.w==2);
  // cleaning timer: every 12 hours, at once when it was restarted
  s.service=71;run(5000,false);CHECK(f.w==2);s.service=72;run(5000,false);CHECK(f.w==3);s.service=100;s.stage=2;run(5000,false);CHECK(f.w==4&&k.kept().service==100);s.service=0;run(5000,false);CHECK(f.w==5);
  // running without a break: at least 48 changes fit, later ones wait for the next standstill
  run(5000,true);int n=0;for(int i=0;i<90;++i){s.brightness=uint8_t(i%11);const int before=f.w;run(3200,false);n+=f.w!=before;}CHECK(n>=48&&n<90&&k.pending()&&!k.failed());
  s.brightness=7;run(8000,true);CHECK(!k.pending());{Flash g=f;Keeper<Flash> q(g);CHECK(q.load(true)->brightness==7);}
  // counters: hourly at standstill, twice a day while running
  {s.service=s.operation=0;run(8000,true);const int w=f.w;s.service=s.operation=5;run(5000,true);CHECK(f.w==w);s.operation=6;run(5000,true);CHECK(f.w==w+1);s.operation=77;run(5000,false);CHECK(f.w==w+1);s.operation=78;run(5000,false);CHECK(f.w==w+2);}
  // decisions at once, broken memory reported, nothing after erasing
  s.overwrite=1;CHECK(k.now(s,true,t)&&k.kept().overwrite==1);
  f.broken=true;s.stage=3;run(5000,true);CHECK(k.failed()&&!k.now(s,true,t));f.broken=false;run(31000,true);CHECK(!k.failed()&&k.kept().stage==3);
  CHECK(k.forget());const int w=f.w;s.stage=1;run(9000,true);CHECK(f.w==w&&!k.now(s,true,t));{Keeper<Flash> q(f);CHECK(!q.load(true));CHECK(!q.load(false)&&!q.usable());}
  std::puts("keeper_b138 PASS");
}
