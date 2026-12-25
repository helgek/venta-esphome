#include "wifi_setup_b115.h"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace esphome::venta_panel::wifi_setup_b115;
struct Fake{
 bool ap=true,connected=false,start_ok=true,rollback_ok=true;unsigned starts=0,rollbacks=0,commits=0;
 bool provisioning_available(){return ap;}
 bool begin_trial(const char*s,const char*p){assert(!std::strcmp(s,"example")&&!std::strcmp(p,"test-only"));++starts;return start_ok;}
 bool connected_to(const char*s){assert(!std::strcmp(s,"example"));return connected;}
 void finish_trial(){++commits;}
 bool rollback_trial(){++rollbacks;return rollback_ok;}
};
static void queue(Setup&s,Fake&p){s.tick(p,true,0);assert(s.state()==State::Ready);assert(s.request("example","test-only",true));assert(!s.request("another","test-only",true));}
int main(){
 assert(setup_socket(0x04030201,0x04030264));assert(!setup_socket(0xc0a80101,0x04030264));assert(!setup_socket(0x04030201,0xc0a80164));assert(!setup_socket(0x04030201,0x040302ff));assert(!setup_socket(0xc0a80401,0xc0a80464));
 assert(valid("example","test-only")&&!valid("","test-only")&&!valid("abc","short")&&!valid("abc","abc\n1234567"));
 {Setup s;Fake p;s.tick(p,true,0);assert(!s.request("example","test-only",false));assert(p.starts==0);}
 {Setup s;Fake p;queue(s,p);s.tick(p,false,1);assert(s.state()==State::Failed&&p.starts==0);}
 {Setup s;Fake p;queue(s,p);s.tick(p,true,1);assert(s.state()==State::Trying&&p.starts==1);p.connected=true;s.tick(p,true,2);s.tick(p,true,2001);assert(p.commits==0);s.tick(p,true,2002);assert(p.commits==1&&s.state()==State::Connected);}
 {Setup s;Fake p;queue(s,p);s.tick(p,true,1);s.tick(p,true,60001);assert(s.state()==State::RolledBack&&p.rollbacks==1&&p.commits==0);}
 {Setup s;Fake p;queue(s,p);s.tick(p,true,1);s.tick(p,false,2);assert(p.rollbacks==1&&s.state()==State::RolledBack);}
 {Setup s;Fake p;queue(s,p);p.start_ok=false;s.tick(p,true,1);assert(s.state()==State::Failed&&p.commits==0&&p.rollbacks==0);}
 std::cout<<"B115: 8 AP-only setup and rollback scenarios passed\n";
}
