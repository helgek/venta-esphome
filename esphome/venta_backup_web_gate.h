#pragma once
// Portable security state for a dedicated local HTTPS backup server.
// Call session methods only from the single HTTP server task.
#include <atomic>
#include <cstdint>
#include <string>
#include "venta_backup_export.h"

namespace venta_backup {
inline bool token_format(const std::string &s) {
  if(s.size()!=64)return false;
  for(char c:s)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;
  return true;
}
inline bool token_equal(const std::string &a,const std::string &b) {
  if(!token_format(a)||!token_format(b))return false;
  unsigned diff=0;for(size_t i=0;i<64;i++)diff|=unsigned(a[i]^b[i]);return diff==0;
}
inline bool fresh(uint64_t now,uint64_t issued,uint64_t duration) {
  return now>=issued&&now-issued<duration;
}
// All app mutation and boot-selection paths MUST participate in this same
// gate. B15 server is only for a dedicated diagnostic build with no other
// mutation path; this class does not intercept ESP-IDF or ESPHome OTA.
class MutationGate {
  std::atomic<bool> busy_{false};
public:
  class Lease {
    MutationGate &gate_; bool held_;
  public:
    explicit Lease(MutationGate &g):gate_(g),held_(!g.busy_.exchange(true,std::memory_order_acq_rel)){}
    ~Lease(){if(held_)gate_.busy_.store(false,std::memory_order_release);}
    Lease(const Lease&)=delete;Lease& operator=(const Lease&)=delete;
    bool operator()() const{return held_;}
  };
};

enum class Action { inspect, analysis, private_backup };
class WebSession {
  static constexpr uint64_t session_ms=600000, grant_ms=120000, cooldown_ms=5000;
  std::string password_, session_, grants_[3];
  uint64_t session_at_=0,grant_at_=0,attempt_at_=0;
  bool attempted_=false;
  void clear_grants(){for(auto &g:grants_)g.clear();}
  static int index(Action a) {
    switch(a){case Action::inspect:return 0;case Action::analysis:return 1;case Action::private_backup:return 2;}
    return -1;
  }
public:
  explicit WebSession(const std::string &password):password_(token_format(password)?password:""){}
  bool configured()const{return token_format(password_);}
  bool authenticated(const std::string &cookie,uint64_t now) const {
    return fresh(now,session_at_,session_ms)&&token_equal(cookie,session_);
  }
  template<class Random>
  bool login(const std::string &password,uint64_t now,Random &random,std::string &session) {
    session.clear();
    if(attempted_&&fresh(now,attempt_at_,cooldown_ms))return false;
    attempted_=true;attempt_at_=now;
    if(!configured()||!token_equal(password_,password))return false;
    std::string next=random();
    if(!token_format(next)||token_equal(next,session_)||token_equal(next,password_))return false;
    session_=next;session_at_=now;clear_grants();session=session_;return true;
  }
  template<class Random>
  bool issue(const std::string &cookie,uint64_t now,Random &random,std::string (&tokens)[3]) {
    for(auto &t:tokens)t.clear();
    if(!authenticated(cookie,now))return false;
    clear_grants();
    for(size_t i=0;i<3;i++){
      auto t=random();
      if(!token_format(t)||token_equal(t,session_)||token_equal(t,password_)){clear_grants();return false;}
      for(size_t j=0;j<i;j++)if(token_equal(t,grants_[j])){clear_grants();return false;}
      grants_[i]=t;
    }
    grant_at_=now;for(size_t i=0;i<3;i++)tokens[i]=grants_[i];return true;
  }
  bool consume(const std::string &cookie,Action action,const std::string &grant,bool consent,uint64_t now) {
    int i=index(action);
    if(i<0||!authenticated(cookie,now)||!fresh(now,grant_at_,grant_ms)||
      !token_equal(grant,grants_[i])||(action!=Action::inspect&&!consent))return false;
    clear_grants();return true; // one action per page; reload to request another
  }
  void logout(){session_.clear();clear_grants();}
};

inline bool exact_origin(const std::string &host,const std::string &origin,const std::string &authority) {
  return !authority.empty() && host==authority && origin=="https://"+authority;
}
// Dedicated-origin cookies only. Never accept a session ID from URL/body.
inline std::string session_cookie(const std::string &header) {
  const std::string prefix="venta_owner=";
  if(header.compare(0,prefix.size(),prefix)!=0)return {};
  auto token=header.substr(prefix.size());return token_format(token)?token:"";
}
inline bool form_token(const std::string &body,const std::string &prefix,const std::string &suffix,std::string &token) {
  token.clear();
  if(body.size()!=prefix.size()+64+suffix.size()||body.compare(0,prefix.size(),prefix)!=0||
    body.compare(prefix.size()+64,suffix.size(),suffix)!=0)return false;
  token=body.substr(prefix.size(),64);return token_format(token);
}
} // namespace venta_backup
