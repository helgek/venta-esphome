// The demo on the project page: the real program of the firmware, compiled for the browser (WebAssembly).
// Only what lies outside the program is invented here: memory, radio, sensor, fan board and the room.
// One instance is one start of the device; after a restart demo.js creates the next one and hands over
// the settings area. Time passes only through demo_run().
#include "sim_idf.h"
#include "setup_http_b136.h"
#include "demo_nvs.h"
#include <emscripten.h>
#include <list>
#include "dashboard.h"
namespace esphome::ota{bool (*venta_update_begin)(size_t)=nullptr;void (*venta_update_failed)()=nullptr;}
namespace esphome::esp32{bool (*venta_keep_preference)(uint32_t,const uint8_t*,size_t)=nullptr;}

// Web server: one request at a time, handed over by the page.
static httpd_uri_t handler{};static bool serving=false;static std::string reply;static bool from_hotspot=false;
int httpd_start(httpd_handle_t *h,const httpd_config_t*){*h=reinterpret_cast<void*>(1);serving=true;return 0;}
int httpd_stop(httpd_handle_t){serving=false;return 0;}
int httpd_register_uri_handler(httpd_handle_t,const httpd_uri_t *u){handler=*u;return 0;}
int sim_raw(int,const char *b,size_t n){reply.append(b,n);return 0;}
std::string sim_header(httpd_req_t *r,const char *name){
  const auto n=std::strlen(name);size_t p=0;
  while((p=r->head.find("\r\n",p))!=std::string::npos){
    p+=2;if(strncasecmp(r->head.c_str()+p,name,n)||r->head[p+n]!=':')continue;
    const auto e=r->head.find("\r\n",p);auto v=r->head.substr(p+n+1,e-p-n-1);while(!v.empty()&&v[0]==' ')v.erase(0,1);return v;
  }
  return {};
}
static int address(sockaddr *a,socklen_t *n,uint32_t ip){sockaddr_in i{};i.sin_family=AF_INET;i.sin_addr.s_addr=ip;std::memcpy(a,&i,sizeof(i));*n=sizeof(i);return 0;}
int sim_name(int,sockaddr *a,socklen_t *n){return address(a,n,from_hotspot?inet_addr("4.3.2.1"):sim_ip);}
int sim_peer(int,sockaddr *a,socklen_t *n){return address(a,n,inet_addr(from_hotspot?"4.3.2.2":"192.168.77.25"));}

#include "entities.h"

// Clock, timers and the fan task.
struct Timer {int64_t at;void(*f)(void*);void *a;};
static std::list<Timer> timers;static void(*task_f)(void*)=nullptr;static void *task_a=nullptr;
static esphome::wifi::WiFiComponent radio;
static float room=43,celsius=22.4f,air=43;static int key_left=0;static bool home_near=true;
void sim::timer(void(*f)(void*),void *a,uint64_t us){timers.push_back({clock_us+int64_t(us),f,a});}
void sim::task(void(*f)(void*),void *a){task_f=f;task_a=a;}
static void pass_time(int64_t us){
  const auto end=sim::clock_us+us;
  for(;;){
    auto next=timers.end();for(auto i=timers.begin();i!=timers.end();++i)if(i->at<=end&&(next==timers.end()||i->at<next->at))next=i;
    if(next==timers.end())break;
    const auto t=*next;timers.erase(next);sim::clock_us=std::max(sim::clock_us,t.at);t.f(t.a);
  }
  sim::clock_us=end;
  if(task_f)try{task_f(task_a);}catch(const sim::TaskPause&){}
}
// A turning fan moistens the room; without it the air dries again.
static void climate(float seconds){
  static constexpr float gain[4]={0,9,14,20};const float goal=std::min(75.f,room+(sim::dry?0:gain[sim::stage.load()&3]));
  air+=(goal-air)*seconds/(goal>air?1500:3600);
  sim::raw_h=int(air*655.35f);sim::raw_t=int((celsius+45)*65535/175);
}
static void turn(){ // 20 ms of the main loop
  using namespace esphome;static uint32_t a=0,b=0,c=0,d=0;
  if(sim::restarted)return;
  pass_time(20000);climate(.02f);const auto t=millis();
  if(key_left&&(key_left-=20)<=0){key_left=0;sim::key=0;}
  if(sim::key&&sim::touch)sim::touch(sim::touch_arg);
  // Two networks can be reached; any other name fails after a while, as with a typing error.
  if(const bool h=radio.st.s=="Home-WiFi";(h&&home_near)||radio.st.s=="Guest-WiFi"){if(sim::home!=radio.st.s)radio.since=t;sim::home=radio.st.s;sim::shown=h?"Home-WiFi":"Guest-WiFi";}
  radio.loop();venta_b136::tick(&radio);
  if(t-a>=100){a=t;venta_b136::bridge().network(!radio.is_disabled(),radio.is_connected(),radio.is_connected(),radio.is_ap_active(),t,venta_b136::hotspot_client.load(),venta_panel::wifi_setup_b115::setup().busy());}
  if(t-b>=250){b=t;venta_b136::tick();venta_panel::entity_b108::shared().refresh(t);}
  if(t-c>=1000){c=t;venta_b136_setup::server_tick(radio.is_connected(),radio.is_ap_active());venta_b136::update_diagnostics();}
  if(t-d>=20000){d=t;venta_b136::storage_tick();}
  dash::loop(t);
}
// Waiting inside a request lets the device go on meanwhile; waiting inside the main loop only takes time.
void sim::wait(int ms){
  static bool inside=false;static int rest=0;
  if(inside){pass_time(int64_t(ms)*1000);return;}
  inside=true;for(rest+=ms;rest>=20;rest-=20)turn();
  inside=false;
}

