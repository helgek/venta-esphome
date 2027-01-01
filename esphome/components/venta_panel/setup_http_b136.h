#pragma once
#include "esphome/core/application.h"
#include "integration_runtime_b136.h"
#include "setup_socket_b131.h"
#include "setup_form_b131.h"
#include "recovery_image_b136.h"
#include "compatibility_report_b136.h"
#include <esp_app_desc.h>
#include <esp_chip_info.h>
#include <esp_flash.h>
#include <esp_flash_encrypt.h>
#include <esp_secure_boot.h>
#include <esp_wifi.h>
#include <esp_random.h>
#include <freertos/task.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>
#include "web_assets_b136.h"
#include "original_check_b138.h"
#include "original_restore_esp32_b139.h"
#include <esp_mac.h>
namespace venta_b136_setup {
using namespace venta_backup;
using namespace esphome::venta_panel;
inline constexpr uint16_t port=80;
inline bool protected_ap(httpd_req_t* raw){
  if(!venta_b131_setup::ap_peer(raw))return false;
  wifi_config_t cfg{};
  return esp_wifi_get_config(WIFI_IF_AP,&cfg)==ESP_OK&&
    (cfg.ap.authmode==WIFI_AUTH_WPA2_PSK||cfg.ap.authmode==WIFI_AUTH_WPA2_WPA3_PSK);
}
inline std::string random_token(){
  uint8_t b[32];esp_fill_random(b,sizeof(b));char hex[65];recovery_b136::digest_hex(b,hex);return hex;
}
inline std::string header(httpd_req_t *r,const char *name){
  auto n=httpd_req_get_hdr_value_len(r,name);if(!n||n>160)return {};
  std::string b(n+1,'\0');if(httpd_req_get_hdr_value_str(r,name,b.data(),b.size())!=ESP_OK)return {};
  b.resize(n);return b;
}
inline std::string own_ip(httpd_req_t *r){
  sockaddr_storage l{};socklen_t n=sizeof(l);uint32_t ip=0;
  if(getsockname(httpd_req_to_sockfd(r),reinterpret_cast<sockaddr*>(&l),&n)!=0||!ipv4_address(l,ip))return {};
  char b[16];std::snprintf(b,sizeof(b),"%u.%u.%u.%u",unsigned(ip>>24),unsigned((ip>>16)&255),unsigned((ip>>8)&255),unsigned(ip&255));
  return b;
}
inline bool correct_host(httpd_req_t *r,bool ap){
  const auto h=header(r,"Host"),ip=own_ip(r);
  return !ip.empty()&&(h==ip||h==ip+":80"||(!ap&&(h==std::string(esphome::App.get_name().c_str())+".local"||venta_api_b138::own_name(h))));
}
inline bool body(httpd_req_t *r,std::string &out){
  if(!r->content_len||r->content_len>512||header(r,"Content-Type").rfind("application/x-www-form-urlencoded",0)!=0)return false;
  out.resize(r->content_len);size_t pos=0;
  while(pos<out.size()){
    const int n=httpd_req_recv(r,&out[pos],out.size()-pos);if(n<=0)return false;pos+=size_t(n);
  }
  return true;
}
inline bool field(std::string_view form,std::string_view name,std::string &out,size_t max){
  while(!form.empty()){
    const auto e=form.find('&');const auto part=form.substr(0,e);
    if(part.size()>name.size()&&part.substr(0,name.size())==name&&part[name.size()]=='=')
      return venta_b131_setup::decode(part.substr(name.size()+1),out,max);
    if(e==std::string_view::npos)break;
    form.remove_prefix(e+1);
  }
  return false;
}
inline bool recoverable_chip(){
  uint32_t size=0;
  return !esp_flash_encryption_enabled()&&!esp_secure_boot_enabled()&&
    esp_flash_get_size(nullptr,&size)==ESP_OK&&size==recovery_b136::flash_size;
}
class Http {
  static constexpr uint64_t form_ms=1800000;
  httpd_handle_t server_=nullptr;
  std::string token_;
  uint64_t issued_=0;
  client_b136::Memory seen_; // HTTP task only
  std::string program_sum_;uint32_t program_bytes_=0;bool program_checked_=false;
  std::atomic<uint32_t> requests_{0},backup_started_{0},backup_completed_{0};
  static auto& access(){return web_access_b135::access();}
  static esp_err_t plain(httpd_req_t *r,const char *status,const char *message){
    httpd_resp_set_status(r,status);httpd_resp_set_type(r,"text/plain; charset=utf-8");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    return httpd_resp_sendstr(r,message);
  }
  static esp_err_t go(httpd_req_t *r,const char *path){
    const std::string to="http://"+own_ip(r)+path;
    httpd_resp_set_status(r,"302 Found");httpd_resp_set_hdr(r,"Location",to.c_str());
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    return httpd_resp_sendstr(r,"Venta");
  }
  static void page_headers(httpd_req_t *r,const char *type){
    httpd_resp_set_type(r,type);httpd_resp_set_hdr(r,"Referrer-Policy","same-origin");
    httpd_resp_set_hdr(r,"X-Content-Type-Options","nosniff");
    httpd_resp_set_hdr(r,"Content-Security-Policy","default-src 'none'; style-src 'self' 'unsafe-inline'; script-src 'self'; connect-src 'self'; img-src data:; frame-ancestors 'none'; base-uri 'none'; form-action 'self'");
  }
  // Fixed files; the browser keeps them until the firmware changes.
  static esp_err_t asset(httpd_req_t *r,const venta_b136_web::File &f){
    page_headers(r,f.type);httpd_resp_set_hdr(r,"Cache-Control","no-cache");httpd_resp_set_hdr(r,"ETag",venta_b136_web::etag);
    if(header(r,"If-None-Match")==venta_b136_web::etag){httpd_resp_set_status(r,"304 Not Modified");return httpd_resp_send(r,nullptr,0);}
    for(size_t i=0;i<f.count;++i)if(httpd_resp_send_chunk(r,f.parts[i].data(),f.parts[i].size())!=ESP_OK)return ESP_FAIL;
    return httpd_resp_send_chunk(r,nullptr,0);
  }
  // Answer to a form sent by the page script. The text is an English key the page translates.
  static esp_err_t answer(httpd_req_t *r,bool ok,const char *message){
    httpd_resp_set_type(r,"application/json");httpd_resp_set_hdr(r,"Cache-Control","no-store");
    const std::string j=std::string("{\"ok\":")+(ok?"true":"false")+",\"m\":\""+message+"\"}";
    return httpd_resp_send(r,j.data(),j.size());
  }
  static esp_err_t portal(httpd_req_t *r){
    page_headers(r,"text/html; charset=utf-8");httpd_resp_set_hdr(r,"Cache-Control","no-store");
    const auto page=venta_b136_web::portal(header(r,"Accept-Language"));
    return httpd_resp_send(r,page.data(),page.size());
  }
  static std::string cookie(httpd_req_t *r){
    char v[80];size_t n=sizeof(v);
    return httpd_req_get_cookie_val(r,"venta",v,&n)==ESP_OK?std::string(v):std::string();
  }
  // The hotspot itself already requires the password.
  static bool unlocked(httpd_req_t *r,bool ap){return ap||access().session(cookie(r),venta_b125::now());}
  // Errors of a download come back to the page, never as a bare text page.
  static esp_err_t refused(httpd_req_t *r){return go(r,"/?e=1#settings");}
  // The other program slot, whatever its content; nullptr unless it is a complete image.
  static const esp_partition_t *unknown_app(uint32_t &bytes){
    const auto *p=venta_b136::original.part;if(!p)return nullptr;
    esp_partition_pos_t pos{p->address,p->size};esp_image_metadata_t meta{};
    if(esp_image_verify(ESP_IMAGE_VERIFY_SILENT,&pos,&meta)!=ESP_OK||!meta.image_len||meta.image_len>slot_size||meta.image_len>p->size)return nullptr;
    bytes=meta.image_len;return p;
  }
  struct Flash {bool read(uint32_t a,uint8_t *p,size_t n){return esp_flash_read(nullptr,p,a,n)==ESP_OK;}};
  using OriginalImage=venta_b138::OriginalCheck<Flash>;
  enum class File{App,Reset,Private};
  esp_err_t download(httpd_req_t *raw,File what){
    const bool unknown=venta_b136::is_unknown(),image=what!=File::App;
    const bool layout=settings_nvs::reviewed_layout(settings_nvs::ProbeBoot::OriginalSelectedForReadOnlyReturn)||(unknown&&settings_nvs::reviewed_layout(settings_nvs::ProbeBoot::ReplacementSelected));
    // Without the reviewed layout settings cannot be left out safely: refuse that file.
    if(venta_b136::alone())return refused(raw); // there is no original left to copy
    if(image&&(!recoverable_chip()||(!layout&&(what==File::Reset||!unknown))))return refused(raw);
    MutationGate::Lease locked(venta_b136::lease_gate());
    if(!locked()||!venta_b136::backup_ready()||(!unknown&&!reviewed_original_partition(BootSelection::original_return)))return refused(raw);
    unsigned checks=0;
    auto lease=[&](){
      if(++checks%128==0){vTaskDelay(1);
        if(!venta_b131_setup::local_peer(raw)||(!unknown&&!reviewed_original_partition(BootSelection::original_return)))return false;}
      return locked()&&venta_b136::backup_ready();
    };
    bool started=false;
    auto sink=[&](const uint8_t *p,size_t n){
      if(!started){
        if(httpd_resp_set_type(raw,"application/zip")!=ESP_OK||
          httpd_resp_set_hdr(raw,"Cache-Control","no-store")!=ESP_OK||
          httpd_resp_set_hdr(raw,"Content-Disposition",what==File::Private?"attachment; filename=\"venta-original-recovery-private.zip\"":what==File::Reset?"attachment; filename=\"venta-original-recovery-reset.zip\"":"attachment; filename=\"venta-original-app.zip\"")!=ESP_OK)return false;
        started=true;
      }
      const bool ok=httpd_resp_send_chunk(raw,reinterpret_cast<const char*>(p),n)==ESP_OK;
      if(n==chunk_size)vTaskDelay(1);
      return ok;
    };
    ++backup_started_;
    Result result=Result::denied;
    auto flash=[](uint32_t offset,uint8_t *p,size_t n){return esp_flash_read(nullptr,p,offset,n)==ESP_OK;};
    if(image){
      const auto kind=what==File::Reset?recovery_b136::Kind::reset_settings:layout?recovery_b136::Kind::retain_settings:recovery_b136::Kind::raw_copy;
      // Reviewed device: check the original app again before streaming.
      if(unknown||(inspect_ah510_original(lease,BootSelection::original_return)==Result::ok&&
         app0_integrity::verify_live(settings_nvs::ProbeBoot::OriginalSelectedForReadOnlyReturn)==app0_integrity::Result::Match))
        result=recovery_b136::stream<EspSha>(kind,flash,sink,lease);
    }else if(unknown){
      uint32_t bytes=0;std::string sum;
      if(const auto *p=unknown_app(bytes);p&&digest(p,bytes,lease,sum)){
        auto read=[&](uint32_t off,uint8_t *b,size_t n){return off<=bytes&&n<=bytes-off&&esp_partition_read(p,off,b,n)==ESP_OK;};
        result=stream_reviewed_app<EspSha>(Image{bytes,sum.c_str()},Mode::private_firmware_only,read,sink,lease);
      }
    }else result=export_ah510_original(Mode::private_firmware_only,sink,lease,BootSelection::original_return);
    if(result==Result::ok){
      if(httpd_resp_send_chunk(raw,nullptr,0)==ESP_OK){++backup_completed_;return ESP_OK;}
    }else if(!started)return refused(raw);
    return ESP_FAIL;
  }
  template<class Lease> static bool digest(const esp_partition_t *p,uint32_t bytes,Lease &lease,std::string &out){
    EspSha sha;uint8_t b[chunk_size],d[32];char hex[65];if(!sha.start())return false;
    for(uint32_t off=0;off<bytes;off+=chunk_size){
      const size_t n=std::min<size_t>(chunk_size,bytes-off);
      if(!lease()||esp_partition_read(p,off,b,n)!=ESP_OK||!sha.update(b,n))return false;
      if(off%(chunk_size*128)==0)vTaskDelay(1);
    }
    if(!sha.finish(d))return false;
    recovery_b136::digest_hex(d,hex);out=hex;return true;
  }
  std::string report(){
    using namespace report_b136;Facts f;const auto m=model_b111::gate().state();
    f.recognized=!venta_b136::is_unknown();f.replaced=venta_b136::alone();f.confirmed=m==model_b111::State::Confirmed;f.own_risk=venta_b136::risk.load();f.can_return=venta_b136::can_return();
    f.reference_layout=f.replaced?settings_nvs::reviewed_table():settings_nvs::reviewed_layout(settings_nvs::ProbeBoot::OriginalSelectedForReadOnlyReturn)||settings_nvs::reviewed_layout(settings_nvs::ProbeBoot::ReplacementSelected);
    if(f.replaced){}
    else if(f.recognized){f.image_bytes=ah510_reference.bytes;f.sha256=ah510_reference.sha256;}
    else{
      if(!program_checked_){program_checked_=true;auto always=[](){return true;};uint32_t n=0;const auto *p=unknown_app(n);if(p&&digest(p,n,always,program_sum_))program_bytes_=n;}
      f.sha256=program_sum_;f.image_bytes=program_bytes_;
      esp_app_desc_t d{};if(venta_b136::original.part&&esp_ota_get_partition_description(venta_b136::original.part,&d)==ESP_OK){
        f.version=std::string(d.version,strnlen(d.version,sizeof(d.version)));f.built=std::string(d.date,strnlen(d.date,sizeof(d.date)))+" "+std::string(d.time,strnlen(d.time,sizeof(d.time)));f.project=std::string(d.project_name,strnlen(d.project_name,sizeof(d.project_name)));f.idf=std::string(d.idf_ver,strnlen(d.idf_ver,sizeof(d.idf_ver)));}
    }
    { // the complete table, for every device
        auto it=esp_partition_find(ESP_PARTITION_TYPE_ANY,ESP_PARTITION_SUBTYPE_ANY,nullptr);
        for(unsigned i=0;it&&i<24;++i,it=esp_partition_next(it)){const auto *p=esp_partition_get(it);f.parts.push_back({p->label,unsigned(p->type),unsigned(p->subtype),p->address,p->size,p->encrypted});}
        if(it)esp_partition_iterator_release(it);
    }
    std::sort(f.parts.begin(),f.parts.end(),[](const Part &a,const Part &b){return a.address<b.address;});
    esp_chip_info_t c{};esp_chip_info(&c);f.chip_model=unsigned(c.model);f.chip_revision=c.revision;f.cores=c.cores;f.features=unsigned(c.features);esp_flash_read_id(nullptr,&f.flash_id);f.flash_encrypted=esp_flash_encryption_enabled();f.secure_boot=esp_secure_boot_enabled();
    if(const auto *p=esp_ota_get_running_partition())f.running_at=p->address;
    if(const auto *p=esp_ota_get_boot_partition())f.next_at=p->address;
    {const auto *d=esp_app_get_description();char v[72];std::snprintf(v,sizeof(v),"B138 %.16s %08lx",d->version,(unsigned long)venta_b136::build_id());f.own=v;}
    f.reset=venta_b136::word_reset();f.technical=venta_b136::diagnostics();const auto seen=venta_b136::parts_seen();f.touched=seen.touched;f.display=seen.display;f.climate=seen.climate;f.climate_id=seen.id;
    esp_flash_get_size(nullptr,&f.flash_bytes);
    return draft(f);
  }
  esp_err_t control(httpd_req_t *r,bool ap){
    std::string raw,k,v;
    if(!body(r,raw)||!field(raw,"k",k,16)||!field(raw,"v",v,8)||v.empty())return plain(r,"400 Bad Request","Invalid request.");
    char *end=nullptr;const float x=std::strtof(v.c_str(),&end);
    if(!end||*end||!std::isfinite(x))return plain(r,"400 Bad Request","Invalid value.");
    using W=venta_b136::Web;
    const W kind=k=="mode"?W::Mode:k=="stage"?W::Stage:k=="target"?W::Target:k=="brightness"?W::Brightness:k=="dim"?W::Dim:k=="service"?W::Service:k=="sleep_display"?W::SleepDisplay:k=="press"?W::Press:k=="restart"?W::Restart:k=="restart_every"?W::RestartEvery:k=="resume"?W::Resume:k=="running_black"?W::RunningBlack:k=="keep_address"?W::KeepAddress:k=="log_level"?W::LogLevel:k=="timer"?W::Timer:k=="auto_limit"?W::AutoLimit:k=="keys_locked"?W::Lock:k=="fix_humidity"?W::FixHumidity:k=="fix_temperature"?W::FixTemperature:W::None;
    if(kind==W::None)return plain(r,"400 Bad Request","Unknown control.");
    const uint32_t before=venta_b136::web_done.load();
    if(!venta_b136::web_post(kind,x))return plain(r,"503 Service Unavailable","Busy. Try again.");
    for(int i=0;i<50&&venta_b136::web_done.load()==before;++i)vTaskDelay(pdMS_TO_TICKS(20));
    return state(r,ap);
  }
  // Same rights as the page in the home network: operate and view, no setup and no files.
  esp_err_t telemetry(httpd_req_t *r){
    const char *q=std::strchr(r->uri,'?');
    if(q&&std::strcmp(q,"?request=set")==0){
      if(!r->content_len||r->content_len>512||header(r,"Content-Type").rfind("application/json",0)!=0)return plain(r,"400 Bad Request","Invalid request.");
      std::string raw(r->content_len,'\0');size_t at=0;
      while(at<raw.size()){const int n=httpd_req_recv(r,&raw[at],raw.size()-at);if(n<=0)return ESP_FAIL;at+=size_t(n);}
      venta_api_b138::Request want;
      if(!venta_api_b138::Parser::parse(raw,want))return plain(r,"400 Bad Request","Invalid request.");
      if(want.any()){
        const uint32_t before=venta_b136::web_done.load();
        for(int i=0;i<25&&!venta_b136::api_post(want);++i){if(i==24)return plain(r,"503 Service Unavailable","Busy. Try again.");vTaskDelay(pdMS_TO_TICKS(20));}
        for(int i=0;i<50&&venta_b136::web_done.load()==before;++i)vTaskDelay(pdMS_TO_TICKS(20));
      }
    }
    const auto j=venta_b136::api_snapshot();
    if(j.empty())return plain(r,"503 Service Unavailable","Not available.");
    httpd_resp_set_type(r,"application/json");httpd_resp_set_hdr(r,"Cache-Control","no-store");
    return httpd_resp_send(r,j.data(),j.size());
  }
  static uint32_t peer(httpd_req_t *r){
    sockaddr_storage p{};socklen_t n=sizeof(p);uint32_t ip=0;
    return getpeername(httpd_req_to_sockfd(r),reinterpret_cast<sockaddr*>(&p),&n)==0&&ipv4_address(p,ip)?ip:0;
  }
  esp_err_t state(httpd_req_t *r,bool ap){
    const auto common=venta_b136::web_snapshot();
    if(common.empty())return plain(r,"503 Service Unavailable","Starting.");
    const bool open=unlocked(r,ap);
    if(open&&(token_.empty()||!fresh(venta_b125::now(),issued_,form_ms))){token_=random_token();issued_=venta_b125::now();}
    std::string j="{"+common+",\"unlocked\":"+(open?"true":"false")+",\"default_password\":"+(access().is_default()?"true":"false")+",\"form\":\""+(open?token_:std::string())+"\",\"clients\":[";
    const auto self=peer(r);bool first=true;
    for(const auto &c:venta_b136::client_snapshot()){if(!first)j+=',';first=false;j+=client_b136::json(c,seen_.find(c.ip),self);}
    j+=']';j+=std::string(",\"checked\":")+(open&&checked()?"true":"false")+",\"restore\":\""+(!venta_b136::alone()?"":venta_b139::first_slot_runs()?"prepare":"ready")+"\",\"updates\":"+(venta_b139::built()?"true":"false");
    if(venta_b139::built())j+=",\"updating\":"+std::string(venta_b136::updating.load()?"true":"false")+",\"name\":\""+client_b136::escape(esphome::App.get_name().c_str())+"\"";
    if(open)j+=",\"original_network\":\""+client_b136::escape(wifi_import_b136::saved_name())+"\"";
    if(open&&venta_b136::is_unknown()){
      j+=",\"report\":\"";for(char c:report()){if(c=='\n')j+="\\n";else if(c!='"'&&c!='\\'&&uint8_t(c)>=32)j+=c;}j+='"';
    }
    j+='}';
    httpd_resp_set_type(r,"application/json");httpd_resp_set_hdr(r,"Cache-Control","no-store");
    return httpd_resp_send(r,j.data(),j.size());
  }
  // Log lines after the given number: {"now":seconds,"lines":[[number,second,level,"text"],...]}
  esp_err_t log(httpd_req_t *r,bool ap){
    if(!unlocked(r,ap))return plain(r,"403 Forbidden","Enter the password first.");
    const char *q=std::strstr(r->uri,"?after=");uint32_t after=q?uint32_t(std::strtoul(q+7,nullptr,10)):0;
    httpd_resp_set_type(r,"application/json");httpd_resp_set_hdr(r,"Cache-Control","no-store");
    auto &ring=venta_log_b138::ring();std::string part="{\"now\":"+std::to_string(ring.second(venta_b136::ms()))+",\"lines\":[";
    venta_log_b138::Line l;
    for(uint32_t n=0;n<venta_log_b138::Ring::lines&&ring.after(after,l);++n){
      after=l.number;
      part+=(n?",[":"[")+std::to_string(l.number)+","+std::to_string(l.second)+","+std::to_string(l.level)+",\""+client_b136::escape(std::string(l.view()))+"\"]";
      if(part.size()>1200){if(httpd_resp_send_chunk(r,part.data(),ssize_t(part.size()))!=ESP_OK)return ESP_FAIL;part.clear();}
    }
    part+="]}";
    if(httpd_resp_send_chunk(r,part.data(),ssize_t(part.size()))!=ESP_OK)return ESP_FAIL;
    return httpd_resp_send_chunk(r,nullptr,0);
  }
  esp_err_t get(httpd_req_t *r,bool ap,const std::string &path){
    const auto host=header(r,"Host");
    if(ap)seen_.note(peer(r),agent(r),host,path);
    // Any other name typed in the hotspot, or any unknown path, leads to the start page.
    // The sign-in window of a phone or Mac shows only the address to copy.
    if(ap&&!correct_host(r,ap)&&captive_dns_b135::sign_in_window(host,path))return go(r,"/open");
    if(ap&&path=="/open")return portal(r);
    if(!correct_host(r,ap))return go(r,"/");
    if(path=="/state")return state(r,ap);
    if(const auto *f=venta_b136_web::find(path))return asset(r,*f);
    if(path=="/setup/log")return log(r,ap);
    if(path=="/history"){
      const auto j=venta_b136::history_json();httpd_resp_set_type(r,"application/json");httpd_resp_set_hdr(r,"Cache-Control","no-store");
      return httpd_resp_send(r,j.data(),ssize_t(j.size()));
    }
    if(path=="/venta/diagnostics"){
      const auto d=venta_b136::diagnostics()+"\n\nLive raw data: only limited information about the current state of this device.\nTo evaluate whether another device is suitable for this firmware, the technical report is required (Settings, Help and support).\n";
      httpd_resp_set_type(r,"text/plain; charset=utf-8");httpd_resp_set_hdr(r,"Cache-Control","no-store");
      return httpd_resp_send(r,d.data(),d.size());
    }
    return go(r,"/");
  }
  uint64_t checked_=0; // time of the last matching upload, this browser session of the device only
  bool checked(){return checked_&&fresh(venta_b125::now(),checked_,form_ms);}
  // The uploaded backup is compared with the original on this device while it arrives.
  esp_err_t check_original(httpd_req_t *r,bool ap){
    if(!unlocked(r,ap)||!fresh(venta_b125::now(),issued_,form_ms)||!token_equal(token_,header(r,"X-Token")))return answer(r,false,"Enter the password first.");
    checked_=0;
    if(venta_b136::alone())return answer(r,false,"Not possible right now. Please try again.");
    if(r->content_len<OriginalImage::image||r->content_len>OriginalImage::image+65536)
      return answer(r,false,r->content_len&&r->content_len<OriginalImage::image?venta_b138::verdict_text(venta_b138::Verdict::ProgramOnly):venta_b138::verdict_text(venta_b138::Verdict::Format));
    MutationGate::Lease locked(venta_b136::lease_gate());
    std::array<uint8_t,6> mac{};
    if(!locked()||!venta_b136::backup_ready()||!reviewed_original_partition(BootSelection::original_return)||esp_read_mac(mac.data(),ESP_MAC_WIFI_STA)!=ESP_OK)return answer(r,false,"Not possible right now. Please try again.");
    Flash flash;OriginalImage check(flash,mac);std::vector<char> b(2048);
    size_t left=r->content_len;unsigned rounds=0,waits=0;
    while(left){
      const int n=httpd_req_recv(r,b.data(),std::min(left,b.size()));
      if(n==HTTPD_SOCK_ERR_TIMEOUT&&++waits<4)continue;
      if(n<=0||!locked()||!venta_b136::backup_ready())return ESP_FAIL;
      waits=0;left-=size_t(n);
      if(!check.feed(reinterpret_cast<const uint8_t*>(b.data()),size_t(n)))break;
      if(++rounds%16==0)vTaskDelay(1);
    }
    const auto v=check.result();const bool good=v==venta_b138::Verdict::Good;
    if(good)checked_=venta_b125::now();
    return answer(r,good,venta_b138::verdict_text(v));
  }
  // Brings the Venta Original Firmware back from an uploaded backup. This firmware stays selected until the
  // slot is complete and checked; an interrupted upload therefore changes nothing for the next start.
  esp_err_t restore_original(httpd_req_t *r,bool ap){
    using venta_b138::Verdict;const char *later="Not possible right now. Please switch the device off first.";
    if(!unlocked(r,ap)||!fresh(venta_b125::now(),issued_,form_ms)||!token_equal(token_,header(r,"X-Token")))return answer(r,false,"Enter the password first.");
    if(header(r,"X-Attestation")!="assembled-filled-stopped")return answer(r,false,"Please try again.");
    if(r->content_len<venta_b138::image_size||r->content_len>venta_b138::image_size+65536)
      return answer(r,false,venta_b138::verdict_text(r->content_len&&r->content_len<venta_b138::image_size?Verdict::ProgramOnly:Verdict::Format));
    MutationGate::Lease locked(venta_b136::lease_gate());
    if(!locked()||!venta_b136::restore_ready()||!select_running())return answer(r,false,later);
    venta_b136::updating.store(true);
    ESP_LOGW("venta","Writing the Venta Original Firmware from a backup");
    venta_b139::RestoreSlot slot;venta_b138::OriginalRestore<venta_b139::RestoreSlot> restore(slot);std::vector<char> b(2048);
    size_t left=r->content_len;unsigned rounds=0,waits=0;bool lost=false;
    while(left){
      const int n=httpd_req_recv(r,b.data(),std::min(left,b.size()));
      if(n==HTTPD_SOCK_ERR_TIMEOUT&&++waits<4)continue;
      if(n<=0){lost=true;break;}
      waits=0;left-=size_t(n);
      if(!restore.feed(reinterpret_cast<const uint8_t*>(b.data()),size_t(n)))break;
      if(++rounds%4==0)vTaskDelay(1);
    }
    const auto v=restore.result();
    if(v!=Verdict::Good){
      venta_b136::updating.store(false);
      ESP_LOGW("venta","Venta Original Firmware not restored. This version stays in use");
      if(lost)return ESP_FAIL;
      return answer(r,false,v==Verdict::NotOriginal?"This backup does not contain the Venta Original Firmware 1.0.0.6.":venta_b138::verdict_text(v));
    }
    ESP_LOGW("venta","Venta Original Firmware restored, restarting with it");
    const auto sent=answer(r,true,"The Venta Original Firmware is back. The device restarts with it now.");
    venta_b136::written.store(1);return sent;
  }
  static bool select_running(){
    const auto *own=esp_ota_get_running_partition(),*next=esp_ota_get_boot_partition();
    return own&&next&&(own->address==next->address||esp_ota_set_boot_partition(own)==ESP_OK);
  }
  esp_err_t restore_prepare(httpd_req_t *r){
    MutationGate::Lease locked(venta_b136::lease_gate());
    if(!locked()||!venta_b136::restore_ready()||!venta_b139::first_slot_runs()||!select_running())return answer(r,false,"Not possible right now. Please switch the device off first.");
    venta_b136::updating.store(true);ESP_LOGW("venta","Copying this firmware to the second partition");
    unsigned n=0;
    if(!venta_b139::move_to_second_slot([&n]{if(++n%4==0)vTaskDelay(1);})){
      select_running();venta_b136::updating.store(false);return answer(r,false,"Not possible right now. Please try again.");}
    const auto sent=answer(r,true,"Restarting…");venta_b136::written.store(2);return sent;
  }
  esp_err_t overwrite(httpd_req_t *r,const std::string &raw,const std::string &token){
    std::string value,extra;
    if(venta_b136::alone()||!field(raw,"value",value,1)||value.size()!=1||value[0]<'0'||value[0]>'2')return answer(r,false,"Please try again.");
    if(value=="1"&&!checked())return answer(r,false,"Please check a backup first.");
    if(value=="2"){
      if(!field(raw,"accept",extra,20)||extra!="without-backup")return answer(r,false,"Please try again.");
      extra.clear();const bool have=field(raw,"password",extra,63);
      const auto l=access().confirm(have?extra:"",venta_b125::now());venta_b131_setup::clear(extra);
      if(l!=web_access_b135::Login::Ok)return answer(r,false,l==web_access_b135::Login::Locked?"Too many attempts. Wait 30 seconds.":"Wrong password.");
    }
    (void)token;
    const int want=value[0]-'0';venta_b136::overwrite_request.store(want);
    for(int i=0;i<100&&venta_b136::overwrite_request.load()>=0;++i)vTaskDelay(pdMS_TO_TICKS(20));
    venta_b136::overwrite_request.store(-1);
    const bool ok=venta_b136::overwrite_state.load()==want;
    return answer(r,ok,ok?want?"The original firmware may now be overwritten.":"The original firmware is protected again.":"Not possible right now. Please try again.");
  }
  static std::string agent(httpd_req_t *r){
    auto n=httpd_req_get_hdr_value_len(r,"User-Agent");if(!n||n>400)return {};
    std::string b(n+1,'\0');if(httpd_req_get_hdr_value_str(r,"User-Agent",b.data(),b.size())!=ESP_OK)return {};
    b.resize(n);return b;
  }
  esp_err_t post(httpd_req_t *r,bool ap,const std::string &path){
    // Programs such as Home Assistant send no Origin; browsers always do.
    if(path=="/api/telemetry"&&correct_host(r,ap)&&header(r,"Origin").empty())return telemetry(r);
    if(!correct_host(r,ap)||header(r,"Origin")!="http://"+header(r,"Host"))return plain(r,"403 Forbidden","Request rejected.");
    if(path=="/control")return control(r,ap);
    if(path=="/setup/original-check")return check_original(r,ap);
    if(path=="/setup/original-restore")return restore_original(r,ap);
    std::string raw,token,value;
    if(!body(r,raw))return plain(r,"403 Forbidden","Invalid form.");
    if(path=="/login"){
      const auto fresh_session=random_token();
      const bool have=field(raw,"password",value,63);
      const auto result=access().login(have?value:"",fresh_session,venta_b125::now());
      venta_b131_setup::clear(raw);venta_b131_setup::clear(value);
      if(result==web_access_b135::Login::Locked)return answer(r,false,"Too many attempts. Wait 30 seconds.");
      if(result!=web_access_b135::Login::Ok)return answer(r,false,"Wrong password.");
      const std::string c="venta="+fresh_session+"; HttpOnly; SameSite=Strict; Path=/; Max-Age=1800";
      httpd_resp_set_hdr(r,"Set-Cookie",c.c_str());return answer(r,true,"");
    }
    if(path=="/moved"){
      const auto kept=access().take_over(field(raw,"once",value,64)?value:"",venta_b125::now());
      if(kept.empty())return answer(r,false,"");
      const std::string c="venta="+kept+"; HttpOnly; SameSite=Strict; Path=/; Max-Age=1800";
      httpd_resp_set_hdr(r,"Set-Cookie",c.c_str());return answer(r,true,"");
    }
    const bool file=path=="/setup/backup"||path=="/setup/recovery-reset"||path=="/setup/recovery-private"||path=="/setup/report";
    auto no=[&](const char *m){return file?refused(r):answer(r,false,m);};
    if(!unlocked(r,ap))return no("Enter the password first.");
    if(!field(raw,"token",token,64)||!fresh(venta_b125::now(),issued_,form_ms)||!token_equal(token_,token))
      return no("Please try again.");
    if(path=="/setup/wifi"){
      std::string ssid,pw;
      const bool valid=venta_b131_setup::parse(raw,token,ssid,pw);
      venta_b131_setup::clear(raw);
      MutationGate::Lease locked(venta_b136::lease_gate());
      const bool ok=valid&&locked()&&venta_b136::setup_ready()&&wifi_setup_b115::setup().request(ssid,pw,true);
      venta_b131_setup::clear(pw);venta_b131_setup::clear(ssid);
      if(ok)venta_b136::join_result.store(0);
      return answer(r,ok,ok?"The Wi-Fi symbol blinks while the device connects.":"Not possible right now. Please try again.");
    }
    if(path=="/setup/wifi-saved"){
      MutationGate::Lease locked(venta_b136::lease_gate());bool ok=false;
      if(field(raw,"which",value,8)&&locked()&&venta_b136::setup_ready()){
        if(value=="last"&&wifi_b135::control().active()){wifi_b135::control().request_end();ok=true;}
        else if(value=="none"){venta_b136::wifi_none.store(true);return answer(r,true,"Saved. The device keeps its hotspot.");}
        else if(value=="original"){
          wifi_import_b136::Credentials c;
          ok=wifi_import_b136::read(c)==wifi_import_b136::Outcome::Imported&&wifi_setup_b115::setup().request(c.ssid.data(),c.password.data(),true);
          if(ok)venta_b136::join_result.store(0);
        }
      }
      return answer(r,ok,ok?"The Wi-Fi symbol blinks while the device connects.":"Not possible right now. Please try again.");
    }
    if(path=="/setup/address"){
      address_b138::Plan p;std::string mode;bool ok=field(raw,"mode",mode,8);
      if(ok&&mode=="fixed"){
        for(auto [name,to]:{std::pair{"ip",&p.ip},{"mask",&p.mask},{"gateway",&p.gateway},{"dns",&p.dns}}){
          const auto v=field(raw,name,value,15)?address_b138::parse(value):std::nullopt;ok=ok&&v.has_value();if(v)*to=*v;
        }
        ok=ok&&p.set()&&address_b138::valid(p);
      }else ok=ok&&mode=="router";
      if(!ok)return answer(r,false,"Please check the addresses.");
      if(ap)return answer(r,false,"Not possible right now. Please try again.");
      const uint32_t before=venta_b136::address_done.load();
      {std::lock_guard<std::mutex> l(venta_b136::web_mutex);venta_b136::address_wish=p;}
      for(int i=0;i<100&&venta_b136::address_done.load()==before;++i)vTaskDelay(pdMS_TO_TICKS(20));
      using Ph=address_b138::Phase;using Re=address_b138::Result;
      if(venta_b136::address_done.load()==before||venta_b136::address_result.load()==255)return answer(r,false,"Not possible right now. Please try again.");
      if(!p.set())return answer(r,true,"The device gets its address from the router again. This page may lose the connection.");
      for(int i=0;i<200&&venta_b136::address_phase.load()==uint8_t(Ph::Probe);++i)vTaskDelay(pdMS_TO_TICKS(20));
      const auto ph=Ph(venta_b136::address_phase.load());const auto re=Re(venta_b136::address_result.load());
      if(ph==Ph::Ready||ph==Ph::Trial||re==Re::Kept){
        const auto once=random_token();const bool kept=access().hand_over(once,venta_b125::now());
        const std::string m="The device changes to the new address. Please confirm it there within 2 minutes."+(kept?"\",\"once\":\""+once:std::string{});
        return answer(r,true,m.c_str());
      }
      return answer(r,false,re==Re::Taken?"Another device already uses this address.":re==Re::WrongNet?"This address does not fit your network.":"Not possible right now. Please try again.");
    }
    if(path=="/setup/stay"){
      if(venta_b136::boot!=venta_b136::Boot::Known||model_b111::gate().state()!=model_b111::State::Confirmed||!venta_b136::keeper.usable()||!field(raw,"value",value,1)||(value!="0"&&value!="1"&&value!="2"))return answer(r,false,"Not possible right now. Please try again.");
      std::string accept;
      if(value=="2"&&(!field(raw,"accept",accept,8)||accept!="lasting"))return answer(r,false,"Please confirm the notice.");
      venta_b136::stay_wish.store(value[0]-'0');
      for(int i=0;i<60&&venta_b136::lasting.wish()!=venta_b138::Stay(value[0]-'0');++i)vTaskDelay(pdMS_TO_TICKS(20));
      return answer(r,true,"Saved.");
    }
    if(path=="/setup/restart"){
      int none=0;venta_b136::restart_request.compare_exchange_strong(none,1);
      for(int i=0;i<150&&venta_b136::restart_request.load()==1;++i)vTaskDelay(pdMS_TO_TICKS(20));
      const bool ok=venta_b136::restart_request.exchange(0)==2;
      return answer(r,ok,ok?"Restarting…":"Not possible right now. Please switch the device off first.");
    }
    if(path=="/setup/restore-prepare")return restore_prepare(r);
    if(path=="/setup/ha-reset"){
      if(!venta_b138::api_key_exchange)return answer(r,false,"Not possible right now. Please try again.");
      venta_b136::key_reset.store(1);
      for(int i=0;i<150&&venta_b136::key_reset.load()==1;++i)vTaskDelay(pdMS_TO_TICKS(20));
      const bool ok=venta_b136::key_reset.exchange(0)==2;
      return answer(r,ok,ok?"The connection was reset. Add the device again in Home Assistant.":"Not possible right now. Please try again.");
    }
    if(path=="/setup/password"){
      std::string repeat;
      const bool same=field(raw,"password",value,63)&&field(raw,"repeat",repeat,63)&&value==repeat;
      const bool ok=same&&access().change(value);
      venta_b131_setup::clear(raw);venta_b131_setup::clear(value);venta_b131_setup::clear(repeat);
      return answer(r,ok,ok?"Password changed.":same?"8 to 63 characters, no spaces.":"The two passwords are not the same.");
    }
    if(path=="/setup/overwrite"){const auto e=overwrite(r,raw,token);venta_b131_setup::clear(raw);return e;}
    if(path=="/setup/erase"){
      if(!field(raw,"accept",value,8)||value!="erase"||!venta_b136::keeper.usable()||venta_b136::bridge().state().view.settings.mode!=integrated_b107::Mode::Off)return answer(r,false,"Not possible right now. Please try again.");
      venta_b136::erased.store(false);venta_b136::erase_request.store(true);
      for(int i=0;i<100&&!venta_b136::erased.load();++i)vTaskDelay(pdMS_TO_TICKS(20));
      const bool ok=venta_b136::erased.load();
      return answer(r,ok,ok?"All settings erased. This applies from the next start.":"Not possible right now. Please try again.");
    }
    if(path=="/setup/model"){
      MutationGate::Lease locked(venta_b136::lease_gate());
      const bool ok=locked()&&field(raw,"model",value,8)&&!wifi_setup_b115::setup().busy()&&!venta_b136::return_busy()&&model_b111::gate().request(value);
      return answer(r,ok,ok?"":"Not possible right now. Please try again.");
    }
    if(path=="/setup/risk"){
      const bool lock=field(raw,"value",value,1)&&value=="0";
      const bool accept=!lock&&field(raw,"accept",value,8)&&value=="own-risk";
      const bool ok=(lock||accept)&&venta_b136::request_risk(accept);
      if(ok)for(int i=0;i<50&&venta_b136::risk.load()!=accept;++i)vTaskDelay(pdMS_TO_TICKS(20));
      return answer(r,ok,ok?"":"Not possible right now. Please try again.");
    }
    if(path=="/setup/return"){
      MutationGate::Lease locked(venta_b136::lease_gate());
      const bool ok=locked()&&field(raw,"attestation",value,40)&&!wifi_setup_b115::setup().busy()&&venta_b136::request_return(value);
      return answer(r,ok,ok?"Restarting…":"Not possible right now. Please try again.");
    }
    if(path=="/setup/hotspot"){
      if(ap||!venta_b136::setup_ready())return answer(r,false,"Not possible right now. Please try again.");
      const auto sent=answer(r,true,"The hotspot starts. Connect to “Venta-…” now.");
      vTaskDelay(pdMS_TO_TICKS(500));wifi_b135::control().request_hotspot();return sent;
    }
    if(!field(raw,"consent",value,3)||value!="yes")return no("Please try again.");
    if(path=="/setup/report"){
      const auto text=report();
      httpd_resp_set_type(r,"text/plain; charset=utf-8");
      httpd_resp_set_hdr(r,"Content-Disposition","attachment; filename=\"venta-compatibility-report.md\"");
      httpd_resp_set_hdr(r,"Cache-Control","no-store");return httpd_resp_send(r,text.data(),text.size());
    }
    if(file)return download(r,path=="/setup/backup"?File::App:path=="/setup/recovery-reset"?File::Reset:File::Private);
    return plain(r,"404 Not Found","Not available.");
  }
  esp_err_t handle(httpd_req_t *r){
    ++requests_;
    if(!venta_b131_setup::local_peer(r))return plain(r,"403 Forbidden","Local network only.");
    const bool ap=venta_b131_setup::ap_peer(r);
    if(ap&&!protected_ap(r))return plain(r,"403 Forbidden","Protected setup required.");
    std::string path=r->uri;path.resize(std::min(path.find('?'),path.size()));
    return r->method==HTTP_GET?get(r,ap,path):post(r,ap,path);
  }
  static esp_err_t dispatch(httpd_req_t *r){return static_cast<Http*>(r->user_ctx)->handle(r);}
 public:
  bool running()const{return server_!=nullptr;}
  bool start(){
    if(server_||!venta_b136::page_ready())return false;
    httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();
    cfg.server_port=port;cfg.ctrl_port=32769;cfg.core_id=1-xPortGetCoreID();
    cfg.task_priority=2;cfg.stack_size=12288;cfg.max_open_sockets=4;cfg.max_uri_handlers=2;
    cfg.recv_wait_timeout=5;cfg.send_wait_timeout=5;cfg.lru_purge_enable=true;cfg.max_resp_headers=10;
    cfg.uri_match_fn=httpd_uri_match_wildcard;
    if(httpd_start(&server_,&cfg)!=ESP_OK){server_=nullptr;return false;}
    for(auto method:{HTTP_GET,HTTP_POST}){
      httpd_uri_t u{};u.uri="/*";u.method=method;u.handler=dispatch;u.user_ctx=this;
      if(httpd_register_uri_handler(server_,&u)!=ESP_OK){stop();return false;}
    }return true;
  }
  bool stop(){if(!server_)return true;if(httpd_stop(server_)!=ESP_OK)return false;server_=nullptr;token_.clear();return true;}
};
inline Http& server(){static Http h;return h;}
inline void server_tick(bool connected,bool ap){
  if(!venta_b136::initialized)return;
  MutationGate::Lease lock(venta_b136::lease_gate());if(!lock())return;
  static bool attempted=false;
  if((!connected&&!ap&&!wifi_b135::control().active())||venta_b136::return_busy()){if(server().running())server().stop();attempted=false;return;}
  if((connected||ap)&&!server().running()&&!attempted){attempted=true;server().start();}
}
}
