#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
// Own network address of the device: from the router (DHCP) or fixed. Host-testable.
// The router is always asked first. A fixed address is used only if it fits the network found
// there and nobody else answers under it. A new one is on trial until the page was opened under it.
namespace address_b138 {
struct Plan {
  uint32_t ip=0,mask=0,gateway=0,dns=0; // host byte order; ip 0: from the router
  bool set()const{return ip!=0;}
  bool operator==(const Plan &o)const{return ip==o.ip&&mask==o.mask&&gateway==o.gateway&&dns==o.dns;}
};
// "192.168.0.50" only: four plain decimal numbers, nothing else.
inline std::optional<uint32_t> parse(std::string_view s){
  uint32_t v=0;size_t i=0;
  for(int part=0;part<4;++part){
    if(part&&(i>=s.size()||s[i++]!='.'))return {};
    uint32_t n=0;size_t digits=0;
    while(i<s.size()&&s[i]>='0'&&s[i]<='9'&&digits<3){n=n*10+uint32_t(s[i]-'0');++i;++digits;}
    if(!digits||n>255||(digits>1&&s[i-digits]=='0'))return {};
    v=v<<8|n;
  }
  return i==s.size()?std::optional<uint32_t>{v}:std::nullopt;
}
inline bool host(uint32_t ip){const uint32_t a=ip>>24;return a>0&&a<224&&a!=127&&(ip>>16)!=0xa9fe;}
// The web page only answers in private networks; any other address would lock the owner out.
inline bool private_net(uint32_t a){return (a>>24)==10||(a>>20)==0xac1||(a>>16)==0xc0a8;}
inline bool in_net(uint32_t ip,uint32_t net,uint32_t mask){return (ip&mask)==(net&mask)&&(ip&~mask)!=0&&(ip&~mask)!=~mask;}
inline bool valid(const Plan &p){
  if(!p.set())return p==Plan{};
  const uint32_t rest=~p.mask;
  return !(rest&(rest+1))&&rest>=3&&rest<=0xffff&&private_net(p.ip)&&private_net(p.gateway)&&host(p.dns)&&p.ip!=p.gateway&&
    in_net(p.ip,p.gateway,p.mask)&&in_net(p.gateway,p.ip,p.mask);
}
// An answer that names our own hardware address is no other device: after a change of address some
// routers and repeaters answer for a while with what they remember about this device.
inline bool stranger(const uint8_t *mac,const uint8_t *own){
  for(int i=0;i<6;++i)if(mac[i]!=own[i])return true;
  return false;
}
struct Rival {uint32_t ip=0;std::array<uint8_t,6> mac{};}; // who answered under the wanted address
enum class Phase:uint8_t {Router,Probe,Ready,Trial,Fixed,Blocked};
enum class Result:uint8_t {None,Kept,Taken,NoAnswer,WrongNet,Router};
// Port: Plan current() (ip 0 while not connected), void probe(ip), bool answered(ip),
//       bool apply(plan), void router().
class Control {
 public:
  static constexpr uint32_t trial_ms=120000,probe_ms=300,probes=5,answer_ms=800;
  void load(const Plan &p){saved_=valid(p)?p:Plan{};}
  const Plan &saved()const{return saved_;}
  Phase phase()const{return phase_;}
  Result result()const{return result_;}
  bool on_trial()const{return phase_==Phase::Trial;}
  uint32_t left(uint32_t now)const{const uint32_t t=now-at_;return on_trial()&&t<trial_ms?trial_ms-t:0;}
  uint32_t wanted()const{return candidate_.ip;}
  template<class Port> bool request(const Plan &p,Port &port,uint32_t now){
    if(!valid(p)||!port.current().set())return false;
    const bool fixed=phase_==Phase::Trial||phase_==Phase::Fixed;
    candidate_=Plan{};result_=Result::None;
    if(!p.set()){saved_=Plan{};phase_=Phase::Router;result_=Result::Router;if(fixed)port.router();return true;}
    if(phase_==Phase::Fixed&&p==saved_){result_=Result::Kept;return true;}
    active_=phase_==Phase::Fixed;candidate_=p;begin(now);return true;
  }
  void confirm(){if(on_trial()){saved_=candidate_;candidate_=Plan{};phase_=Phase::Fixed;result_=Result::Kept;}}
  // Another Wi-Fi: the address belonged to the old one.
  void other_network(){saved_=candidate_=Plan{};phase_=Phase::Router;result_=Result::None;}
  template<class Port> void tick(Port &port,uint32_t now){
    const Plan have=port.current();
    if(!have.set()){ // not connected: the next connection starts with the router again
      if(phase_==Phase::Trial&&now-at_<trial_ms)return; // short gap while the address changes
      if(candidate_.set()){candidate_=Plan{};result_=Result::NoAnswer;}
      phase_=Phase::Router;return;
    }
    const Plan &want=candidate_.set()?candidate_:saved_;
    switch(phase_){
      case Phase::Router:if(want.set())begin(now);break;
      case Phase::Probe:{
        if(!in_net(want.ip,have.gateway?have.gateway:have.ip,have.mask)){refuse(Result::WrongNet);break;}
        if(want.ip!=have.ip){
          if(port.answered(want.ip)){refuse(Result::Taken);break;}
          if(count_<probes&&now-step_>=probe_ms){step_=now;++count_;port.probe(want.ip);break;}
          if(count_<probes||now-step_<probe_ms)break;
        }
        at_=now;phase_=Phase::Ready;break; // free: time for the page to receive its answer
      }
      case Phase::Ready:
        if(now-at_<answer_ms)break;
        if(!port.apply(want)){refuse(Result::NoAnswer);break;}
        at_=now;phase_=candidate_.set()?Phase::Trial:Phase::Fixed;break;
      case Phase::Trial:if(now-at_>=trial_ms){candidate_=Plan{};result_=Result::NoAnswer;phase_=Phase::Router;port.router();}break;
      case Phase::Fixed:if(have.ip!=want.ip)phase_=Phase::Router;break; // reconnected through the router
      case Phase::Blocked:break;
    }
  }
 private:
  void begin(uint32_t now){phase_=Phase::Probe;count_=0;step_=now-probe_ms;}
  // Stays with the address in use; a saved address is tried again at the next connection.
  void refuse(Result r){const bool keep=candidate_.set()&&active_;candidate_=Plan{};result_=r;phase_=keep?Phase::Fixed:Phase::Blocked;}
  Plan saved_,candidate_;Phase phase_=Phase::Router;Result result_=Result::None;bool active_=false; // active_: saved address in use while a new one is checked
  uint32_t at_=0,step_=0,count_=0;
};
}
