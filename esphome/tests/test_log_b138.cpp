// Log copy for the web page: order, limits, secrets, long and multi-line messages.
#include "log_b138.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace venta_log_b138;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
static std::vector<Line> all(const Ring &r,uint32_t from=0){std::vector<Line> v;Line l;while(r.after(from,l)){from=l.number;v.push_back(l);}return v;}
int main(){
  {Ring r;CHECK(all(r).empty()&&r.newest()==0);
   r.add(Info,"wifi","\033[0;32m[I][wifi:12]: Connected\033[0m",1500);auto v=all(r);
   CHECK(v.size()==1&&v[0].view()=="wifi: Connected"&&v[0].second==1&&v[0].level==Info);
   r.add(Error,nullptr,"plain",2000);r.add(0,"x","no",2000);r.add(6,"x","verbose",2000);r.add(Info,"x",nullptr,2000);r.add(Info,"x","",2000);
   v=all(r,1);CHECK(v.size()==1&&v[0].view()=="plain"&&v[0].number==2);CHECK(all(r,2).empty());CHECK(all(r,99).size()==2);
   r.add(Config,"app","[C][app:1]: a\n  b: 1\n\nlast",3000);v=all(r,2);CHECK(v.size()==3&&v[1].view()=="app:   b: 1"&&v[2].view()=="app: last");
   r.add(Info,"wifi","  Password: \033[8m'geheim'\033[28m ok",3000);v=all(r,5);CHECK(v.size()==1&&v[0].view()=="wifi:   Password:  ok");
   r.add(Info,"wifi","\033[8mgeheim",3000);CHECK(all(r,6).empty());r.add(Info,"wifi","kaputt \033[8",3000);CHECK(all(r,6)[0].view()=="wifi: kaputt ");}
  {Ring r;for(int i=0;i<1000;++i)r.add(Debug,"t",std::to_string(i).c_str(),uint32_t(i)*1000);auto v=all(r);CHECK(v.size()==Ring::lines&&v.back().view()=="t: 999"&&v.front().view()=="t: "+std::to_string(1000-Ring::lines)&&v.back().second==999);}
  {Ring r;std::string u;for(int i=0;i<200;++i)u+="ä";for(int shift=0;shift<3;++shift){r.add(Info,"abc",(std::string(size_t(shift),'x')+u).c_str(),0);}
   for(auto &l:all(r)){const auto s=l.view();CHECK(s.size()<=118&&s.substr(s.size()-3)=="...");CHECK((uint8_t(s[s.size()-4])&0xc0)==0x80&&uint8_t(s[s.size()-5])==0xc3);}}
  {Ring r;r.add(Info,"t","a",0xfffffc00u);r.add(Info,"t","b",0x00000800u);auto v=all(r);CHECK(v[1].second-v[0].second==3);} // counter wrap
  { // a page that has just been opened gets the last lines once, in the form it understands
   Ring r;Line l;Replay p;p.start(r.newest(),0);CHECK(!p.next(r,l,9000));
   for(int i=1;i<=60;++i)r.add(Info,"venta",("n "+std::to_string(i)).c_str(),uint32_t(i)*1000);
   p.start(r.newest(),100);CHECK(!p.next(r,l,1599));std::vector<Line> v;while(p.next(r,l,1600)){v.push_back(l);r.add(Info,"venta","new",70000);}
   CHECK(v.size()==40&&v.front().view()=="venta: n 21"&&v.back().view()=="venta: n 60"&&!p.next(r,l,9999));
   CHECK(again(v.back(),65)=="\033[0;32m[I][venta:0]: (5 s ago) n 60\033[0m");
   CHECK(again(v.back(),660).find("(10 min ago)")!=std::string::npos&&again(v.back(),9000).find("(2 h ago)")!=std::string::npos&&again(v.back(),1).find("(0 s ago)")!=std::string::npos);
   Line plain;plain.level=9;CHECK(again(plain,0)=="\033[0;37m[?][venta:0]: (0 s ago) \033[0m");}
  std::puts("log_b138 PASS");
}
