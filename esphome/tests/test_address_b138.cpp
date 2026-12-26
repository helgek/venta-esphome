// Fixed address: input, checks before switching, trial with automatic way back.
#include "address_b138.h"
#include <cstdio>
#include <cstdlib>
#include <string>
using namespace address_b138;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
static uint32_t A(const char *s){const auto v=parse(s);CHECK(v);return *v;}
struct Net {
  Plan lease{A("192.168.0.20"),A("255.255.255.0"),A("192.168.0.1"),A("192.168.0.1")},now=lease;uint32_t taken=0,asked=0;int applied=0,routed=0;bool ok=true;
  Plan current(){return now;}void probe(uint32_t ip){asked=ip;}bool answered(uint32_t ip){return asked==ip&&taken==ip;}
  bool apply(const Plan &p){++applied;if(ok)now=p;return ok;}void router(){++routed;now=lease;}
};
static void run(Control &c,Net &n,uint32_t &t,uint32_t ms){for(uint32_t i=0;i<ms;i+=20){t+=20;c.tick(n,t);}}
int main(){
  for(const char *s:{"","1","1.2.3","1.2.3.4.5","1.2.3.256","01.2.3.4","1.2.3.4 "," 1.2.3.4","1..3.4","a.b.c.d","1.2.3.-4","1.2.3.4444","1,2,3,4"})CHECK(!parse(s));
  CHECK(A("0.0.0.0")==0&&A("255.255.255.255")==0xffffffffu&&A("192.168.0.50")==0xc0a80032u);
  const Plan good{A("192.168.0.50"),A("255.255.255.0"),A("192.168.0.1"),A("9.9.9.9")};CHECK(valid(good)&&valid(Plan{}));
  auto with=[&](auto f){Plan p=good;f(p);return valid(p);};
  CHECK(!with([](Plan &p){p.ip=A("192.168.0.1");}));CHECK(!with([](Plan &p){p.ip=A("192.168.0.0");}));CHECK(!with([](Plan &p){p.ip=A("192.168.0.255");}));
  CHECK(!with([](Plan &p){p.ip=A("192.168.1.50");}));CHECK(!with([](Plan &p){p.ip=A("127.0.0.1");}));CHECK(!with([](Plan &p){p.mask=A("255.0.255.0");}));CHECK(!with([](Plan &p){p.mask=0;}));
  CHECK(!with([](Plan &p){p.mask=0xffffffffu;}));CHECK(!with([](Plan &p){p.dns=0;}));CHECK(!with([](Plan &p){p.gateway=0;}));CHECK(!with([](Plan &p){p.ip=0;}));
  CHECK(!with([](Plan &p){p.ip=A("8.8.8.4");p.gateway=A("8.8.8.1");}));
  CHECK(with([](Plan &p){p.mask=A("255.255.0.0");p.ip=A("192.168.7.9");}));
  for(uint32_t t0:{0u,0xffffff00u,0xfffff000u}){uint32_t t=t0;
    {Net n;Control c;run(c,n,t,5000);CHECK(!n.applied&&c.phase()==Phase::Router); // nothing without a wish
     CHECK(!c.request(Plan{1,2,3,4},n,t)&&c.request(good,n,t));run(c,n,t,1000);CHECK(!n.applied&&n.asked==good.ip);run(c,n,t,2000);CHECK(n.applied==1&&c.on_trial()&&n.now.ip==good.ip&&!c.saved().set());
     CHECK(c.left(t)>110000);c.confirm();CHECK(c.saved()==good&&c.phase()==Phase::Fixed&&c.result()==Result::Kept);run(c,n,t,300000);CHECK(!n.routed);
     // connection lost: router first, then the saved address again without a trial
     n.now=Plan{};run(c,n,t,3000);CHECK(c.phase()==Phase::Router);n.now=n.lease;run(c,n,t,3000);CHECK(n.now.ip==good.ip&&c.phase()==Phase::Fixed&&n.applied==2);
     // another new address without confirmation: back to the saved one
     Plan b=good;b.ip=A("192.168.0.60");CHECK(c.request(b,n,t));run(c,n,t,3000);CHECK(n.now.ip==b.ip&&c.on_trial()&&c.saved()==good);run(c,n,t,125000);CHECK(n.now.ip==good.ip&&c.saved()==good&&c.result()==Result::NoAnswer&&n.routed==1);
     // refused new address: the fixed one stays in use
     n.taken=A("192.168.0.61");b.ip=n.taken;CHECK(c.request(b,n,t));run(c,n,t,3000);CHECK(n.now.ip==good.ip&&c.phase()==Phase::Fixed&&c.result()==Result::Taken&&c.saved()==good);
     CHECK(c.request(Plan{},n,t)&&n.routed==2&&!c.saved().set());run(c,n,t,5000);CHECK(n.now.ip==n.lease.ip&&c.phase()==Phase::Router);}
    {Net n;Control c;CHECK(c.request(good,n,t));run(c,n,t,3000);CHECK(c.on_trial());run(c,n,t,121000);CHECK(n.routed==1&&n.now.ip==n.lease.ip&&!c.saved().set()&&c.result()==Result::NoAnswer);c.confirm();CHECK(!c.saved().set());}
    {Net n;n.taken=good.ip;Control c;c.load(good);run(c,n,t,5000);CHECK(!n.applied&&c.phase()==Phase::Blocked&&c.result()==Result::Taken&&c.saved()==good); // used by someone else after a start
     n.taken=0;n.now=Plan{};run(c,n,t,200);n.now=n.lease;run(c,n,t,3000);CHECK(n.now.ip==good.ip);}
    {Net n;n.lease={A("10.0.0.7"),A("255.255.255.0"),A("10.0.0.1"),A("10.0.0.1")};n.now=n.lease;Control c;c.load(good);run(c,n,t,5000);CHECK(!n.applied&&c.result()==Result::WrongNet&&n.now.ip==n.lease.ip);}
    {Net n;Control c;c.load(good);c.other_network();run(c,n,t,5000);CHECK(!n.applied&&!c.saved().set());}
    {Net n;Control c;CHECK(c.request(good,n,t));run(c,n,t,3000);n.now=Plan{};run(c,n,t,130000);CHECK(c.phase()==Phase::Router&&c.result()==Result::NoAnswer);n.now=n.lease;run(c,n,t,5000);CHECK(n.applied==1&&!c.saved().set());}
    {Net n;n.ok=false;Control c;CHECK(c.request(good,n,t));run(c,n,t,3000);CHECK(c.phase()==Phase::Blocked&&n.now.ip==n.lease.ip);}
    {Net n;Control c;Plan same=good;same.ip=n.lease.ip;CHECK(c.request(same,n,t));run(c,n,t,1000);CHECK(c.on_trial()&&n.applied==1);}
    {Net n;n.now=Plan{};Control c;CHECK(!c.request(good,n,t));}
  }
  {const uint8_t own[6]={2,0,0,0,0,1},other[6]={2,0,0,0,0,9};CHECK(!stranger(own,own)&&stranger(other,own));} // an echo of ourselves is nobody else
  std::puts("address_b138 PASS");
}
