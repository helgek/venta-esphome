// Counters of the manufacturer firmware: synthetic file system, damage at every byte, merging.
#include "venta_counters_b138.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace venta_counters_b138;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
using Image=std::vector<uint8_t>;
static void put(Image &f,uint32_t head,uint32_t data,uint32_t op,uint16_t sv,bool deleted){
  uint8_t *h=&f[head*page];const uint8_t a[]={1,0x80,0,0,uint8_t(deleted?0x78:0xf8),0xff,0xff,0xff,16,0,0,0,1,'/','e','e','d','a','t'};
  std::memcpy(h,a,sizeof(a));std::memset(h+19,0,26);std::memset(h+45,7,4);h[49]=uint8_t(data);h[50]=0;
  const uint8_t d[]={1,0,0,0,uint8_t(deleted?0x7c:0xfc),0,1,2,45,0,0,uint8_t(sv),uint8_t(sv>>8),uint8_t(op),uint8_t(op>>8),uint8_t(op>>16),uint8_t(op>>24),2,10,0,0};
  std::memcpy(&f[data*page],d,sizeof(d));
}
static std::optional<Counters> get(const Image &f){
  return read([&](uint32_t at,uint8_t *out,size_t n){CHECK(at+n<=f.size());std::memcpy(out,&f[at],n);return true;},uint32_t(f.size()));
}
int main(){
  Image f(32768,0xff);CHECK(!get(f));
  put(f,2,3,98000,700,true);put(f,5,6,98331,1018,true);CHECK(!get(f));
  put(f,11,12,98332,1019,false);auto c=get(f);CHECK(c&&c->operation==98332&&c->service==1019);
  for(uint32_t p:{11u,12u})for(uint32_t i=0;i<256;++i)for(int b=0;b<8;++b){auto g=f;g[p*page+i]^=uint8_t(1<<b);get(g);} // never reads outside
  {auto g=f;put(g,20,21,5,5,false);CHECK(!get(g));} // two files: unclear
  {auto g=f;g[12*page+4]=0xff;CHECK(!get(g));}{auto g=f;g[11*page+49]=200;CHECK(!get(g));}{auto g=f;g[12*page+8]=71;CHECK(!get(g));}
  CHECK(!read([](uint32_t,uint8_t*,size_t){return false;},32768)&&!read([](uint32_t,uint8_t*,size_t){return true;},1000));
  auto m=merge(0,0,0,{98332,1019});CHECK(m.operation==98332&&m.service==1019&&m.seen==98332); // first start
  m=merge(98335,1022,98332,{98332,1019});CHECK(m.operation==98335&&m.service==1022&&m.seen==98332); // nothing new
  m=merge(98335,1022,98332,{98342,1029});CHECK(m.operation==98345&&m.service==1032&&m.seen==98342); // ten more
  m=merge(98335,1022,98332,{98342,4});CHECK(m.operation==98345&&m.service==4); // cleaned meanwhile
  m=merge(98335,2,98332,{98342,1029});CHECK(m.service==12); // cleaned under this firmware
  m=merge(500,2010,400,{460,2016});CHECK(m.service==service_max);
  m=merge(9000,50,8000,{100,3});CHECK(m.operation==9000&&m.service==50&&m.seen==100); // older backup restored
  std::puts("venta_counters_b138 PASS");
}
