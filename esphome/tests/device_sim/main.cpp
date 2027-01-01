// Usage: device_sim <flash.bin> known|unknown|layout|damaged|gone
// unknown: another program in the first slot (with allowed overwriting: an update of this firmware); gone: nothing usable there.
// SIM_RUN / SIM_NEXT: address of the slot that runs / was selected.
#include "sim_idf.h"
#include "setup_http_b136.h"
#include <csignal>
#include <fstream>
#include <iterator>
#include <mutex>
#include <strings.h>
static httpd_uri_t handler{};static std::atomic<bool> serving{false};static std::vector<std::thread> workers;static std::mutex one;
int sim_raw(int fd,const char*b,size_t n){while(n){const auto k=::send(fd,b,n,MSG_NOSIGNAL);if(k<=0)return -1;b+=k;n-=size_t(k);}return 0;}
std::string sim_header(httpd_req_t*r,const char*name){size_t p=0;while((p=r->head.find("\r\n",p))!=std::string::npos){p+=2;const auto n=std::strlen(name);if(!strncasecmp(r->head.c_str()+p,name,n)&&r->head[p+n]==':'){auto e=r->head.find("\r\n",p);auto v=r->head.substr(p+n+1,e-p-n-1);while(!v.empty()&&v[0]==' ')v.erase(0,1);return v;}}return {};}
static int listener(const char*ip,int port){const int s=::socket(AF_INET,SOCK_STREAM,0);int y=1;setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&y,sizeof(y));sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(uint16_t(port));a.sin_addr.s_addr=inet_addr(ip);if(::bind(s,reinterpret_cast<sockaddr*>(&a),sizeof(a))||::listen(s,16)){std::perror(ip);std::exit(1);}return s;}
static void one_request(int c){
  timeval t{3,0};setsockopt(c,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof(t));std::string in;char b[2048];size_t e;
  while((e=in.find("\r\n\r\n"))==std::string::npos){const auto k=::recv(c,b,sizeof(b),0);if(k<=0){::close(c);return;}in.append(b,size_t(k));}
  httpd_req_t r{};r.fd=c;r.head=in.substr(0,e+2);r.body=in.substr(e+4);r.method=in.rfind("POST",0)==0?HTTP_POST:HTTP_GET;
  const auto s=in.find(' '),q=in.find(' ',s+1);std::snprintf(r.uri,sizeof(r.uri),"%s",in.substr(s+1,q-s-1).c_str());r.content_len=size_t(std::atoi(sim_header(&r,"Content-Length").c_str()));
  while(r.body.size()<r.content_len){const auto k=::recv(c,b,sizeof(b),0);if(k<=0)break;r.body.append(b,size_t(k));}
  r.user_ctx=handler.user_ctx;{std::lock_guard<std::mutex> l(one);if(serving)handler.handler(&r);}
  ::shutdown(c,SHUT_WR);while(::recv(c,b,sizeof(b),0)>0){}::close(c);}
int httpd_start(httpd_handle_t*h,const httpd_config_t*){*h=reinterpret_cast<void*>(1);serving=true;return 0;}
int httpd_stop(httpd_handle_t){serving=false;return 0;}
int httpd_register_uri_handler(httpd_handle_t,const httpd_uri_t*u){handler=*u;return 0;}
static std::atomic<int> ha_key{0};static std::atomic<bool> ha_return{false};
namespace esphome::ota{bool (*venta_update_begin)(size_t)=nullptr;void (*venta_update_failed)()=nullptr;}
static std::atomic<int> update_size{-1},update_end{-1};static std::atomic<const char*> update_state{"none"};
namespace esphome::esp32{bool (*venta_keep_preference)(uint32_t,const uint8_t*,size_t)=nullptr;}
static bool first_slot_original(){auto gate=[]{return true;};auto read=[](uint32_t o,uint8_t*d,size_t n){std::memcpy(d,&sim::flash[0x10000+o],n);return true;};
  namespace I=esphome::venta_panel::app0_integrity;return I::verify<I::Sha256>(read,gate)==I::Result::Match;}
