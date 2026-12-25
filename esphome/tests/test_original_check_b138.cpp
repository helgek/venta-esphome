// Backup check with invented data in every chunk size, plus damaged, foreign and cut files.
#include "original_check_b138.h"
#include "venta_backup_export.h"
#include "recovery_image_b136.h"
#include <cstdio>
#include <cstdlib>
#include <random>
using namespace venta_b138;using V=Verdict;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
using Bytes=std::vector<uint8_t>;
struct Dev{Bytes f;bool ok=true;bool read(uint32_t a,uint8_t *p,size_t n){CHECK(a+n<=f.size()&&n<=512);std::memcpy(p,&f[a],n);return ok;}};
struct Sha{bool start(){return true;}bool update(const uint8_t*,size_t){return true;}bool finish(uint8_t *d){std::memset(d,7,32);return true;}};
static const std::array<uint8_t,6> mine{2,1,1,1,1,1},foreign{2,1,1,1,1,9};
static void page(uint8_t *g,const char *key,const std::array<uint8_t,6> &m){
  namespace w=esphome::venta_panel::wifi_import_b136;auto put=[](uint8_t *p,uint32_t v){for(int i=0;i<4;++i)p[i]=uint8_t(v>>(8*i));};
  std::memset(g,0xff,4096);put(g,0xfffffffe);put(g+4,1);put(g+28,w::crc(g+4,24));g[32]=0xfa;
  uint8_t *e=g+64;e[0]=2;e[1]=0x42;e[2]=2;e[3]=0;std::memset(e+8,0,16);std::strcpy(reinterpret_cast<char*>(e+8),key);
  std::memcpy(e+32,m.data(),6);std::memset(e+24,0xff,8);e[24]=6;e[25]=0;put(e+28,w::crc(e+32,6));put(e+4,w::crc(e+8,24,w::crc(e,4)));
}
static Bytes zip(Bytes &f,venta_backup::recovery_b136::Kind k){
  Bytes o;auto rd=[&](uint32_t a,uint8_t *p,size_t n){std::memcpy(p,&f[a],n);return true;};auto sink=[&](const uint8_t *p,size_t n){o.insert(o.end(),p,p+n);return true;};auto yes=[]{return true;};
  CHECK(venta_backup::recovery_b136::stream<Sha>(k,rd,sink,yes)==venta_backup::Result::ok);return o;
}
static V run(Dev &d,const Bytes &x,size_t step,bool *used=nullptr){OriginalCheck<Dev> c(d,mine);for(size_t i=0;i<x.size()&&c.feed(&x[i],std::min(step,x.size()-i));i+=step){}if(used)*used=c.settings();return c.result();}
int main(){
  std::mt19937 r{3};Dev d;d.f.resize(0x400000);for(auto &b:d.f)b=uint8_t(r());page(&d.f[0x9000],"sta.mac",mine);std::memset(&d.f[0xa000],0xff,0x4000);
  using K=venta_backup::recovery_b136::Kind;const auto priv=zip(d.f,K::retain_settings),reset=zip(d.f,K::reset_settings);bool u=false;
  for(size_t s:{1u,7u,1000u,1024u,1460u,4096u,70000u}){if(s==1)continue;CHECK(run(d,priv,s,&u)==V::Good&&u);CHECK(run(d,reset,s,&u)==V::Good&&!u);}
  Bytes raw(priv.begin()+30+21,priv.begin()+30+21+0x400000);CHECK(run(d,raw,1460)==V::Good);CHECK(run(d,raw,3)==V::Good);
  // settings on the device may have changed since the backup, the program not
  {Dev n=d;for(uint32_t a=0x9000;a<0xe000;++a)n.f[a]=uint8_t(r());for(uint32_t a=0x3d0000;a<0x400000;++a)n.f[a]=1;for(uint32_t a=0x1f0000;a<0x3d0000;++a)n.f[a]=2;CHECK(run(n,priv,1024)==V::Good);}
  for(uint32_t a:{0x1000u,0x8fffu,0x10000u,0x123456u,0x1effffu}){auto x=raw;x[a]^=1;CHECK(run(d,x,1460)==V::NotOriginal);}
  {auto x=priv;x[51+0x3d0100]^=1;CHECK(run(d,x,1460)==V::Damaged);}
  {Dev n=d;page(&n.f[0x9000],"sta.mac",foreign);CHECK(run(d,zip(n.f,K::retain_settings),1460)==V::OtherDevice);page(&n.f[0xa000],"cal_mac",mine);CHECK(run(d,zip(n.f,K::retain_settings),1460)==V::OtherDevice);
   page(&n.f[0x9000],"cal_mac",mine);CHECK(run(d,zip(n.f,K::retain_settings),1460)==V::Good);page(&n.f[0x9000],"other",mine);page(&n.f[0xa000],"other",mine);CHECK(run(d,zip(n.f,K::retain_settings),1460)==V::NoOwner);}
  {Dev n=d;page(&n.f[0x9000],"other",mine);CHECK(run(n,zip(n.f,K::retain_settings),1460)==V::Good);} // the very same settings
  for(size_t n:{size_t(0),size_t(3),size_t(29),size_t(60),size_t(0x200000),size_t(0x400000)}){Bytes x(priv.begin(),priv.begin()+long(n));CHECK(run(d,x,1000)==V::Incomplete);}
  {auto x=priv;x[8]=8;CHECK(run(d,x,1000)==V::Compressed);x=priv;std::memcpy(&x[30],"venta-original-app.zi",21);CHECK(run(d,x,1000)==V::ProgramOnly);std::memcpy(&x[30],"something-else-here.x",21);CHECK(run(d,x,1000)==V::Format);}
  {Bytes x(5000,'P');CHECK(run(d,x,1000)==V::NotOriginal);x[1]='K';x[2]=3;x[3]=4;x[8]=x[9]=x[6]=0;x[26]=x[27]=0xff;CHECK(run(d,x,1000)==V::Format);}
  d.ok=false;CHECK(run(d,priv,1000)==V::ReadError);
  std::puts("original_check_b138 PASS");
}
