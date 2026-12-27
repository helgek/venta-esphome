#include "unknown_boot_b136.h"
#include "client_info_b136.h"
#include "compatibility_report_b136.h"
#include "settings_exchange_b136.h"
#include "model_gate_b111.h"
#include "web_assets_b136.h"
#include "wifi_setup_b115.h"
#include "recovery_image_b136.h"
#include <cassert>
#include <iostream>
#include <vector>
using namespace esphome::venta_panel;
struct Port {bool app=true,valid=true,select=true,selected=false;int writes=0;
  bool other_app(){return app;} bool other_valid(){return valid;} bool other_selected()const{return selected;}
  bool select_other(){++writes;if(select)selected=true;return select;}};
// Radio on the home network: the current network must survive a failed change.
struct Radio {bool connected=true,ap=false;std::string net="home",good="new";int rollbacks=0;std::string old;
  bool provisioning_available(){return ap||connected;}
  bool begin_trial(const char *s,const char *){old=net;net=s;connected=net==good;return true;}
  bool connected_to(const char *s){return connected&&net==s;}
  void finish_trial(){old.clear();}
  bool rollback_trial(){++rollbacks;net=old;connected=true;return true;}};
struct Sha {uint32_t x=0;bool start(){x=1;return true;}bool update(const uint8_t *p,size_t n){while(n--)x=x*31+*p++;return true;}bool finish(uint8_t *d){for(int i=0;i<32;++i)d[i]=uint8_t(x>>(i%4*8));return true;}};
int main(){
  { using namespace venta_b136;
    Port p;assert(decide(true,true,p)==Boot::Known&&p.writes==0);           // reviewed device: nothing added
    assert(decide(false,true,p)==Boot::Refused&&p.writes==0);                // reviewed path already armed its own return
    assert(decide(false,false,p)==Boot::UnknownReturn&&p.writes==1);
    Port q;q.selected=true;assert(decide(false,false,q)==Boot::UnknownReturn&&q.writes==0);
    Port bad;bad.valid=false;assert(decide(false,false,bad)==Boot::UnknownStay&&bad.writes==0); // damaged original is never selected
    Port none;none.app=false;assert(decide(false,false,none)==Boot::UnknownStay&&none.writes==0);
    Port no;no.select=false;assert(decide(false,false,no)==Boot::UnknownStay&&no.writes==1);
  }
  { using namespace model_b111;using M=integrated_b107::Model;entity_b108::Bridge b;Gate g;Evidence e;e.layout_ok=e.read_ok=true;
    g.boot(b,e,1);assert(g.state()==State::UnknownImage&&!b.mode("Manual",2)&&!g.request("AH510"));
    assert(g.own_risk(b,true,3)&&g.state()==State::OwnRisk&&operable(g.state())&&!reference_verified(g.state())&&b.mode("Manual",4));
    assert(!g.own_risk(b,true,5)&&g.own_risk(b,false,6)&&g.state()==State::UnknownImage&&b.state().view.settings.mode==integrated_b107::Mode::Off&&!b.mode("Manual",7));
    e.digest=reference;Gate k;k.boot(b,e,8);assert(b.state().view.model==M::AwaitingConfirmation);
    // Reviewed image, but another model on the label: at own risk, and back to the question afterwards.
    assert(k.own_risk(b,true,9)&&k.state()==State::OwnRisk&&!k.request("AH510")&&b.mode("Manual",10));
    assert(k.own_risk(b,false,11)&&k.state()==State::AwaitingLabel&&!b.mode("Manual",12));
    assert(k.request("AH510")&&!k.own_risk(b,true,13)&&k.apply_pending(b,e,14)&&!k.own_risk(b,true,15)&&k.state()==State::Confirmed);
    static_assert(!entity_b108::Bridge::actuator_enabled());
  }
  { // Sleep display: bright and dimmed stay on, black after 3 s, first touch only wakes
    using D=integrated_b107::SleepDisplay;entity_b108::Bridge b;b.model(integrated_b107::Model::Confirmed,0);b.init_sleep_display(D::Black,0);
    b.mode("Sleep",1000);b.refresh(3900);assert(!b.state().view.display.dark);b.refresh(4100);assert(b.state().view.display.dark);
    b.panel_begin(5000);assert(!b.state().view.display.dark&&!b.panel_end(0,protocol::Gesture::Short,5100)&&b.state().view.settings.mode==integrated_b107::Mode::Sleep);
    b.refresh(8200);assert(b.state().view.display.dark);
    for(float v:{0.f,1.f}){assert(b.sleep_display(v,9000));b.refresh(60000);assert(!b.state().view.display.dark);}
    assert(!b.sleep_display(3,61000)&&!b.sleep_display(1.5f,61000));
    // switched off: only the separate switch decides; a touch wakes it for 15 s
    assert(b.sleep_display(2,62000));b.off(63000);b.refresh(120000);assert(!b.state().view.display.dark);
    b.auto_dim(true,121000);assert(b.state().view.display.dark);b.panel_begin(122000);b.panel_end(0,protocol::Gesture::Short,122100);b.refresh(137000);assert(!b.state().view.display.dark&&b.state().view.settings.mode==integrated_b107::Mode::Off);b.refresh(137200);assert(b.state().view.display.dark);
  }
  { // settings code
    using D=integrated_b107::SleepDisplay;using namespace settings_b136;
    for(int d=0;d<3;++d){Preferences p{{2,55,7,settings_b113::Mode::Sleep,d==1},D(d)};const auto c=encode(p);const auto q=decode(c);
      assert(c.size()==32&&q&&q->sleep==D(d)&&q->base.target==55&&q->base.dim==(d==1)&&!settings_b113::decode(c));
      for(size_t i=0;i<c.size();++i){auto x=c;x[i]=x[i]=='0'?'1':'0';assert(!decode(x));}}
    settings_b113::Preferences o{1,50,2,settings_b113::Mode::Manual,true};const auto old=decode(settings_b113::encode(o));assert(old&&old->sleep==D::Black);
    entity_b108::Bridge b;b.model(integrated_b107::Model::Confirmed,0);b.init_sleep_display(D::Bright,0);const auto t=export_token(b);
    for(bool k:{false,true})for(bool a:{false,true}){b.running_black(k,1);b.auto_restart(a,1);const auto c=export_token(b);b.running_black(!k,1);b.auto_restart(!a,1);assert(import_token(b,c,2)&&b.state().view.running_black==k&&b.state().view.auto_restart==a);}
    b.running_black(false,1);b.auto_restart(false,1);
    b.sleep_display(2,1);b.target(70,1);b.auto_restart(true,1);b.restart_minutes(30,1);const auto u=export_token(b);assert(u!=t);assert(import_token(b,t,2)&&!b.state().view.auto_restart&&b.state().view.restart_minutes==5);assert(import_token(b,u,2)&&b.state().view.auto_restart&&b.state().view.restart_minutes==30);{auto w=u;w[22]='f';assert(!import_token(b,w,2));}assert(import_token(b,t,2)&&*b.state().view.sleep_display==D::Bright&&b.state().view.settings.target==50);
  }
  { // clients
    using namespace client_b136;
    auto i=parse("Mozilla/5.0 (iPhone; CPU iPhone OS 26_2 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/26.2 Mobile/15E148 Safari/604.1");assert(i.type=="iPhone"&&i.os=="iOS 26.2"&&i.browser=="Safari 26");
    i=parse("Mozilla/5.0 (Linux; Android 10; K) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/143.0.0.0 Mobile Safari/537.36");assert(i.type=="Android"&&i.os=="Android"&&i.browser=="Chrome 143");
    i=parse("Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/143.0.0.0 Safari/537.36 Edg/143.0.0.0");assert(i.type=="Windows"&&i.browser=="Edge 143");
    i=parse("<script>\"x");assert(i.type.empty()&&i.os.empty()&&i.browser.empty());
    Memory m;const uint32_t a=0x04030202,z=0xc0a8000a;m.note(a,"CaptiveNetworkSupport-509 wispr","captive.apple.com","/hotspot-detect.html");assert(m.find(a).type=="Apple"&&m.find(a).browser.empty());
    m.note(a,"Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 Version/26.1 Safari/605.1.15","4.3.2.1","/");assert(m.find(a).type=="Mac");
    m.note(a,"CaptiveNetworkSupport-509 wispr","captive.apple.com","/");assert(m.find(a).type=="Mac");
    m.note(z,"iPhone","","/");assert(m.find(z).type.empty()&&m.find(0).type.empty()); // home network is never recorded
    for(uint32_t n=3;n<20;++n)m.note(0x04030200+n,"Android 15;","","/");
    assert(m.find(a).type.empty()&&m.find(0x04030213).type=="Android");
    Client c;c.ip=a;c.mac={0x6a,0,1,2,3,0xff};c.rssi=-51;c.phy=3;c.since=61;const auto j=json(c,m.find(0x04030213),a);
    assert(j=="{\"type\":\"Android\",\"os\":\"Android 15\",\"browser\":\"\",\"ip\":\"4.3.2.2\",\"mac\":\"6A:00:01:02:03:FF\",\"rssi\":-51,\"phy\":\"802.11n (Wi-Fi 4)\",\"since\":61,\"self\":true}");
  }
  { // report: harmless characters only; the partition list is always complete, with gaps
    using namespace report_b136;Facts f;f.version="9.9\"\\<b>\n";f.sha256=std::string(64,'a');f.parts={{"nvs",1,2,0x9000,0x5000}};
    auto t=draft(f);assert(t.find('"')==t.npos&&t.find('<')==t.npos&&t.find('\\')==t.npos&&t.find("0x009000  0x00e000      20 KB  nvs              type 1/2, data, NVS")!=t.npos&&t.find("nothing connected to the chip was touched")!=t.npos&&t.find("Controls: locked")!=t.npos);
    f.reference_layout=f.touched=f.climate=true;f.climate_id="id 0x0887";f.flash_bytes=0x400000;f.parts.push_back({"app0",0,16,0x10000,0x1e0000,true});t=draft(f);
    assert(t.find("same as AH510")!=t.npos&&t.find("nvs ")!=t.npos&&t.find("0x00e000  0x010000       8 KB  (not assigned)")!=t.npos&&t.find("app, OTA slot, encrypted")!=t.npos&&t.find("0x1f0000  0x400000    2112 KB  (not assigned)")!=t.npos&&t.find("answers, id 0x0887")!=t.npos&&t.find("0x38): no answer")!=t.npos);
    f.parts.clear();assert(draft(f).find("not available\n```")!=t.npos);
  }
  { // backup plans: settings never slip into the reset image, raw copy leaves nothing out
    using namespace venta_backup::recovery_b136;using K=Kind;
    for(uint32_t o=0;o<flash_size;o+=1024){const bool settings=(o>=0x9000&&o<0xe000)||o>=0x3d0000,own=o>=0x1f0000&&o<0x3d0000;
      assert(copied(o,1024,K::raw_copy)&&!(settings&&copied(o,1024,K::reset_settings))&&(!settings||copied(o,1024,K::retain_settings)));
      assert(!own||(!copied(o,1024,K::reset_settings)&&!copied(o,1024,K::retain_settings)));}
    for(K k:{K::reset_settings,K::retain_settings,K::raw_copy}){size_t n=0;std::string tail;
      auto read=[](uint32_t o,uint8_t *p,size_t c){std::memset(p,int(o>>12),c);return true;};
      auto sink=[&](const uint8_t *p,size_t c){n+=c;tail.append(reinterpret_cast<const char *>(p),c);if(tail.size()>3000)tail.erase(0,tail.size()-3000);return true;};auto lease=[]{return true;};
      assert(stream<Sha>(k,read,sink,lease)==venta_backup::Result::ok&&n>flash_size);
      assert((tail.find("\"original_app_identified\":false")!=tail.npos)==(k==K::raw_copy)&&(tail.find("\"contains_shared_settings_regions\":false")!=tail.npos)==(k==K::reset_settings));}
  }
  { // change of the home network without a hotspot, and the way back
    using namespace wifi_setup_b115;Radio r;Setup s;s.tick(r,true,1);assert(s.request("new","password-1",true));s.tick(r,true,2);s.tick(r,true,3);s.tick(r,true,2100);assert(s.state()==State::Connected&&r.rollbacks==0);
    s.tick(r,true,2200);assert(s.request("wrong","password-1",true));s.tick(r,true,2300);assert(!r.connected);s.tick(r,true,62300);assert(s.state()==State::RolledBack&&r.net=="new"&&r.connected);
  }
  { // embedded files
    using namespace venta_b136_web;
    for(const char *p:{"/","/app.css","/app.js","/portal.js","/lang/en.json","/lang/de.json","/lang/uk.json"})assert(find(p)&&find(p)->count);
    assert(!find("/lang/xx.json")&&!find("/setup"));
    assert(portal("de-DE,de;q=0.9").find("Browser")!=std::string_view::npos&&portal("xx, pl;q=0.5").find("lang=\"pl\"")!=std::string_view::npos&&portal("").find("lang=\"en\"")!=std::string_view::npos&&portal("den").find("lang=\"en\"")!=std::string_view::npos);
  }
  std::cout<<"B136 unknown models, sleep display, settings code, clients, report, backup plans, network change and files PASS\n";
}
