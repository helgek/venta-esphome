#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
// Local interface of the Venta Original Firmware (protocol 3.0, DeviceType 500), so that
// the Home Assistant integration "ha-venta" keeps working:
//   POST /api/telemetry               state
//   POST /api/telemetry?request=set   {"Power":1,"FanSpeed":2,...,"Action":"control"}
// Host-testable: only text in, decisions and text out. No device access here.
namespace venta_api_b138 {
struct Request {
  std::optional<int> power,automatic,sleep,fan,target,brightness;
  bool any()const{return power||automatic||sleep||fan||target||brightness;}
};
// Known keys at any depth, so {"Action":{"Power":true}} works as well. Everything unknown is
// skipped. False for text that is not one complete JSON object.
class Parser {
 public:
  static bool parse(std::string_view s,Request &r){Parser p{s,r};p.space();return p.peek()=='{'&&p.value({},0)&&(p.space(),p.i_==s.size());}
 private:
  Parser(std::string_view s,Request &r):s_(s),r_(r){}
  char peek()const{return i_<s_.size()?s_[i_]:'\0';}
  void space(){while(i_<s_.size()&&(s_[i_]==' '||s_[i_]=='\n'||s_[i_]=='\r'||s_[i_]=='\t'))++i_;}
  bool eat(char c){space();if(peek()!=c)return false;++i_;return true;}
  bool word(std::string_view w){if(s_.substr(i_,w.size())!=w)return false;i_+=w.size();return true;}
  bool text(std::string_view &out){
    if(!eat('"'))return false;
    const size_t b=i_;
    while(i_<s_.size()&&s_[i_]!='"'){if(uint8_t(s_[i_])<32)return false;i_+=s_[i_]=='\\'?2:1;}
    if(i_>=s_.size())return false;
    out=s_.substr(b,i_-b);++i_;return true;
  }
  bool number(double &out){
    const size_t b=i_;bool digit=false;
    while(i_<s_.size()&&i_-b<24&&(std::string_view("+-.eE").find(s_[i_])!=std::string_view::npos||(s_[i_]>='0'&&s_[i_]<='9'))){digit|=s_[i_]>='0'&&s_[i_]<='9';++i_;}
    if(!digit)return false;
    const std::string t(s_.substr(b,i_-b));char *e=nullptr;out=std::strtod(t.c_str(),&e);return e&&!*e&&std::isfinite(out);
  }
  bool value(std::string_view key,int depth){
    if(depth>4)return false;
    space();std::string_view t;double n=0;
    switch(peek()){
      case '{':
        ++i_;if(eat('}'))return true;
        do{std::string_view k;if(!text(k)||!eat(':')||!value(k,depth+1))return false;}while(eat(','));
        return eat('}');
      case '[':
        ++i_;if(eat(']'))return true;
        do{if(!value({},depth+1))return false;}while(eat(','));
        return eat(']');
      case '"':return text(t);
      case 't':if(!word("true"))return false;set(key,1);return true;
      case 'f':if(!word("false"))return false;set(key,0);return true;
      case 'n':return word("null");
      default:if(!number(n))return false;if(n>=-1000&&n<=1000)set(key,int(std::lround(n)));return true;
    }
  }
  void set(std::string_view k,int v){
    if(k=="Power")r_.power=v!=0;else if(k=="Automatic")r_.automatic=v!=0;else if(k=="SleepMode")r_.sleep=v!=0;
    else if(k=="FanSpeed")r_.fan=v;else if(k=="TargetHum")r_.target=v;else if(k=="BaLi")r_.brightness=v;
  }
  std::string_view s_;Request &r_;size_t i_=0;
};
// Network name of the manufacturer firmware. Routers tie address and DNS name to it, so the device
// stays reachable for integrations that were set up before.
constexpr const char *network_name="LWx5-device";
// Host header for this name: bare or with a usual home network ending, never a foreign domain.
inline bool own_name(std::string_view h){
  if(h.size()>3&&h.substr(h.size()-3)==":80")h.remove_suffix(3);
  const std::string_view n(network_name);
  auto same=[](std::string_view a,std::string_view b){
    if(a.size()!=b.size())return false;
    for(size_t i=0;i<a.size();++i){const char c=a[i]>='A'&&a[i]<='Z'?char(a[i]+32):a[i],d=b[i]>='A'&&b[i]<='Z'?char(b[i]+32):b[i];if(c!=d)return false;}
    return true;
  };
  if(h.size()<n.size()||!same(h.substr(0,n.size()),n))return false;
  h.remove_prefix(n.size());
  for(std::string_view e:{"",".local",".fritz.box",".lan",".home",".home.arpa",".internal",".localdomain"})if(same(h,e))return true;
  return false;
}
enum class Mode:uint8_t {Manual=1,Automatic=2,Sleep=3};
// mode: the running one, or the one the next start uses.
struct State {bool on=false;Mode mode=Mode::Manual;unsigned stage=1,target=50,brightness=10;};
constexpr int limit(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
// Auto and sleep exclude each other in this firmware; if both are asked for, auto wins.
inline State wanted(const State &now,const Request &r){
  State n=now;
  if(r.power)n.on=*r.power;
  bool a=now.mode==Mode::Automatic,s=now.mode==Mode::Sleep;
  if(r.automatic)a=*r.automatic;
  if(r.sleep){s=*r.sleep;if(s&&!r.automatic)a=false;}
  n.mode=a?Mode::Automatic:s?Mode::Sleep:Mode::Manual;
  // The original starts sleep mode at the lowest speed; a speed in the same command counts.
  if(n.mode==Mode::Sleep&&now.mode!=Mode::Sleep)n.stage=1;
  if(r.fan)n.stage=unsigned(limit(*r.fan,1,3));
  if(r.target)n.target=unsigned(limit(*r.target,30,70));
  if(r.brightness)n.brightness=unsigned(limit(*r.brightness,0,10));
  return n;
}
struct Info {
  std::array<uint8_t,6> mac{};std::string version;float temperature=NAN,humidity=NAN;
  unsigned device_type=500,service_blocks=0,service_max=2016;uint32_t operation=0;
  bool water=false,service=false,e1=false,e2=false,e3=false;
};
inline std::string render(const State &s,const Info &i){
  char mac[18],num[24];
  std::snprintf(mac,sizeof(mac),"%02X:%02X:%02X:%02X:%02X:%02X",i.mac[0],i.mac[1],i.mac[2],i.mac[3],i.mac[4],i.mac[5]);
  auto n=[](const char *k,unsigned v){return std::string("\"")+k+"\":"+std::to_string(v);};
  auto f=[&](const char *k,float v){if(!std::isfinite(v))return std::string("\"")+k+"\":null";std::snprintf(num,sizeof(num),"%.2f",double(v));return std::string("\"")+k+"\":"+num;};
  const unsigned w=unsigned(i.water)|unsigned(i.service)<<1|unsigned(i.e1)<<2|unsigned(i.e2)<<3|unsigned(i.e3)<<4;
  return std::string("{\"Header\":{")+n("DeviceType",i.device_type)+",\"MacAdress\":\""+mac+"\",\"ProtocolV\":\"3.0\"},\"Action\":{"+
    n("Power",s.on)+","+n("FanSpeed",s.stage)+","+n("TargetHum",s.target)+","+n("SleepMode",s.mode==Mode::Sleep)+","+n("Automatic",s.mode==Mode::Automatic)+","+n("BaLi",s.brightness)+
    "},\"Info\":{"+n("OperationT",i.operation)+","+n("ServiceT",i.service_blocks)+","+n("ServiceMax",i.service_max)+","+n("Warnings",w)+",\"SWMain\":\""+i.version+"\"},\"Measure\":{"+
    f("Temperature",i.temperature)+","+f("Humidity",i.humidity)+"}}";
}
}
