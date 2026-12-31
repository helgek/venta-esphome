#pragma once
// The ESPHome dashboard (port 8080) of the simulated device: the entities of the firmware with their own code
// (make_entities.py takes it from the YAML files) and the messages that ESPHome 2026.12 sends to its page.
#include "dashboard_log_b138.h"
#include <cmath>
#include <functional>
#include <string>
#include <vector>
namespace dash {
inline std::string quote(const std::string &s){
  std::string o="\"";for(const char c:s){if(c=='"'||c=='\\'){o+='\\';o+=c;}else if(c=='\n')o+="\\n";else if(uint8_t(c)<32){char b[8];std::snprintf(b,sizeof(b),"\\u%04x",c);o+=b;}else o+=c;}
  return o+'"';
}
struct Entity {
  const char *domain="",*name="",*unit="",*fixed="";int digits=0;uint32_t every=0;float least=0,most=0;std::vector<const char*> options{};
  std::function<void(Entity&)> update{};std::function<void(Entity&,const std::string&,const std::string&)> act{};
  std::string value="null",state="\"NA\"";bool dirty=false;uint32_t last=0;
  bool is(const char *d)const{return !std::strcmp(domain,d);}
  void put(std::string v,std::string s){const bool same=v==value&&s==state;value=std::move(v);state=std::move(s);if(every||!same)dirty=true;} // on/off values only when they change
  void publish_state(bool on){put(on?"true":"false",on?"\"ON\"":"\"OFF\"");}
  void publish_state(float x){
    const bool number=is("number");if(!std::isfinite(x)){put(number?"\"NaN\"":"null","\"NA\"");return;}
    char b[48];std::snprintf(b,sizeof(b),"%.*f",digits,double(x));const auto s=std::string(b)+(*unit?std::string(" ")+unit:"");
    if(number){put(quote(b),quote(s));return;}
    std::snprintf(b,sizeof(b),"%.7g",double(x));put(b,quote(s));
  }
  void publish_state(const std::string &t){put(quote(t),quote(t));}
  void publish_state(const char *t){publish_state(std::string(t));}
  std::string json(bool all)const{
    auto o="{\"id\":"+quote(std::string(domain)+"/"+name);if(all)o+=std::string(",\"domain\":")+quote(domain)+",\"name\":"+quote(name)+fixed;
    return is("button")?o+"}":o+",\"value\":"+value+",\"state\":"+state+"}";
  }
};
extern std::vector<Entity> entities;
inline esphome::web_server::WebServer page;inline bool open=false;inline std::string out;inline std::vector<std::string> lines;inline std::vector<std::function<void()>> later;
inline uint32_t pinged=0;
inline void send(const char *event,const std::string &data){out+=event;out+='\x1f';out+=data;out+='\x1e';}
inline void line(const char *t,size_t n){if(!open)return;if(lines.size()>=200)lines.erase(lines.begin());lines.emplace_back(t,n);}
// A line as it leaves ESPHome's logger, in the colour of its level.
inline void log(uint8_t level,const char *text){
  static constexpr const char *colour[]={"0;37","1;31","0;33","0;32","0;35","0;36"};const char *t=std::strchr(text,'m');
  const auto s=std::string("\033[")+colour[level<6?level:0]+"m"+(t?t+1:text)+"\033[0m";line(s.data(),s.size());
}
inline void start(){page.to=line;venta_log_b138::watch();}
inline void connect(uint32_t now){
  AsyncWebServerRequest r{"/events"};esphome::web_server_base::base.first->canHandle(&r);
  open=true;out.clear();lines.clear();pinged=now;
  send("ping","{\"title\":\"Venta AH510\",\"comment\":\"\",\"ota\":false,\"log\":true,\"lang\":\"en\",\"uptime\":"+std::to_string(now/1000)+"}");
  for(auto &e:entities){if(e.update)e.update(e);e.last=now;e.dirty=false;send("state",e.json(true));}
}
inline void loop(uint32_t now){
  auto todo=std::move(later);later.clear();for(auto &f:todo)f();
  if(!open)return;
  for(auto &e:entities)if(e.update&&now-e.last>=e.every){e.last=now;e.update(e);}
  venta_log_b138::replay_tick(&page,now);
}
inline const char *take(uint32_t now){
  static std::string given;
  if(open){for(auto &e:entities)if(e.dirty){e.dirty=false;send("state",e.json(false));}
    for(auto &l:lines)send("log",l);lines.clear();
    if(now-pinged>=10000){pinged=now;send("ping","{\"uptime\":"+std::to_string(now/1000)+"}");}}
  given=std::move(out);out.clear();return given.c_str();
}
// What a request to /<domain>/<name>[/<action>] does. Returns the status; the reply of a GET is in out_.
inline int request(const std::string &domain,const std::string &name,const std::string &action,const std::string &value,std::string &reply){
  for(auto &e:entities)if(domain==e.domain&&name==e.name){
    if(action.empty()){if(e.update)e.update(e);reply=e.json(true);return 200;}
    const bool ok=e.is("button")?action=="press":e.is("switch")?action=="turn_on"||action=="turn_off"||action=="toggle":(e.is("number")||e.is("select"))&&action=="set";
    if(!ok||!e.act)return 404;
    later.push_back([&e,action,value]{e.act(e,action,value);});return 200;
  }
  return 404;
}
inline bool in_range(const Entity &e,const std::string &v,float &x){
  char *end=nullptr;x=std::strtof(v.c_str(),&end);if(end==v.c_str())return false;
  const bool low=x<e.least,high=x>e.most;if(low||high)ESP_LOGW("number","'%s': %f %s %s %f",e.name,double(x),low?"<":">",low?"min":"max",double(low?e.least:e.most));
  return !low&&!high;
}
inline bool is_option(const Entity &e,const std::string &v){for(auto *o:e.options)if(v==o)return true;ESP_LOGW("select","'%s' - No option set",e.name);return false;}
}
