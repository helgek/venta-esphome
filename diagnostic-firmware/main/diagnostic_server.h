#pragma once
// Finds the way back, collects the facts and serves the page. Shared by the device and the PC simulator.
// The only flash write in this firmware is the choice of the Venta Original Firmware for the next start.
#include "diagnostic_core.h"
#include "../../esphome/components/venta_panel/captive_dns_b135.h"
#include "../../esphome/components/venta_panel/wifi_import_b136.h"
#include <esp_app_desc.h>
#include <esp_chip_info.h>
#include <esp_flash.h>
#include <esp_flash_encrypt.h>
#include <esp_http_server.h>
#include <esp_image_format.h>
#include <esp_mac.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_secure_boot.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/sockets.h>
#include <mbedtls/sha256.h>
#include <array>
#include <atomic>
#include <memory>
#include <netinet/tcp.h>
namespace venta_diag {
inline constexpr int64_t run_us=int64_t(30)*60*1000000;
inline constexpr char hotspot_address[]="4.3.2.1";
namespace saved=esphome::venta_panel::wifi_import_b136;
// The Wi-Fi saved by the Venta Original Firmware. Raw reads only; the values stay in memory and are never shown.
inline bool saved_wifi(saved::Credentials &c){
  for(auto *i=esp_partition_find(ESP_PARTITION_TYPE_ANY,ESP_PARTITION_SUBTYPE_ANY,nullptr);i;i=esp_partition_next(i)){
    const auto *p=esp_partition_get(i);if(p->type!=ESP_PARTITION_TYPE_DATA||p->subtype!=ESP_PARTITION_SUBTYPE_DATA_NVS||p->encrypted)continue;
    auto from=[p](uint32_t at,uint8_t *out,size_t n){return esp_partition_read(p,at,out,n)==ESP_OK;};
    if(saved::import(from,p->size,c)==saved::Outcome::Imported){esp_partition_iterator_release(i);return true;}
  }
  return false;
}
// The address on which this request arrived: the hotspot or the one from the router.
inline std::string own_address(httpd_req_t *r){
  sockaddr_in a{};socklen_t n=sizeof(a);char b[20];
  if(::getsockname(httpd_req_to_sockfd(r),reinterpret_cast<sockaddr*>(&a),&n)!=0||a.sin_family!=AF_INET)return hotspot_address;
  const uint32_t v=ntohl(a.sin_addr.s_addr);std::snprintf(b,sizeof(b),"%u.%u.%u.%u",unsigned(v>>24),unsigned(v>>16&255),unsigned(v>>8&255),unsigned(v&255));return b;
}
inline Facts facts;
inline std::atomic<bool> busy{false},leave{false};
inline const char *page_data=nullptr;inline size_t page_size=0;
struct Sha {
  mbedtls_sha256_context c;
  Sha(){mbedtls_sha256_init(&c);}~Sha(){mbedtls_sha256_free(&c);}Sha(const Sha&)=delete;Sha& operator=(const Sha&)=delete;
  bool start(){return !mbedtls_sha256_starts(&c,0);}bool update(const uint8_t *p,size_t n){return !mbedtls_sha256_update(&c,p,n);}bool finish(uint8_t *d){return !mbedtls_sha256_finish(&c,d);}
};
// Only a complete program with a correct check sum is used as the way back.
inline uint32_t complete(const esp_partition_t *p){
  esp_partition_pos_t pos{p->address,p->size};esp_image_metadata_t m{};
  return esp_image_verify(ESP_IMAGE_VERIFY_SILENT,&pos,&m)==ESP_OK?m.image_len:0;
}
// The program that ran before this one: older start selection, then factory program, then any complete one.
inline const esp_partition_t *find_original(const esp_partition_t *own){
  unsigned slots=0;const esp_partition_t *slot[16]{},*factory=nullptr;int run=-1;
  for(auto *i=esp_partition_find(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_ANY,nullptr);i;i=esp_partition_next(i)){
    const auto *p=esp_partition_get(i);if(p->type!=ESP_PARTITION_TYPE_APP)continue;
    if(p->subtype==0)factory=p;
    if(p->subtype>=0x10&&p->subtype<0x20){const unsigned n=p->subtype-0x10;slot[n]=p;if(n+1>slots)slots=n+1;if(p->address==own->address)run=int(n);}
  }
  uint32_t seq[2]{};
  if(const auto *o=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_OTA,nullptr))
    for(int i=0;i<2;++i){Select s{};if(esp_partition_read(o,size_t(i)*0x1000,&s,sizeof(s))==ESP_OK&&usable(s))seq[i]=s.seq;}
  const int before=slot_before(seq[0],seq[1],slots,run);
  auto good=[&](const esp_partition_t *p){return p&&p->address!=own->address&&complete(p);};
  if(before>=0&&good(slot[before]))return slot[before];
  if(good(factory))return factory;
  for(auto *p:slot)if(good(p))return p;
  return nullptr;
}
// First thing after the start. From here on every restart, crash or power cut leads back.
inline void begin(){
  const auto *own=esp_ota_get_running_partition();const auto *original=find_original(own);
  facts.can_return=original&&esp_ota_set_boot_partition(original)==ESP_OK;
  facts.running_at=own->address;const auto *next=esp_ota_get_boot_partition();facts.next_at=next?next->address:0;
  uint32_t n=0;if(esp_flash_get_size(nullptr,&n)==ESP_OK)facts.flash_bytes=n;
  if(esp_flash_read_id(nullptr,&n)==ESP_OK)facts.flash_id=n;
  esp_chip_info_t c{};esp_chip_info(&c);facts.chip_model=unsigned(c.model);facts.chip_revision=c.revision;facts.cores=c.cores;facts.features=unsigned(c.features);
  facts.flash_encrypted=esp_flash_encryption_enabled();facts.secure_boot=esp_secure_boot_enabled();
  uint8_t mac[6]{};if(esp_read_mac(mac,ESP_MAC_WIFI_STA)==ESP_OK){char b[12];std::snprintf(b,sizeof(b),"%02X:%02X:%02X",mac[0],mac[1],mac[2]);facts.mac_prefix=b;}
  facts.own_version=clean({esp_app_get_description()->version,32});
  for(auto *i=esp_partition_find(ESP_PARTITION_TYPE_ANY,ESP_PARTITION_SUBTYPE_ANY,nullptr);i;i=esp_partition_next(i)){
    const auto *p=esp_partition_get(i);Part q;q.label=clean({p->label,16});q.type=p->type;q.subtype=p->subtype;q.address=p->address;q.size=p->size;q.encrypted=p->encrypted;
    q.own=p->address==own->address;q.original=original&&p->address==original->address;
    if(p->type==ESP_PARTITION_TYPE_APP){
      App a;a.label=q.label;a.address=p->address;a.own=q.own;a.original=q.original;a.bytes=complete(p);a.valid=a.bytes;q.used=std::min(q.size,(a.bytes+4095)&~4095u);
      esp_app_desc_t d{};uint8_t h[32];
      if(a.valid&&esp_ota_get_partition_description(p,&d)==ESP_OK){a.version=clean({d.version,32});a.project=clean({d.project_name,32});a.idf=clean({d.idf_ver,32});a.built=clean({d.date,16});}
      if(a.valid&&esp_partition_get_sha256(p,h)==ESP_OK){char t[65];hex(h,t);a.sha256=t;}
      facts.apps.push_back(a);
    }
    facts.parts.push_back(q);
  }
  std::sort(facts.parts.begin(),facts.parts.end(),[](const Part &a,const Part &b){return a.address<b.address;});
}
inline int64_t left_us(){return std::max<int64_t>(0,run_us-esp_timer_get_time());}
// Called about once a second: true when the device should restart into the Venta Original Firmware.
inline bool time_to_leave(){return facts.can_return&&!busy&&(leave||!left_us());}

