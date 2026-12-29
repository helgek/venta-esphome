// Rules for updates over the network and for starting without the Venta Original Firmware.
#include "update_b139.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
using namespace venta_b139;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
int main(){
  using U=Update;
  const Facts ready{false,true,true,true,false,1200000};
  CHECK(check(ready)==U::Go);
  auto with=[&](auto change){Facts f=ready;change(f);return check(f);};
  CHECK(with([](Facts &f){f.confirmed=false;})==U::Model);
  CHECK(with([](Facts &f){f.allowed=false;})==U::Locked);
  CHECK(with([](Facts &f){f.permanent=false;})==U::NotPermanent);
  CHECK(with([](Facts &f){f.busy=true;})==U::Busy);
  CHECK(with([](Facts &f){f.size=0;})==U::Size);
  CHECK(with([](Facts &f){f.size=update_limit;})==U::Go);
  CHECK(with([](Facts &f){f.size=update_limit+1;})==U::Size);
  // Already replaced: nothing left to protect, only size and other work count.
  CHECK(check({true,false,false,false,false,1200000})==U::Go);
  CHECK(check({true,true,true,true,true,1200000})==U::Busy);
  CHECK(check({true,true,true,true,false,0})==U::Size);
  CHECK(check(Facts{})!=U::Go);
  for(int i=0;i<8;++i)CHECK(text(U(i))[0]);
  // The original counts as gone only on purpose.
  for(bool allowed:{false,true})for(bool same:{false,true}){
    CHECK(!original_gone(false,First::Reference,allowed,same));
    CHECK(original_gone(true,First::Unreadable,allowed,same));
    for(auto f:{First::Other,First::Unreadable})CHECK(original_gone(false,f,allowed,same)==(allowed||same));
  }
  // Next start: a proven version itself, a new one only after it has run healthy.
  for(bool often:{false,true})for(bool proven:{false,true})CHECK(pick(often,proven,false)==Pick::Own);
  CHECK(pick(false,true,true)==Pick::Own&&pick(false,false,true)==Pick::Other);
  CHECK(pick(true,true,true)==Pick::OtherNow&&pick(true,false,true)==Pick::OtherNow);
  std::puts("update rules ok");
}
