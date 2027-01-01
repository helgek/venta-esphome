// Restoring the original from a backup file with a power cut at every erase and write step.
#include "original_restore_b138.h"
#include <cstdio>
#include <cstdlib>
#include <random>
using namespace venta_b138;using V=Verdict;using Bytes=std::vector<uint8_t>;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
struct Cut{};
struct Slot{
  Bytes d,want;bool selected=false,elsewhere=true;long budget=-1;long steps=0;long bad=-1;
  void step(){++steps;if(budget>=0&&budget--==0){budget=-1;throw Cut{};}}
  bool running_elsewhere(){return elsewhere;}
  bool erase(uint32_t o){CHECK(o%4096==0&&o<d.size());try{step();}catch(Cut&){for(int i=0;i<4096;i+=3)d[o+i]=0xff;throw;}std::fill(d.begin()+o,d.begin()+o+4096,0xff);return true;}
  bool program(uint32_t o,const uint8_t *p,size_t n){try{step();}catch(Cut&){for(size_t i=0;i<n/2;++i)d[o+i]&=p[i];throw;}for(size_t i=0;i<n;++i){CHECK(d[o+i]==0xff);d[o+i]&=p[i];}if(bad>=0&&uint32_t(bad)==o)d[o+9]^=1;return true;}
  bool read(uint32_t o,uint8_t *p,size_t n){std::memcpy(p,&d[o],n);return true;}
  bool expected(const uint8_t *p,size_t n){return n==4096&&!std::memcmp(p,want.data(),n);}
  bool is_original(){return d==want;}
  bool select(){step();CHECK(d==want);selected=true;return true;} // never before the slot is complete
  bool startable()const{return d[0]==0xe9;}
};
static V run(Slot &s,const Bytes &x,size_t n){OriginalRestore<Slot> r(s);for(size_t i=0;i<x.size()&&r.feed(&x[i],std::min(n,x.size()-i));i+=n){}return r.result();}
int main(){
  std::mt19937 g{4};Bytes file(image_size);for(auto &b:file)b=uint8_t(g());file[program_at]=0xe9;
  const Bytes want(file.begin()+program_at,file.begin()+program_end_at);Bytes other(want.size());for(auto &b:other)b=uint8_t(g());other[0]=0xe9;
  auto fresh=[&]{Slot s;s.d=other;s.want=want;return s;};
  long steps;{auto s=fresh();CHECK(run(s,file,2048)==V::Good&&s.selected&&s.d==want);steps=s.steps;CHECK(run(s,file,1460)==V::Good);}
  for(long at=0;at<steps;at+=at<20||at>steps-20?1:97){auto s=fresh();s.budget=at;bool cut=false;try{run(s,file,4096);}catch(Cut&){cut=true;}CHECK(cut&&!s.selected);if(at>=1&&at<steps-3)CHECK(!s.startable()||s.d[0]!=0xe9||at==0);CHECK(run(s,file,4096)==V::Good&&s.selected);}
  {auto s=fresh();s.elsewhere=false;CHECK(run(s,file,4096)==V::ReadError&&s.d==other&&!s.steps);} // never the running program
  {auto s=fresh();auto x=file;x[program_at]=0;CHECK(run(s,x,4096)==V::NotOriginal&&s.d==other&&!s.selected);}
  {auto s=fresh();auto x=file;x[program_at+200]^=1;CHECK(run(s,x,4096)==V::NotOriginal&&s.d==other&&!s.steps);} // another version: nothing changed
  {auto s=fresh();auto x=file;x[0x90000]^=1;CHECK(run(s,x,4096)==V::NotOriginal&&!s.selected&&!s.startable());}
  {auto s=fresh();Bytes x(file.begin(),file.begin()+0x180000);CHECK(run(s,x,4096)==V::Incomplete&&!s.selected&&!s.startable());}
  {auto s=fresh();s.bad=0x40000;CHECK(run(s,file,4096)==V::ReadError&&!s.selected);}
  std::printf("original_restore_b138 PASS (%ld steps)\n",steps);
}