int main(int argc,char**argv){
  std::signal(SIGPIPE,SIG_IGN);if(argc<3)return 2;
  std::ifstream f(argv[1],std::ios::binary);sim::flash.assign(std::istreambuf_iterator<char>(f),{});const std::string mode=argv[2];
  auto add=[](esp_partition_type_t t,int s,uint32_t a,uint32_t n,const char*l){esp_partition_t p{t,esp_partition_subtype_t(s),a,n,{},false};std::snprintf(p.label,17,"%s",l);sim::parts.push_back(p);};
  const auto D=ESP_PARTITION_TYPE_DATA,A=ESP_PARTITION_TYPE_APP;
  add(D,2,0x9000,0x5000,"nvs");add(D,0,0xe000,0x2000,"otadata");add(A,0x10,0x10000,0x1e0000,"app0");add(A,0x11,0x1f0000,0x1e0000,"app1");
  if(mode=="layout")add(D,0x82,0x3d0000,0x30000,"storage");else{add(D,0x82,0x3d0000,0x8000,"eeprom");add(D,0x82,0x3d8000,0x28000,"spiffs");}
  {const uint32_t n=sim_image_len(0x10000);std::memset(&sim::flash[0x1f0000],0xff,0x1dc000);std::memcpy(&sim::flash[0x1f0000],&sim::flash[0x10000],n);sim::flash[0x1f0000+n-1]^=2;std::memcpy(&sim::flash[0x1f0000+32+48],"venta-ah510\0",12);} // stands for this firmware
  if(mode=="gone")std::memset(&sim::flash[0x10000],0xff,0x40000);
  else if(mode!="known"){sim::flash[0x10000+4000]^=1;std::memcpy(&sim::flash[0x10000+32+16],"9.9.9-other",12);sim::flash[0x10000+sim_image_len(0x10000)-1]^=1;}
  std::memset(&sim::flash[0x3cc000],0xff,0x4000);if(argc>3){sim::keep_file=argv[3];std::ifstream k(argv[3],std::ios::binary);std::string d(std::istreambuf_iterator<char>(k),{});if(d.size()==0x4000)std::memcpy(&sim::flash[0x3cc000],d.data(),d.size());}
  if(mode=="damaged")sim::image_ok=false;
  // A start as after a restart: reason, uptime in seconds, build and the memory that survives a crash.
  auto env=[](const char*n,long d){const char*v=std::getenv(n);return v?std::atol(v):d;};
  sim::reset=int(env("SIM_RESET",1));sim::uptime=int64_t(env("SIM_UPTIME",0))*1000000;sim::build=uint8_t(env("SIM_BUILD",7));
  sim::run_at=uint32_t(env("SIM_RUN",0x1f0000));sim::boot_at=uint32_t(env("SIM_NEXT",sim::run_at));std::strcpy(sim::own.project_name,"venta-ah510");if(env("SIM_OTHER",1)==0)std::memset(&sim::flash[sim::run_at==0x10000?0x1f0000:0x10000],0xff,0x40000);
  const char*rtc=std::getenv("SIM_RTC");if(rtc){std::ifstream f(rtc,std::ios::binary);f.read(reinterpret_cast<char*>(&venta_b136::crash_count),sizeof(venta_b136::crash_count));}
  auto keep_rtc=[rtc]{if(rtc){std::ofstream f(rtc,std::ios::binary);f.write(reinterpret_cast<const char*>(&venta_b136::crash_count),sizeof(venta_b136::crash_count));}};
  esphome::logger::global_logger->to=[](uint8_t l,const char*t,const char*m){venta_log_b138::ring().add(l,t,m,esphome::millis());};
  if(const char*h=std::getenv("SIM_HOME"))sim::home=h; // name of the reachable network
  esphome::wifi::WiFiComponent wifi;
  venta_b136::prepare();keep_rtc();venta_b136::key_offer();const int key_at_start=esphome::api::sim_api.loaded();std::printf("boot=%u page=%d writes=%d next=0x%x\n",unsigned(venta_b136::boot),venta_b136::page_ready(),sim::boots.load(),sim::boot_at);std::fflush(stdout);
  if(venta_b136::page_ready()){
    venta_b136::wifi_start(&wifi);
    wifi.enable();}
  venta_b136::init();
  for(const char*ip:{"4.3.2.1","192.168.77.10","192.168.77.20"}){const int s=listener(ip,80);std::thread([s]{for(;;){const int c=::accept(s,nullptr,nullptr);if(c<0)continue;if(!serving){::close(c);continue;}std::thread(one_request,c).detach();}}).detach();}
  static const auto past=[]{std::lock_guard<std::mutex> l(venta_b136::history_mutex);venta_b136::history=comfort_b138::History{};const uint32_t e=venta_b136::ms(); // invented day
      for(uint32_t i=0;i<=287*300;i+=20){const float x=float(i)/86400;const bool gap=x>.3f&&x<.35f;const auto h=[&](float v){return gap?std::optional<float>{}:std::optional<float>(v);};
        venta_b136::history.tick(h(44+9*std::sin(x*9)),h(21.5f+1.5f*std::cos(x*7)),x>.5f&&x<.75f?2:0,e-(287*300-i)*1000);}};
  // Test control on 127.0.0.1:8099: "mask=16", "joined=<name>", "status"
  const int ctl=listener("127.0.0.1",8099);std::thread([ctl]{for(;;){const int c=::accept(ctl,nullptr,nullptr);char b[200]{};if(::recv(c,b,199,0)>0){if(!std::strncmp(b,"past",4))past();if(!std::strncmp(b,"hakey=",6))ha_key.store(std::atoi(b+6));if(!std::strncmp(b,"update=",7)){update_state="asked";update_size=std::atoi(b+7);}if(!std::strncmp(b,"updateend=",10))update_end=std::atoi(b+10);if(!std::strncmp(b,"hareturn",8))ha_return.store(true);if(!std::strncmp(b,"cut=",4))sim::cut=std::atoi(b+4);if(!std::strncmp(b,"select=",7))sim::select_ok=std::atoi(b+7);if(!std::strncmp(b,"mask=",5))sim::mask=std::atoi(b+5);if(!std::strncmp(b,"key=",4))sim::key=std::atoi(b+4);if(!std::strncmp(b,"self=",5))sim::selfstop_ms=std::atoi(b+5);for(auto&k:std::initializer_list<std::pair<const char*,std::atomic<bool>*>>{{"dry=",&sim::dry},{"lid=",&sim::open_lid},{"top=",&sim::no_top},{"deadstart=",&sim::dead_start},{"deadstop=",&sim::dead_stop}})if(!std::strncmp(b,k.first,std::strlen(k.first)))*k.second=b[std::strlen(k.first)]=='1';}
    const std::string s="restart="+std::to_string(sim::restarted)+" writes="+std::to_string(sim::boots)+" next="+std::to_string(sim::boot_at)+" pins="+std::to_string(sim::pins_configured)+" bus="+std::to_string(sim::bus_started)+" ap="+std::to_string(sim::ap)+" sta="+std::to_string(sim::sta)+" stage="+std::to_string(sim::stage)+" pulses="+std::to_string(sim::pulses)+" light="+std::to_string(sim::light0)+"/"+std::to_string(sim::light1)+" saves="+std::to_string(sim::writes)+" erases="+std::to_string(sim::erases)+" appass="+sim::pass+" slotwrites="+std::to_string(sim::slot_writes)+(std::strncmp(b,"original",8)?"":first_slot_original()?" original=1":" original=0")+" return="+venta_b136::word_return()+" update="+update_state.load()+"\n"+venta_b136::diagnostics();sim_raw(c,s.data(),s.size());::close(c);}}).detach();
  std::printf("key=%d\n",key_at_start);std::fflush(stdout);using namespace esphome;uint32_t a=0,b=0,c=0,d=0;
  for(;;){const auto t=millis();
    if(const int n=update_size.exchange(-1);n>=0){ // what the hardened OTA backend does, without the transfer
      const bool go=ota::venta_update_begin&&ota::venta_update_begin(size_t(n));update_state=go?"begun":"refused";
      if(go)std::memset(&sim::flash[esp_ota_get_next_update_partition(nullptr)->address],0xff,0x20000);}
    if(const int e=update_end.exchange(-1);e>=0){
      if(!e){ota::venta_update_failed();update_state="failed";}
      else{const auto*o=esp_ota_get_next_update_partition(nullptr);const auto*r=esp_ota_get_running_partition();std::memcpy(&sim::flash[o->address],&sim::flash[r->address],0x1dc000);update_state=esp_ota_set_boot_partition(o)==0?"done":"error";esp_restart();}}
    if(ha_return.exchange(false))venta_b136::return_button();if(const int k=ha_key.exchange(0))std::printf("stored=%d\n",int(api::sim_api.set(uint8_t(k)))),std::fflush(stdout);if(sim::key&&sim::touch)sim::touch(sim::touch_arg);wifi.loop();venta_b136::tick(&wifi);
    if(t-a>=100){a=t;venta_b136::bridge().network(!wifi.is_disabled(),wifi.is_connected(),false,wifi.is_ap_active(),t,venta_b136::hotspot_client.load(),venta_panel::wifi_setup_b115::setup().busy());}
    if(t-b>=250){b=t;venta_b136::tick();}
    if(t-c>=1000){c=t;venta_b136_setup::server_tick(wifi.is_connected(),wifi.is_ap_active());venta_b136::update_diagnostics();}
    if(t-d>=20000){d=t;ESP_LOGD("sensor","State %u",unsigned(t));venta_b136::storage_tick();}
    std::this_thread::sleep_for(std::chrono::milliseconds(20));}
}
