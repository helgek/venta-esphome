#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
// The last log lines for the web page, in fixed memory. Nothing is written to flash. Host-testable.
// The same lines go to the ESPHome dashboard and to Home Assistant; this is only a copy.
namespace venta_log_b138 {
enum Level:uint8_t {Error=1,Warning=2,Info=3,Config=4,Debug=5};
struct Line {uint32_t number=0,second=0;uint8_t level=0,size=0;std::array<char,118> text{};std::string_view view()const{return {text.data(),size};}};
class Ring {
 public:
  static constexpr uint32_t lines=72;
  // message as handed out by ESPHome: colour codes, "[I][tag:12]: text", possibly several lines
  void add(uint8_t level,const char *tag,const char *message,uint32_t ms){
    if(!message||!level||level>Debug)return;
    std::string_view m(message);const auto head=m.find("]: ");
    if(head!=std::string_view::npos&&head<100&&m.find('[')<head)m.remove_prefix(head+3);
    std::lock_guard<std::mutex> l(mutex_);
    seconds(ms);
    while(true){
      const auto e=m.find('\n');one(level,tag?tag:"",m.substr(0,e));
      if(e==std::string_view::npos)break;
      m.remove_prefix(e+1);
    }
  }
  uint32_t newest()const{std::lock_guard<std::mutex> l(mutex_);return next_-1;}
  uint32_t second(uint32_t ms){std::lock_guard<std::mutex> l(mutex_);return seconds(ms);}
  // First stored line after the given number; false at the end.
  bool after(uint32_t number,Line &out)const{
    std::lock_guard<std::mutex> l(mutex_);
    const uint32_t oldest=next_>lines?next_-lines:1;if(number>=next_)number=0; // device was restarted
    const uint32_t want=number+1>oldest?number+1:oldest;if(want>=next_)return false;
    out=ring_[want%lines];return true;
  }
 private:
  // Uptime that does not wrap after 49 days.
  uint32_t seconds(uint32_t ms){total_+=uint32_t(ms-last_);last_=ms;return uint32_t(total_/1000);}
  void one(uint8_t level,const char *tag,std::string_view m){
    Line n;n.number=next_;n.second=uint32_t(total_/1000);n.level=level;bool hidden=false;size_t s=0;
    auto put=[&](char c){if(s<n.text.size())n.text[s]=c;++s;};
    for(const char *c=tag;*c&&s<24;++c)put(*c);
    if(s){put(':');put(' ');}
    const size_t start=s;
    for(size_t i=0;i<m.size();++i){
      if(m[i]=='\033'){ // colour codes are dropped; text marked as secret (8) is not kept at all
        const auto e=m.find('m',i);if(e==std::string_view::npos)break;
        const auto code=m.substr(i+1,e-i-1);if(code=="[8")hidden=true;else if(code=="[28"||code=="[0"){hidden=false;}
        i=e;continue;
      }
      if(hidden||uint8_t(m[i])<32)continue;
      put(m[i]);
    }
    if(s==start)return;
    if(s>n.text.size()){ // cut between characters, not inside one
      s=n.text.size()-3;while(s&&(uint8_t(n.text[s])&0xc0)==0x80)--s;
      n.text[s]=n.text[s+1]=n.text[s+2]='.';s+=3;
    }
    n.size=uint8_t(s);ring_[next_%lines]=n;++next_;
  }
  mutable std::mutex mutex_;std::array<Line,lines> ring_{};uint32_t next_=1,last_=0;uint64_t total_=0;
};
// A stored line in the form of a fresh one, with its age. The ESPHome page needs the colour code in front.
inline std::string again(const Line &l,uint32_t now){
  static constexpr const char *colour[]={"0;37","1;31","0;33","0;32","0;35","0;36"};static constexpr char letter[]="?EWICD";
  const uint8_t v=l.level<=Debug?l.level:0;auto text=l.view();std::string_view tag="venta";
  const auto c=text.find(": ");if(c!=std::string_view::npos&&c<=24){tag=text.substr(0,c);text.remove_prefix(c+2);}
  const uint32_t age=now>l.second?now-l.second:0;
  std::string o="\033[";o+=colour[v];o+="m[";o+=letter[v];o+="][";o+=tag;o+=":0]: (";
  o+=age<60?std::to_string(age)+" s":age<7200?std::to_string(age/60)+" min":std::to_string(age/3600)+" h";
  o+=" ago) ";o+=text;o+="\033[0m";return o;
}
// Which lines a newly opened page gets: at most the last 40, after a short wait, each once.
class Replay {
 public:
  static constexpr uint32_t most=40,wait_ms=1500;
  void start(uint32_t newest,uint32_t now){last_=newest;at_=newest>most?newest-most:0;since_=now;on_=newest!=0;}
  bool next(const Ring &r,Line &l,uint32_t now){
    if(!on_||uint32_t(now-since_)<wait_ms)return false;
    if(at_>=last_||!r.after(at_,l)||l.number>last_){on_=false;return false;}
    at_=l.number;return true;
  }
 private:
  uint32_t at_=0,last_=0,since_=0;bool on_=false;
};
inline Ring &ring(){static Ring r;return r;}
}
