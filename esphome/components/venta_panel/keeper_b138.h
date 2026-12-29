#pragma once
#include "store_b138.h"
#include <optional>
// Decides when settings are written. Host-testable; the caller supplies time and standstill.
namespace venta_b138 {
template<class Flash> class Keeper {
 public:
  using S=Store<Flash>;
  static constexpr uint32_t quiet_ms=3000,retry_ms=30000;
  static constexpr uint64_t service_blocks=72,still_blocks=6; // counters alone: every 12 hours, at standstill every hour
  explicit Keeper(Flash &f):store_(f){}
  std::optional<Settings> load(bool usable){
    usable_=usable;if(!usable)return {};
    auto s=store_.load();if(s)kept_=*s;known_=s.has_value();return s;
  }
  bool usable()const{return usable_;}
  bool failed()const{return failed_;}
  bool pending()const{return since_.has_value();}
  const Settings &kept()const{return kept_;}
  // Also stops further writing until the next start.
  // rest: what has to survive, because the next start depends on it.
  bool forget(const std::optional<Settings> &rest={}){
    frozen_=true;since_.reset();if(!usable_)return false;
    const bool ok=store_.forget();if(ok){kept_=Settings{};known_=false;}
    return ok&&(!rest||store_.save(*rest)==Save::Saved);
  }
  bool frozen()const{return frozen_;}
  // still: the fan stands, a longer pause of the processor does no harm.
  void tick(const Settings &wish,bool still,uint32_t now){
    if(!usable_||frozen_)return;
    if(still&&!spare_&&uint32_t(now-spare_at_)>=1000){spare_at_=now;const auto r=store_.prepare();spare_=r==S::Prepare::Done;if(r==S::Prepare::Failed)failed_=true;}
    if(!differs(wish,still)){since_.reset();return;}
    if(!since_||!(wish_same(wish))){since_=now;last_=wish;return;}
    if(uint32_t(now-*since_)<(failed_?retry_ms:quiet_ms))return;
    write(wish,now);
  }
  // Immediately, for decisions that must not get lost.
  bool now(const Settings &wish,bool still,uint32_t t){
    if(!usable_||frozen_)return false;
    return write(wish,t)||(still&&store_.prepare()!=S::Prepare::Failed&&write(wish,t));
  }
 private:
  static Settings plain(Settings s){s.service=0;s.operation=0;return s;}
  bool differs(const Settings &w,bool still)const{
    if(!known_||!(plain(w)==plain(kept_)))return true;
    const uint64_t step=still?still_blocks:service_blocks;
    return w.service<kept_.service||w.service-kept_.service>=step||w.operation<kept_.operation||w.operation-kept_.operation>=step;
  }
  bool wish_same(const Settings &w)const{return plain(w)==plain(last_);}
  bool write(const Settings &w,uint32_t now){
    const auto r=store_.save(w);
    if(r==Save::Saved||r==Save::Unchanged){kept_=w;known_=true;failed_=spare_=false;since_.reset();return true;}
    if(r==Save::NeedsErase){spare_=false;return false;} // written after the next standstill
    failed_=true;since_=now;return false;
  }
  S store_;Settings kept_,last_;std::optional<uint32_t> since_;uint32_t spare_at_=0;
  bool usable_=false,known_=false,failed_=false,spare_=false,frozen_=false;
};
}
