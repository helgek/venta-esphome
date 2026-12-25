#include "wifi_control_b135.h"
#include "captive_dns_b135.h"
#include "web_access_b135.h"
#include "network_display.h"
#include "entity_bridge_b108.h"
#include <cassert>
#include <iostream>
#include <vector>
using namespace esphome::venta_panel;
using namespace wifi_b135;
using G=protocol::Gesture;
struct Radio {
  bool ap=false,off=false,client=false;unsigned starts=0,restores=0;
  bool disabled(){return off;} void enable(){off=false;} void disable(){off=true;}
  bool ap_active(){return ap;} bool ap_client(){return ap&&client;}
  bool enter_ap_only(){++starts;return true;}
  bool restore_station(){++restores;ap=false;return true;}
};
static std::vector<uint8_t> query(uint8_t type,uint8_t qd=1){
  std::vector<uint8_t> q{0x12,0x34,1,0,0,qd,0,0,0,0,0,1,3,'w','w','w',2,'d','e',0,0,type,0,1,0xaa,0xbb};
  return q;
}
int main(){
  { // idle hotspot still ends after five minutes
    Radio r;Control c;c.tick(r,true,true,G::Long,100);r.ap=true;
    c.tick(r,true,true,{},1000);c.tick(r,true,true,{},300099);assert(c.active());
    c.tick(r,true,true,{},300100);assert(!c.active()&&c.last_ap_end()==End::SessionTimeout&&r.restores==1);
  }
  { // a joined device keeps it up; the five minutes restart when it leaves
    Radio r;Control c;c.tick(r,true,true,G::Long,100);r.ap=r.client=true;
    for(uint32_t t=1000;t<=900000;t+=1000)c.tick(r,true,true,{},t);
    assert(c.active());r.client=false;
    c.tick(r,true,true,{},1199999);assert(c.active());
    c.tick(r,true,true,{},1200000);assert(!c.active()&&c.last_ap_end()==End::SessionTimeout);
  }
  { // guard loss and AP loss win over a joined device
    Radio r;Control c;c.tick(r,true,true,G::Long,100);r.ap=r.client=true;c.tick(r,true,true,{},200);
    c.tick(r,false,true,{},300);assert(!c.active()&&c.last_ap_end()==End::Guard);
    c.tick(r,true,true,G::Long,400);r.ap=true;c.tick(r,true,true,{},500);r.ap=false;c.tick(r,true,true,{},5500);
    assert(!c.active()&&c.last_ap_end()==End::APLost);
    c.tick(r,true,true,G::Long,6000);c.tick(r,true,true,{},81000);assert(c.last_ap_end()==End::StartTimeout);
  }
  { // web request: same guard, consumed once, ignored while already active
    Radio r;Control c;c.request_hotspot();c.tick(r,false,true,{},1);assert(!c.active()&&c.result()==Result::Denied&&r.starts==0);
    c.tick(r,true,true,{},2);assert(r.starts==0);
    c.request_hotspot();c.tick(r,true,false,{},3);assert(c.active()&&r.starts==1&&c.longs()==0);
    c.request_hotspot();c.tick(r,true,true,{},4);assert(c.active()&&r.starts==1);
  }
  { // symbol
    using S=network_display::State;using network_display::classify;using network_display::elements;
    assert(classify(true,false,false,true)==S::Hotspot&&classify(true,false,false,true,true)==S::HotspotClient);
    for(uint32_t t=0;t<1000;t+=50)assert(elements(S::HotspotClient,t)==4);
    assert(classify(true,false,false,true,true,true)==S::Connecting&&classify(true,true,false,false,false,true)==S::Local);
    assert(elements(S::Connecting,0)==4&&elements(S::Connecting,250)==0);
    entity_b108::Bridge b;b.model(integrated_b107::Model::Confirmed,0);b.mode("Manual",0);
    auto lit=[&]{unsigned n=0;auto p=b.state().view.display.payload;for(unsigned i=0x22;i<0x26;++i){auto e=protocol::kElements[i];n+=(p[e.byte_index]&e.mask)!=0;}return n;};
    b.network(true,false,false,true,0,true);
    for(uint32_t t=0;t<2000;t+=100){b.refresh(t);assert(lit()==4);}
    b.network(true,false,false,false,2000,false,true);bool on=false,dark=false;
    for(uint32_t t=2000;t<4000;t+=50){b.refresh(t);(lit()?on:dark)=true;}
    assert(on&&dark);
  }
  { // names
    using captive_dns_b135::reply;const uint8_t ip[4]={192,168,4,1};uint8_t b[512];
    auto run=[&](const std::vector<uint8_t>&q,size_t cap=512){std::memset(b,0,512);std::memcpy(b,q.data(),q.size());return reply(b,q.size(),cap,ip);};
    auto a=query(1);size_t n=run(a);
    assert(n==24+16&&b[0]==0x12&&b[2]==0x85&&b[3]==0&&b[7]==1&&b[11]==0&&b[24]==0xc0&&b[36]==192&&b[39]==1);
    for(uint8_t t:{uint8_t(28),uint8_t(65)}){n=run(query(t));assert(n==24&&b[2]==0x85&&b[7]==0);}
    assert(run(query(1,2))==0&&run(a,30)==0);
    auto resp=a;resp[2]|=0x80;assert(run(resp)==0);
    for(size_t cut=0;cut<24;++cut){auto s=a;s.resize(cut);assert(run(s)==0);}
    auto bad=a;bad[12]=0xc0;assert(run(bad)==0);bad[12]=63;assert(run(bad)==0);
  }
  { // sign-in window versus normal browser
    using captive_dns_b135::sign_in_window;
    assert(sign_in_window("captive.apple.com","/hotspot-detect.html")&&sign_in_window("captive.apple.com:80","/"));
    assert(sign_in_window("connectivitycheck.gstatic.com","/generate_204")&&sign_in_window("vendor.example","/generate_204"));
    assert(sign_in_window("www.msftconnecttest.com","/redirect")&&sign_in_window("detectportal.firefox.com","/canonical.html")&&sign_in_window("nmcheck.gnome.org","/"));
    assert(!sign_in_window("irgendwas.de","/")&&!sign_in_window("venta","/setup")&&!sign_in_window("","/")&&!sign_in_window("192.168.4.1","/"));
  }
  { // access
    using namespace web_access_b135;Access x;const std::string t(64,'a'),u(64,'b');std::string p;
    assert(x.is_default()&&!x.session("",0)&&!x.session(t,0)&&!x.take_changed(p));
    assert(x.login("venta-esphome",t,1000)==Login::Ok&&x.session(t,1001)&&!x.session(u,1001)&&!x.session(t,1000+session_ms));
    for(int i=0;i<5;++i)assert(x.login("venta-esphom",u,2000)==Login::Wrong);
    assert(x.login("venta-esphome",u,2001)==Login::Locked&&x.login("venta-esphome",u,2000+lock_ms)==Login::Ok);
    assert(!x.change("short")&&!x.change("has space inside")&&!x.change(std::string(64,'x'))&&x.session(u,40000));
    assert(x.change("new-password-1")&&!x.session(u,40000)&&!x.is_default());
    assert(x.take_changed(p)&&p=="new-password-1"&&!x.take_changed(p));
    assert(x.login("venta-esphome",t,50000)==Login::Wrong&&x.login("new-password-1",t,50000)==Login::Ok);
    x.logout();assert(!x.session(t,50001));
  }
  std::cout<<"B135 hotspot sessions, symbol, names and access PASS\n";
}
