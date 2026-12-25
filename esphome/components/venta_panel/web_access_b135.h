#pragma once
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
// Shared password for the hotspot and the protected web functions. RAM only in trials.
namespace esphome::venta_panel::web_access_b135 {
inline constexpr std::string_view default_password="venta-esphome";
inline constexpr uint64_t session_ms=1800000,lock_ms=30000,once_ms=60000;
inline constexpr unsigned max_failures=5;
inline bool valid_password(std::string_view p){ // WPA2 passphrase rules
  if(p.size()<8||p.size()>63)return false;
  for(unsigned char c:p)if(c<33||c>126)return false;
  return true;
}
inline bool same(std::string_view a,std::string_view b){
  unsigned d=unsigned(a.size()^b.size());
  for(size_t i=0;i<b.size();++i)d|=unsigned(uint8_t(b[i])^uint8_t(i<a.size()?a[i]:0));
  return d==0;
}
enum class Login:uint8_t {Ok,Wrong,Locked};
class Access {
 public:
  // token: fresh 64-digit random value from the caller.
  Login login(std::string_view supplied,std::string_view token,uint64_t now){
    std::lock_guard<std::mutex> l(m_);
    if(locked_until_&&now<locked_until_)return Login::Locked;
    locked_until_=0;
    if(token.size()!=64||!same(supplied,password_)){
      if(++failures_>=max_failures){failures_=0;locked_until_=now+lock_ms;}
      return Login::Wrong;
    }
    failures_=0;session_=token;expires_=now+session_ms;return Login::Ok;
  }
  // Second question for one dangerous step; counts like a login attempt.
  Login confirm(std::string_view supplied,uint64_t now){
    std::lock_guard<std::mutex> l(m_);
    if(locked_until_&&now<locked_until_)return Login::Locked;
    locked_until_=0;
    if(!same(supplied,password_)){if(++failures_>=max_failures){failures_=0;locked_until_=now+lock_ms;}return Login::Wrong;}
    failures_=0;return Login::Ok;
  }
  bool session(std::string_view token,uint64_t now){
    std::lock_guard<std::mutex> l(m_);
    return session_.size()==64&&now<expires_&&same(token,session_);
  }
  // The address of the device changes: the browser stays signed in with this one-time value.
  bool hand_over(std::string_view once,uint64_t now){
    std::lock_guard<std::mutex> l(m_);if(session_.size()!=64||now>=expires_||once.size()!=64)return false;
    once_=once;once_until_=now+once_ms;return true;
  }
  std::string take_over(std::string_view once,uint64_t now){
    std::lock_guard<std::mutex> l(m_);
    const bool good=once_.size()==64&&now<once_until_&&now<expires_&&session_.size()==64&&same(once,once_);
    once_.clear();return good?session_:std::string{};
  }
  void logout(){std::lock_guard<std::mutex> l(m_);session_.clear();once_.clear();}
  bool change(std::string_view next){
    if(!valid_password(next))return false;
    std::lock_guard<std::mutex> l(m_);password_=next;session_.clear();once_.clear();dirty_=true;return true;
  }
  bool is_default(){std::lock_guard<std::mutex> l(m_);return password_==default_password;}
  // Main loop: hands a changed password to the radio exactly once.
  bool take_changed(std::string &out){
    std::lock_guard<std::mutex> l(m_);if(!dirty_)return false;dirty_=false;out=password_;return true;
  }
 private:
  std::mutex m_;std::string password_{default_password},session_,once_;
  uint64_t expires_=0,once_until_=0,locked_until_=0;unsigned failures_=0;bool dirty_=false;
};
inline Access& access(){static Access a;return a;}
}