inline esp_err_t go(httpd_req_t *r,const char *to){
  const std::string b="http://"+own_address(r)+to;httpd_resp_set_status(r,"302 Found");httpd_resp_set_hdr(r,"Location",b.c_str());httpd_resp_set_hdr(r,"Cache-Control","no-store");return httpd_resp_send(r,"",0);
}
inline std::string header(httpd_req_t *r,const char *n){char b[80]{};return httpd_req_get_hdr_value_str(r,n,b,sizeof(b))==ESP_OK?b:"";}
struct Form {std::string model,key;~Form(){volatile char *p=key.data();for(size_t i=0;i<key.size();++i)p[i]=0;}};
inline std::string field(std::string_view s,std::string_view name){
  while(!s.empty()){
    const auto part=s.substr(0,s.find('&'));s=part.size()<s.size()?s.substr(part.size()+1):std::string_view{};
    if(part.size()<=name.size()||part.substr(0,name.size())!=name||part[name.size()]!='=')continue;
    const auto v=part.substr(name.size()+1);std::string o;
    for(size_t i=0;i<v.size();++i){
      if(v[i]=='%'&&i+2<v.size()){char h[3]={v[i+1],v[i+2],0};const long c=std::strtol(h,nullptr,16);o+=c?char(c):'?';i+=2;}
      else o+=v[i]=='+'?' ':v[i];}
    return o;
  }
  return {};
}
inline Form form(httpd_req_t *r){
  char b[400]{};size_t n=0;if(r->content_len>=sizeof(b))return {};
  while(n<r->content_len){const int k=httpd_req_recv(r,b+n,r->content_len-n);if(k<=0)return {};n+=size_t(k);}
  return {clean(field({b,n},"model")),field({b,n},"key")};
}
// In the home network every device can open the page. The copy with the Wi-Fi password is therefore only
// handed to somebody who already knows that password. The hotspot admits one guest and needs no question.
inline bool knows_wifi(const std::string &key){
  saved::Credentials c;if(!saved_wifi(c))return false;
  unsigned diff=key.size()!=std::strlen(c.password.data());
  for(size_t i=0;i<key.size()&&i<c.password.size();++i)diff|=unsigned(uint8_t(key[i])^uint8_t(c.password[i]));
  return !diff;
}
inline esp_err_t backup(httpd_req_t *r,bool with_wifi){
  httpd_resp_set_type(r,"application/zip");httpd_resp_set_hdr(r,"Cache-Control","no-store");
  httpd_resp_set_hdr(r,"Content-Disposition",with_wifi?"attachment; filename=\"venta-backup-with-wifi.zip\"":"attachment; filename=\"venta-backup-without-wifi.zip\"");
  const int one=1;::setsockopt(httpd_req_to_sockfd(r),IPPROTO_TCP,TCP_NODELAY,&one,sizeof(one));
  auto out=std::make_unique<std::array<uint8_t,4096>>();size_t have=0;
  auto flush=[&]{const bool ok=!have||httpd_resp_send_chunk(r,reinterpret_cast<const char*>(out->data()),ssize_t(have))==ESP_OK;have=0;return ok;};
  auto sink=[&](const uint8_t *p,size_t n){while(n){const size_t k=std::min(n,out->size()-have);std::memcpy(out->data()+have,p,k);have+=k;p+=k;n-=k;if(have==out->size()&&!flush())return false;}return true;};
  // For the analysis the programs must be readable; the complete copy stays exactly as stored.
  auto read=[&](uint32_t at,uint8_t *d,size_t n){return (facts.flash_encrypted&&!with_wifi?esp_flash_read_encrypted(nullptr,at,d,n):esp_flash_read(nullptr,d,at,n))==ESP_OK;};
  auto lease=[]{return true;};
  const auto result=stream<Sha>(facts,with_wifi,read,sink,lease);
  // A broken-off transfer is shown as failed by the browser, never as a complete file.
  if(result!=venta_backup::Result::ok||!flush())return ESP_FAIL;
  return httpd_resp_send_chunk(r,nullptr,0);
}
inline esp_err_t handle(httpd_req_t *r){
  const std::string host=header(r,"Host"),address=own_address(r);std::string path=r->uri;path=path.substr(0,path.find('?'));
  if(r->method==HTTP_GET){
    if(host!=address){return go(r,address==hotspot_address&&esphome::venta_panel::captive_dns_b135::sign_in_window(host,path)?"/open":"/");}
    if(path=="/state"){
      char b[330];std::snprintf(b,sizeof(b),"{\"way_back\":%s,\"minutes\":%d,\"ah510\":%s,\"chip\":\"%s\",\"flash_mb\":%lu,\"version\":\"%s\"}",facts.can_return?"true":"false",int((left_us()+59999999)/60000000),ah510_layout(facts.parts)?"true":"false",chip_name(facts.chip_model),(unsigned long)(facts.flash_bytes>>20),facts.own_version.c_str());
      httpd_resp_set_type(r,"application/json");httpd_resp_set_hdr(r,"Cache-Control","no-store");return httpd_resp_sendstr(r,b);
    }
    if(path!="/"&&path!="/open")return go(r,"/");
    httpd_resp_set_type(r,"text/html; charset=utf-8");httpd_resp_set_hdr(r,"Cache-Control","no-store");httpd_resp_set_hdr(r,"X-Frame-Options","DENY");
    return httpd_resp_send(r,page_data,ssize_t(page_size));
  }
  // Other pages in the same browser must not be able to start anything.
  if(host!=address||header(r,"Origin")!="http://"+address){httpd_resp_set_status(r,"403 Forbidden");return httpd_resp_sendstr(r,"");}
  if(path=="/return"){
    if(!facts.can_return){httpd_resp_set_status(r,"409 Conflict");return httpd_resp_sendstr(r,"");}
    const auto e=httpd_resp_sendstr(r,"ok");leave=true;return e;
  }
  if(path!="/report"&&path!="/backup/without-wifi"&&path!="/backup/with-wifi"){httpd_resp_set_status(r,"404 Not Found");return httpd_resp_sendstr(r,"");}
  const Form f=form(r);facts.model=f.model;
  if(path=="/backup/with-wifi"&&address!=hotspot_address&&!knows_wifi(f.key)){vTaskDelay(pdMS_TO_TICKS(1000));return go(r,"/?key=wrong");}
  if(path=="/report"){
    const auto t=report(facts);httpd_resp_set_type(r,"text/markdown; charset=utf-8");httpd_resp_set_hdr(r,"Cache-Control","no-store");httpd_resp_set_hdr(r,"Content-Disposition","attachment; filename=\"venta-technical-report.md\"");
    return httpd_resp_send(r,t.data(),ssize_t(t.size()));
  }
  busy=true;const auto e=backup(r,path=="/backup/with-wifi");busy=false;return e;
}
inline bool serve(){
  httpd_handle_t h=nullptr;httpd_config_t c=HTTPD_DEFAULT_CONFIG();
  c.stack_size=12288;c.max_open_sockets=4;c.max_uri_handlers=2;c.lru_purge_enable=true;c.uri_match_fn=httpd_uri_match_wildcard;c.send_wait_timeout=20;
  if(httpd_start(&h,&c)!=ESP_OK)return false;
  const httpd_uri_t get{"/*",HTTP_GET,handle,nullptr},post{"/*",HTTP_POST,handle,nullptr};
  return httpd_register_uri_handler(h,&get)==ESP_OK&&httpd_register_uri_handler(h,&post)==ESP_OK;
}
}