static void invent_memory(bool known,bool replaced){
  auto &f=sim::flash;f.assign(0x400000,0xff);
  const char text[]="Venta ESPHome Firmware demo. This is NOT a firmware, do not install it. ";
  auto program=[&](uint32_t at,uint32_t bytes,const char *version,const char *project){
    for(uint32_t i=0;i<bytes;++i)f[at+i]=uint8_t(text[i%(sizeof(text)-1)]);
    std::memset(&f[at],0,24);f[at]=0xe9;f[at+1]=1;f[at+23]=1; // one part, check sum at the end
    const uint32_t part=bytes-24-8-32-16;std::memset(&f[at+24],0,8);std::memcpy(&f[at+28],&part,4);
    esp_app_desc_t d{};d.magic=0xabcd5432;std::strcpy(d.version,version);std::strcpy(d.project_name,project);std::strcpy(d.date,"Demo");std::strcpy(d.idf_ver,"Demo");std::memcpy(&f[at+32],&d,sizeof(d));
  };
  std::memcpy(&f[0x9000],demo_nvs,sizeof(demo_nvs));
  const auto &ref=venta_backup::ah510_reference;
  program(0x10000,ref.bytes,replaced?DEMO_VERSION:known?"1.0.0.6":"9.9.9-demo",replaced?"venta-ah510":"demo");
  program(0x1f0000,ref.bytes,DEMO_VERSION,"venta-ah510");
  if(!known||replaced)return;
  std::memcpy(&f[0x10000+ref.bytes-32],venta_backup::TrialReturnB123::native_digest,32);
  auto hex=[](const char *h){demo_sha::Digest d;for(int i=0;i<32;++i)d[i]=uint8_t(std::stoi(std::string(h+2*i,2),nullptr,16));return d;};
  demo_sha::stands_for[demo_sha::of(&f[0x10000],ref.bytes)]=hex(ref.sha256);
  demo_sha::stands_for[demo_sha::of(&f[0x10000],0x1e0000)]=hex(esphome::venta_panel::app0_integrity::historical_sha);
}
extern "C" {
// keep: settings area of the previous start (16 KiB) or null. home: 0 = the saved Wi-Fi is out of reach.
EMSCRIPTEN_KEEPALIVE void demo_start(int known,int replaced,int home,int reset,int crashes,uint32_t run,uint32_t next,const uint8_t *keep){
  invent_memory(known,replaced);if(keep)std::memcpy(&sim::flash[0x3cc000],keep,0x4000);
  auto add=[](esp_partition_type_t t,int s,uint32_t a,uint32_t n,const char *l){esp_partition_t p{t,esp_partition_subtype_t(s),a,n,{},false};std::snprintf(p.label,17,"%s",l);sim::parts.push_back(p);};
  const auto D=ESP_PARTITION_TYPE_DATA,A=ESP_PARTITION_TYPE_APP;
  add(D,2,0x9000,0x5000,"nvs");add(D,0,0xe000,0x2000,"otadata");add(A,0x10,0x10000,0x1e0000,"app0");add(A,0x11,0x1f0000,0x1e0000,"app1");add(D,0x82,0x3d0000,0x8000,"eeprom");add(D,0x82,0x3d8000,0x28000,"spiffs");
  sim::reset=reset;sim::run_at=run;sim::boot_at=next;sim::build=uint8_t(run==0x10000?8:7);sim::phones=1;
  std::strcpy(sim::own.project_name,"venta-ah510");std::strcpy(sim::own.version,DEMO_VERSION);home_near=home;sim::home="-";sim::shown="Home-WiFi";
  venta_b136::crash_count.set(uint32_t(crashes));
  esphome::logger::global_logger->to=[](uint8_t l,const char *t,const char *m){venta_log_b138::ring().add(l,t,m,esphome::millis());dash::log(l,m);};
  fill_entities();dash::start();
  climate(0);venta_b136::prepare();venta_b136::key_offer();
  if(venta_b136::page_ready()){venta_b136::wifi_start(&radio);radio.enable();}
  venta_b136::init();
}
EMSCRIPTEN_KEEPALIVE void demo_run(int ms){sim::wait(ms);}
// head: request line and headers with CRLF, without the empty line. The answer is head, empty line, body.
EMSCRIPTEN_KEEPALIVE const char *demo_request(const char *head,const uint8_t *body,size_t n,int hotspot){
  reply.clear();if(!serving||sim::restarted||!(hotspot?sim::ap:sim::sta))return nullptr;
  from_hotspot=hotspot;httpd_req_t r{};r.fd=1;r.head=std::string(head)+"\r\n";r.body.assign(reinterpret_cast<const char*>(body),n);r.content_len=n;
  r.method=r.head.rfind("POST",0)==0?HTTP_POST:HTTP_GET;const auto s=r.head.find(' '),q=r.head.find(' ',s+1);
  std::snprintf(r.uri,sizeof(r.uri),"%s",r.head.substr(s+1,q-s-1).c_str());r.user_ctx=handler.user_ctx;
  return handler.handler(&r)==ESP_OK&&!reply.empty()?reply.data():nullptr;
}
EMSCRIPTEN_KEEPALIVE size_t demo_reply_size(){return reply.size();}
EMSCRIPTEN_KEEPALIVE const uint8_t *demo_settings(){return &sim::flash[0x3cc000];}
// What the visitor does to the device or the room.
EMSCRIPTEN_KEEPALIVE void demo_set(const char *what,float v){
  const std::string w=what;
  if(w=="dry")sim::dry=v!=0;else if(w=="lid")sim::open_lid=v!=0;else if(w=="top")sim::no_top=v!=0;else if(w=="blocked")sim::dead_start=v!=0,sim::stage=v!=0?0:sim::stage.load();
  else if(w=="humidity")room=air=v;else if(w=="temperature")celsius=v;
  else if(w=="hold"){sim::key=23;key_left=int(v);}
  else if(w=="cleaning"){auto &b=venta_b136::bridge();b.restore_service((b.service_checkpoint()&0xffffffff00000000ull)|2016u,venta_b136::ms());}
}
EMSCRIPTEN_KEEPALIVE float demo_get(const char *what){
  const std::string w=what;
  if(w=="restart")return sim::restarted;if(w=="next")return sim::boot_at==0x10000?0:1;if(w=="hotspot")return sim::ap;if(w=="home")return sim::sta;
  if(w=="stage")return sim::stage;if(w=="humidity")return air;if(w=="temperature")return celsius;if(w=="crashes")return float(venta_b136::crash_count.get());if(w=="seconds")return float(sim::clock_us/1000000);
  return -1;
}
// The ESPHome page: opened, its new messages (event 0x1f data 0x1e ...), and one of its requests.
static bool dash_reached(int hotspot){return !sim::restarted&&(hotspot?sim::ap:sim::sta);}
EMSCRIPTEN_KEEPALIVE int demo_dash_open(int hotspot){if(!dash_reached(hotspot))return 0;dash::connect(esphome::millis());return 1;}
EMSCRIPTEN_KEEPALIVE void demo_dash_close(){dash::open=false;}
EMSCRIPTEN_KEEPALIVE const char *demo_dash_events(){return dash::take(esphome::millis());}
static std::string dash_reply;
EMSCRIPTEN_KEEPALIVE int demo_dash(const char *domain,const char *name,const char *action,const char *value,int hotspot){dash_reply.clear();return dash_reached(hotspot)?dash::request(domain,name,action,value,dash_reply):0;}
EMSCRIPTEN_KEEPALIVE const char *demo_dash_reply(){return dash_reply.c_str();}
EMSCRIPTEN_KEEPALIVE uint32_t demo_ip(){return ntohl(sim_ip);}
// A day of readings that this device never measured, so that the curves are not empty.
EMSCRIPTEN_KEEPALIVE void demo_past(){
  venta_b136::history=comfort_b138::History{};const uint32_t e=venta_b136::ms();
  for(uint32_t i=0;i<=287*300;i+=20){
    const float x=float(i)/86400;const bool on=x>.3f&&x<.72f;const float h=on?52-9*std::exp(-(x-.3f)*22):43+(x>=.72f?9*std::exp(-(x-.72f)*14):1.5f*std::sin(x*14));
    venta_b136::history.tick(h,21.6f+1.1f*std::sin(x*6.2f-1.4f),on?(x<.38f?2:1):0,e-(287*300-i)*1000);
  }
}
// Newest log line about an update.
EMSCRIPTEN_KEEPALIVE const char *demo_reason(){
  static std::string found;found.clear();venta_log_b138::Line l;
  for(uint32_t n=0;venta_log_b138::ring().after(n,l);n=l.number)if(const std::string x(l.view());x.find("pdate")!=x.npos)found=x.substr(x.find(": ")+2);
  return found.c_str();
}
// An update sent by ESPHome. 1: received and selected, the device restarts. 0: refused, the reason is in the log.
EMSCRIPTEN_KEEPALIVE int demo_update(){
  using namespace esphome;
  if(!ota::venta_update_begin||!ota::venta_update_begin(venta_backup::ah510_reference.bytes))return 0;
  const auto *o=esp_ota_get_next_update_partition(nullptr);const auto *r=esp_ota_get_running_partition();
  std::memcpy(&sim::flash[o->address],&sim::flash[r->address],0x1dc000);
  if(esp_ota_set_boot_partition(o)!=0){ota::venta_update_failed();return 0;}
  return 1; // demo.js lets the page show it for a moment, then restarts
}
}
