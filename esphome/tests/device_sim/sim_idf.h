#pragma once
// PC stand-ins for the few ESP-IDF and ESPHome calls used by B136, so the real server and
// runtime code can be operated with a normal browser. Not a hardware model: no motor,
// no radio, no timing. Flash writes of any kind do not exist here except the boot choice.
#define USE_ESP32
#include <arpa/inet.h>
#include <netinet/in.h>
#include <openssl/evp.h>
#include <sys/socket.h>
#include <unistd.h>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <thread>
#include <vector>
#define ESP_IDF_VERSION_MAJOR 5
using esp_err_t=int;constexpr int ESP_OK=0,ESP_FAIL=-1,ESP_ERR_NVS_NOT_FOUND=0x1102;
namespace sim {
inline const char*shown="Net \"x\" \xc3\xa4"; // name that the router reports
inline int phones=3; // devices in the hotspot
inline std::vector<uint8_t> flash;inline std::atomic<bool> ap{false},sta{false},restarted{false};inline std::atomic<int> mask{0},boots{0};
inline std::atomic<bool> image_ok{true},layout_ok{true};inline std::string home="goodnet";
inline std::string net,pass;
}
namespace sim{inline int64_t uptime=0;}
#ifdef VENTA_DEMO // demo/device.cpp: one thread, and a clock that only the demo moves
namespace sim{inline int64_t clock_us=0;struct TaskPause{};void wait(int ms);void timer(void(*f)(void*),void*a,uint64_t us);void task(void(*f)(void*),void*a);}
inline int64_t esp_timer_get_time(){return sim::clock_us+sim::uptime;}
#else
inline int64_t esp_timer_get_time(){static auto t=std::chrono::steady_clock::now();return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-t).count()+sim::uptime;}
#endif
using esp_timer_handle_t=void*;struct esp_timer_create_args_t{void(*callback)(void*);void*arg;int dispatch_method;const char*name;};enum{ESP_TIMER_TASK};
// Only the fan pulse timer exists here; everything else keeps its fallback.
inline int esp_timer_create(const esp_timer_create_args_t*a,void**h){if(std::strcmp(a->name,"venta_fan"))return -1;*h=new esp_timer_create_args_t(*a);return 0;}inline int esp_timer_start_once(void*h,uint64_t us){auto*a=static_cast<esp_timer_create_args_t*>(h);if(!a)return -1;
#ifdef VENTA_DEMO
  sim::timer(a->callback,a->arg,us);
#else
  std::thread([a,us]{std::this_thread::sleep_for(std::chrono::microseconds(us));a->callback(a->arg);}).detach();
#endif
  return 0;}
inline int esp_timer_delete(void*){return 0;}inline bool esp_timer_is_active(void*){return false;}
inline void esp_restart(){sim::restarted=true;}
inline void esp_fill_random(void*p,size_t n){static std::random_device r;for(size_t i=0;i<n;++i)static_cast<uint8_t*>(p)[i]=uint8_t(r());}
// partitions
enum esp_partition_type_t{ESP_PARTITION_TYPE_APP=0,ESP_PARTITION_TYPE_DATA=1,ESP_PARTITION_TYPE_ANY=0xff};
enum esp_partition_subtype_t{ESP_PARTITION_SUBTYPE_APP_OTA_0=0x10,ESP_PARTITION_SUBTYPE_APP_OTA_1=0x11,ESP_PARTITION_SUBTYPE_DATA_OTA=0,ESP_PARTITION_SUBTYPE_DATA_NVS=2,ESP_PARTITION_SUBTYPE_DATA_SPIFFS=0x82,ESP_PARTITION_SUBTYPE_ANY=0xff};
struct esp_partition_t{esp_partition_type_t type;esp_partition_subtype_t subtype;uint32_t address,size;char label[17];bool encrypted;};
namespace sim{inline std::vector<esp_partition_t> parts;inline uint32_t boot_at=0x1f0000,run_at=0x1f0000;
inline const esp_partition_t*at(uint32_t a){for(auto&p:parts)if(p.address==a)return&p;return nullptr;}}
inline const esp_partition_t*esp_partition_find_first(esp_partition_type_t t,esp_partition_subtype_t s,const char*l){for(auto&p:sim::parts)if(p.type==t&&(s==ESP_PARTITION_SUBTYPE_ANY||p.subtype==s)&&(!l||!std::strcmp(p.label,l)))return&p;return nullptr;}
struct sim_it{size_t i;};using esp_partition_iterator_t=sim_it*;
inline sim_it*esp_partition_find(esp_partition_type_t,esp_partition_subtype_t,const char*){return new sim_it{0};}
inline sim_it*esp_partition_next(sim_it*i){if(++i->i<sim::parts.size())return i;delete i;return nullptr;}inline const esp_partition_t*esp_partition_get(sim_it*i){return&sim::parts[i->i];}inline void esp_partition_iterator_release(sim_it*i){delete i;}
inline int esp_flash_read(void*,void*b,uint32_t a,uint32_t n){if(a+uint64_t(n)>sim::flash.size())return -1;std::memcpy(b,&sim::flash[a],n);return 0;}
inline int esp_partition_read(const esp_partition_t*p,size_t o,void*b,size_t n){return o+n<=p->size?esp_flash_read(nullptr,b,uint32_t(p->address+o),uint32_t(n)):-1;}
namespace sim{inline std::string keep_file;inline std::atomic<int> erases{0},writes{0};inline void keep(){if(keep_file.empty())return;if(auto*f=std::fopen(keep_file.c_str(),"wb")){std::fwrite(&flash[0x3cc000],1,0x4000,f);std::fclose(f);}}}
// Only the settings area may ever be written, and during a restore the program slot that does not run.
namespace sim{inline std::atomic<int> cut{-1},slot_writes{0};inline bool writable(size_t a,size_t n){if(a>=0x3cc000&&a+n<=0x3d0000)return true;
  const size_t from=run_at==0x1f0000?0x10000:0x1f0000,to=run_at==0x1f0000?0x1f0000:0x3cc000;if(a<from||a+n>to||boot_at!=run_at)return false;
  ++slot_writes;if(cut>=0&&cut--==0)std::_Exit(9);return true;}}
inline int esp_partition_write(const esp_partition_t*p,size_t o,const void*b,size_t n){const auto a=p->address+o;if(!sim::writable(a,n))std::abort();for(size_t i=0;i<n;++i)sim::flash[a+i]&=static_cast<const uint8_t*>(b)[i];++sim::writes;sim::keep();return 0;}
inline int esp_partition_erase_range(const esp_partition_t*p,size_t o,size_t n){const auto a=p->address+o;if(a%4096||n%4096||!sim::writable(a,n))std::abort();std::memset(&sim::flash[a],0xff,n);++sim::erases;sim::keep();return 0;}
enum{ESP_MAC_WIFI_STA};inline int esp_read_mac(uint8_t*m,int){const uint8_t*f=sim::flash.data();for(uint32_t a=0x9000;a<0xe000;a+=32)if(!std::memcmp(f+a+8,"sta.mac",8)&&f[a+24]==6){std::memcpy(m,f+a+32,6);return 0;}std::memset(m,2,6);return 0;}

inline int esp_flash_get_size(void*,uint32_t*n){*n=uint32_t(sim::flash.size());return 0;}inline int esp_flash_read_id(void*,uint32_t*n){*n=0x5e4016;return 0;}inline bool esp_flash_encryption_enabled(){return false;}inline bool esp_secure_boot_enabled(){return false;}
struct esp_partition_pos_t{uint32_t offset,size;};struct esp_image_metadata_t{uint32_t image_len;};enum{ESP_IMAGE_VERIFY_SILENT};
inline uint32_t sim_image_len(uint32_t a){const uint8_t*f=sim::flash.data();if(f[a]!=0xe9)return 0;uint32_t p=a+24;for(int i=0;i<f[a+1];++i){uint32_t n;std::memcpy(&n,f+p+4,4);p+=8+n;if(p>a+0x1e0000)return 0;}p=((p-a+1+15)&~15u);return p+(f[a+23]?32:0);}
inline int esp_image_verify(int,const esp_partition_pos_t*p,esp_image_metadata_t*m){m->image_len=sim_image_len(p->offset);return sim::image_ok&&m->image_len?0:-1;}
inline int esp_image_get_metadata(const esp_partition_pos_t*p,esp_image_metadata_t*m){m->image_len=sim_image_len(p->offset);return m->image_len?0:-1;}
inline int esp_partition_get_sha256(const esp_partition_t*p,uint8_t*d){const auto n=sim_image_len(p->address);if(!n)return -1;std::memcpy(d,&sim::flash[p->address+n-32],32);return 0;}
inline const esp_partition_t*esp_ota_get_running_partition(){return sim::at(sim::run_at);}inline const esp_partition_t*esp_ota_get_boot_partition(){return sim::at(sim::boot_at);}
inline const esp_partition_t*esp_ota_get_next_update_partition(const esp_partition_t*r){if(!r)r=sim::at(sim::run_at);for(auto&p:sim::parts)if(p.type==ESP_PARTITION_TYPE_APP&&p.address!=r->address)return&p;return nullptr;}
inline bool sim_select_ok();
inline int esp_ota_set_boot_partition(const esp_partition_t*p){++sim::boots;if(!sim_select_ok())return -1;sim::boot_at=p->address;return 0;}
struct esp_app_desc_t{uint32_t magic,secure,reserv[2];char version[32],project_name[32],time[16],date[16],idf_ver[32];uint8_t app_elf_sha256[32];};
namespace sim{inline esp_app_desc_t own;}inline const esp_app_desc_t*esp_app_get_description();
namespace sim{inline int reset=1;inline uint8_t build=7;inline std::atomic<bool> select_ok{true};}inline int esp_reset_reason(){return sim::reset;}
inline int esp_ota_get_partition_description(const esp_partition_t*p,esp_app_desc_t*d){return esp_partition_read(p,32,d,sizeof(*d));}
struct esp_chip_info_t{int model;uint32_t features;uint16_t revision;uint8_t cores;};inline void esp_chip_info(esp_chip_info_t*c){*c={1,0,300,2};}
// nvs: only looked at, never used
using nvs_handle_t=uint32_t;enum{NVS_READONLY,NVS_READWRITE};struct nvs_stats_t{size_t used_entries,free_entries;};
inline int nvs_open_from_partition(const char*,const char*,int,uint32_t*){return -1;}inline void nvs_close(uint32_t){}inline int nvs_get_stats(const char*,nvs_stats_t*){return -1;}inline int nvs_get_blob(uint32_t,const char*,void*,size_t*){return -1;}inline int nvs_set_blob(uint32_t,const char*,const void*,size_t){std::abort();}inline int nvs_commit(uint32_t){std::abort();}
// sha
struct mbedtls_sha256_context{EVP_MD_CTX*c;};
#define MBEDTLS_VERSION_MAJOR 3
inline void mbedtls_sha256_init(mbedtls_sha256_context*c){c->c=EVP_MD_CTX_new();}inline void mbedtls_sha256_free(mbedtls_sha256_context*c){EVP_MD_CTX_free(c->c);}
inline int mbedtls_sha256_starts(mbedtls_sha256_context*c,int){return !EVP_DigestInit_ex(c->c,EVP_sha256(),nullptr);}inline int mbedtls_sha256_update(mbedtls_sha256_context*c,const uint8_t*p,size_t n){return !EVP_DigestUpdate(c->c,p,n);}inline int mbedtls_sha256_finish(mbedtls_sha256_context*c,uint8_t*o){return !EVP_DigestFinal_ex(c->c,o,nullptr);}
// pins: mask bit set = low
enum gpio_num_t{GPIO_NUM_4=4,GPIO_NUM_12=12,GPIO_NUM_27=27,GPIO_NUM_32=32,GPIO_NUM_13=13,GPIO_NUM_17=17,GPIO_NUM_18,GPIO_NUM_19,GPIO_NUM_21=21,GPIO_NUM_22,GPIO_NUM_23,GPIO_NUM_34=34,GPIO_NUM_35};
enum{GPIO_MODE_OUTPUT=2,GPIO_MODE_INPUT=1,GPIO_PULLUP_DISABLE=0,GPIO_PULLUP_ENABLE,GPIO_PULLDOWN_DISABLE=0,GPIO_INTR_DISABLE=0,GPIO_INTR_POSEDGE,ESP_INTR_FLAG_IRAM=1};
struct gpio_config_t{uint64_t pin_bit_mask;int mode,pull_up_en,pull_down_en,intr_type;};
namespace sim{inline std::atomic<int> pins_configured{0},bus_started{0};}
inline int gpio_config(const gpio_config_t*c){if(c->mode!=GPIO_MODE_INPUT)std::abort();++sim::pins_configured;return 0;}
// Fan board: a falling edge on 27 toggles running, on 32 steps 1-2-3-1; feedback follows after 150 ms.
// Missing water pulls GPIO13 low only while the fan turns, an open housing always pulls GPIO35 low.
namespace sim{inline std::atomic<int> stage{0},pulses{0},level27{1},level32{1},light0{-1},light1{-1};inline std::atomic<bool> dry{false},open_lid{false},dead_start{false},dead_stop{false},no_top{false};inline std::atomic<int> selfstop_ms{1000000};
inline int inputs(){static std::atomic<int> shown{0},next{0};static std::atomic<int64_t> at{0};const int s=stage;const auto t=esp_timer_get_time()/1000;if(next!=s){next=s;at=t;}if(t-at>=150)shown=s;static std::atomic<int64_t> wet{0};if(!stage||!dry)wet=t;else if(t-wet>selfstop_ms)stage=0;const int v=shown;static std::atomic<int64_t> on{0};if(!v||(!no_top&&!on))on=0;else{if(!on)on=t;const auto d=t-on;return d<40?1|(1<<v):d<80?17|(1<<v):17;}return mask|(v?1|(1<<v):0)|(v&&dry?16:0)|(open_lid?32:0);}}
inline int gpio_set_level(gpio_num_t p,int v){auto&l=p==27?sim::level27:sim::level32;const int o=l.exchange(v);if(o&&!v){++sim::pulses;if(p==27){if(sim::stage?!sim::dead_stop:!sim::dead_start)sim::stage=sim::stage?0:1;}else if(sim::stage)sim::stage=sim::stage%3+1;}return 0;}
inline int gpio_set_direction(gpio_num_t,int){return 0;}
enum ledc_channel_t{LEDC_CHANNEL_0,LEDC_CHANNEL_1};enum{LEDC_HIGH_SPEED_MODE,LEDC_TIMER_10_BIT=10,LEDC_TIMER_0=0,LEDC_AUTO_CLK=0};
struct ledc_timer_config_t{int speed_mode,duty_resolution,timer_num;uint32_t freq_hz;int clk_cfg;};struct ledc_channel_config_t{int gpio_num,speed_mode;ledc_channel_t channel;int timer_sel;uint32_t duty;int hpoint;};
inline int ledc_timer_config(const ledc_timer_config_t*){return 0;}inline int ledc_channel_config(const ledc_channel_config_t*c){(c->channel?sim::light1:sim::light0)=0;return 0;}
inline int ledc_set_duty(int,ledc_channel_t c,uint32_t v){(c?sim::light1:sim::light0)=int(v);return 0;}inline int ledc_update_duty(int,ledc_channel_t){return 0;}
inline int gpio_get_level(gpio_num_t p){const int o[]={23,19,18,17,13,35};for(int i=0;i<6;++i)if(o[i]==p)return !(sim::inputs()>>i&1);return 1;}
#define GPIO_IN_REG 0
#define GPIO_IN1_REG 1
inline uint32_t REG_READ(int r){return r?uint32_t(!sim::open_lid)<<3:uint32_t(!sim::no_top)<<14;}
inline int gpio_install_isr_service(int){return 0;}namespace sim{inline void(*touch)(void*)=nullptr;inline void*touch_arg=nullptr;inline std::atomic<int> key{0};}inline int gpio_isr_handler_add(gpio_num_t,void(*f)(void*),void*a){sim::touch=f;sim::touch_arg=a;return 0;}
#define IRAM_ATTR
using portMUX_TYPE=int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(x) (void)(x)
#define portEXIT_CRITICAL(x) (void)(x)
#define portENTER_CRITICAL_ISR(x) (void)(x)
#define portEXIT_CRITICAL_ISR(x) (void)(x)
#define pdMS_TO_TICKS(x) (x)
inline int xPortGetCoreID(){return 0;}
using TickType_t=uint32_t;enum{pdPASS=1};inline TickType_t xTaskGetTickCount(){return TickType_t(esp_timer_get_time()/1000);}
#ifdef VENTA_DEMO
inline void vTaskDelay(int n){sim::wait(n);}
inline void vTaskDelayUntil(TickType_t*,TickType_t){throw sim::TaskPause{};} // the demo calls the task again
inline int xTaskCreatePinnedToCore(void(*f)(void*),const char*,int,void*a,int,void*,int){sim::task(f,a);return pdPASS;}
#else
inline void vTaskDelay(int n){std::this_thread::sleep_for(std::chrono::milliseconds(n>1?n:0));}
inline void vTaskDelayUntil(TickType_t*l,TickType_t n){*l+=n;const int d=int(*l-xTaskGetTickCount());if(d>0)vTaskDelay(d);else *l=xTaskGetTickCount();}
inline int xTaskCreatePinnedToCore(void(*f)(void*),const char*,int,void*a,int,void*,int){std::thread(f,a).detach();return pdPASS;}
#endif
// i2c with a sensor that answers 23.4 °C and 46.3 % unless a test changes it
namespace sim{inline std::atomic<int> raw_t{25614},raw_h{30343};}
using i2c_master_bus_handle_t=void*;using i2c_master_dev_handle_t=void*;enum{I2C_CLK_SRC_DEFAULT,I2C_ADDR_BIT_LEN_7};
struct i2c_master_bus_config_t{int i2c_port;gpio_num_t sda_io_num,scl_io_num;int clk_source,glitch_ignore_cnt;struct{bool enable_internal_pullup;}flags;};
struct i2c_device_config_t{int dev_addr_length,device_address,scl_speed_hz;};
inline int i2c_new_master_bus(const i2c_master_bus_config_t*,void**b){++sim::bus_started;*b=reinterpret_cast<void*>(1);return 0;}
inline int i2c_master_bus_add_device(void*,const i2c_device_config_t*d,void**o){*o=reinterpret_cast<void*>(intptr_t(d->device_address));return 0;}
inline int i2c_master_transmit(void*,const uint8_t*,size_t,int){return 0;}
inline int i2c_master_receive(void*d,uint8_t*p,size_t n,int){
  auto crc=[](uint8_t a,uint8_t b){uint8_t v=0xff;for(uint8_t x:{a,b}){v^=x;for(int i=0;i<8;++i)v=uint8_t((v&0x80)?(v<<1)^0x31:v<<1);}return v;};
  if(reinterpret_cast<intptr_t>(d)!=0x70){std::memset(p,sim::key,n);return 0;}
  const uint16_t w[2]={uint16_t(n==3?0x0887:sim::raw_t.load()),uint16_t(sim::raw_h.load())};for(size_t i=0;i<n/3;++i){p[3*i]=uint8_t(w[i]>>8);p[3*i+1]=uint8_t(w[i]);p[3*i+2]=crc(p[3*i],p[3*i+1]);}return 0;}
// network
struct esp_ip4_addr_t{uint32_t addr;};struct esp_netif_ip_info_t{esp_ip4_addr_t ip,netmask,gw;};struct esp_netif_t{bool ap;};
struct esp_netif_pair_mac_ip_t{uint8_t mac[6];esp_ip4_addr_t ip;};
inline esp_netif_t*esp_netif_get_handle_from_ifkey(const char*k){static esp_netif_t a{true},s{false};return k[5]=='A'?&a:&s;}
inline const char*sta_name="venta-ah510-b138-trial";inline int esp_netif_get_hostname(esp_netif_t*n,const char**h){*h=n->ap?"":sta_name;return 0;}inline int esp_netif_set_hostname(esp_netif_t*,const char*h){sta_name=h;return 0;}
enum esp_reset_reason_t{ESP_RST_UNKNOWN,ESP_RST_POWERON,ESP_RST_EXT,ESP_RST_SW,ESP_RST_PANIC,ESP_RST_INT_WDT,ESP_RST_TASK_WDT,ESP_RST_WDT,ESP_RST_DEEPSLEEP,ESP_RST_BROWNOUT};
inline bool esp_netif_is_netif_up(esp_netif_t*n){return n->ap?sim::ap:sim::sta;}
inline uint32_t sim_ip=inet_addr("192.168.77.10");inline bool sim_static=false;enum{ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED=0x5004,ESP_IPADDR_TYPE_V4=0};
inline int esp_netif_dhcpc_stop(esp_netif_t*){if(sim_static)return ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED;sim_static=true;sim_ip=0;return 0;}inline int esp_netif_dhcpc_start(esp_netif_t*){sim_static=false;sim_ip=inet_addr("192.168.77.10");return 0;}
inline int esp_netif_set_ip_info(esp_netif_t*,const esp_netif_ip_info_t*i){sim_ip=i->ip.addr;return 0;}
struct netif{uint8_t hwaddr[6]={2,0,0,0,0,1};};inline void*esp_netif_get_netif_impl(esp_netif_t*){static netif n;return &n;}struct ip4_addr_t{uint32_t addr;};struct eth_addr{uint8_t addr[6];};
inline uint32_t sim_arp=0;inline int etharp_request(netif*,const ip4_addr_t*a){sim_arp=a->addr;return 0;}inline int etharp_find_addr(netif*,const ip4_addr_t*a,eth_addr**m,const ip4_addr_t**){static eth_addr other{{2,0,0,0,0,9}},own{{2,0,0,0,0,1}};if(a->addr!=sim_arp)return -1;static const char*taken=std::getenv("SIM_TAKEN");if(a->addr==inet_addr(taken?taken:"192.168.77.30")){*m=&other;return 0;}if(a->addr==inet_addr("192.168.77.20")){*m=&own;return 0;}return -1;}
inline int esp_netif_get_ip_info(esp_netif_t*n,esp_netif_ip_info_t*i){i->ip.addr=n->ap?inet_addr("4.3.2.1"):sim_ip;i->netmask.addr=inet_addr("255.255.255.0");i->gw.addr=inet_addr(n->ap?"4.3.2.1":"192.168.77.1");return 0;}
enum{ESP_NETIF_DNS_MAIN};struct esp_netif_dns_info_t{struct{struct{esp_ip4_addr_t ip4;}u_addr;int type;}ip;};inline int esp_netif_set_dns_info(esp_netif_t*,int,const esp_netif_dns_info_t*){return 0;}inline int esp_netif_get_dns_info(esp_netif_t*,int,esp_netif_dns_info_t*d){d->ip.u_addr.ip4.addr=inet_addr("192.168.77.1");return 0;}
inline int esp_netif_dhcps_get_clients_by_mac(esp_netif_t*,int n,esp_netif_pair_mac_ip_t*p){for(int i=0;i<n;++i)p[i].ip.addr=i==2?0:htonl(0x04030202u+uint32_t(i));return 0;}
enum{WIFI_IF_STA=0,WIFI_IF_AP=1,WIFI_AUTH_WPA2_PSK=3,WIFI_AUTH_WPA2_WPA3_PSK=7};struct wifi_config_t{struct{int authmode;}ap;};inline int esp_wifi_get_config(int,wifi_config_t*c){c->ap.authmode=3;return 0;}
struct wifi_ap_record_t{uint8_t bssid[6],ssid[33];uint8_t primary;int8_t rssi;int authmode;uint32_t phy_11b:1,phy_11g:1,phy_11n:1;};
inline int esp_wifi_get_mac(int i,uint8_t*m){const uint8_t x[6]={0x02,0,0,0,0,uint8_t(i)};std::memcpy(m,x,6);return 0;}
inline int esp_wifi_sta_get_ap_info(wifi_ap_record_t*r){*r={{0xc8,0x0e,0x14,1,2,3},{},6,-57,3,1,1,1};std::strcpy(reinterpret_cast<char*>(r->ssid),sim::shown);return 0;}
struct wifi_sta_info_t{uint8_t mac[6];int8_t rssi;uint32_t phy_11b:1,phy_11g:1,phy_11n:1;};struct wifi_sta_list_t{wifi_sta_info_t sta[15];int num;};
inline int esp_wifi_ap_get_sta_list(wifi_sta_list_t*l){*l={};if(!sim::ap)return 0;l->num=sim::phones;const wifi_sta_info_t s[3]={{{0x6a,0x1f,0x0c,0x52,0x3a,0x7f},-48,1,1,1},{{0xd2,0x77,0x41,0x0e,0xc1,0x09},-66,1,1,1},{{0x3c,0x22,0xfb,0x90,0x55,0xe2},-79,1,1,0}};std::memcpy(l->sta,s,sizeof(s));return 0;}
// The PC talks to itself: report a neighbour address instead of its own.
#ifdef VENTA_DEMO
int sim_name(int,sockaddr*,socklen_t*);int sim_peer(int,sockaddr*,socklen_t*);
#define getsockname sim_name
inline int sim_socket(int,int,int){return -1;} // no name server for the sign-in window of a real phone
#define socket sim_socket
#else
inline int sim_peer(int fd,sockaddr*a,socklen_t*n){const int r=::getpeername(fd,a,n);auto*i=reinterpret_cast<sockaddr_in*>(a);const auto h=ntohl(i->sin_addr.s_addr);i->sin_addr.s_addr=htonl((h&0xffffff00u)|((h&255)==1?2:25));return r;}
#endif
#define getpeername sim_peer
#define LWIP_IPV6 0
// http
enum httpd_method_t{HTTP_GET=1,HTTP_POST=3};
struct httpd_req_t{int method;char uri[513];size_t content_len;void*user_ctx;int fd;std::string head,body,status,out;size_t pos;bool sent;};
using httpd_handle_t=void*;struct httpd_uri_t{const char*uri;httpd_method_t method;esp_err_t(*handler)(httpd_req_t*);void*user_ctx;};
struct httpd_config_t{unsigned task_priority;size_t stack_size;int core_id;uint16_t server_port,ctrl_port;uint16_t max_open_sockets,max_uri_handlers,max_resp_headers;int recv_wait_timeout,send_wait_timeout;bool lru_purge_enable;bool(*uri_match_fn)(const char*,const char*,size_t);};
#define HTTPD_DEFAULT_CONFIG() httpd_config_t{}
inline bool httpd_uri_match_wildcard(const char*,const char*,size_t){return true;}
int httpd_start(httpd_handle_t*,const httpd_config_t*);int httpd_stop(httpd_handle_t);int httpd_register_uri_handler(httpd_handle_t,const httpd_uri_t*);
inline int httpd_req_to_sockfd(httpd_req_t*r){return r->fd;}
std::string sim_header(httpd_req_t*,const char*);
inline size_t httpd_req_get_hdr_value_len(httpd_req_t*r,const char*n){return sim_header(r,n).size();}
inline int httpd_req_get_hdr_value_str(httpd_req_t*r,const char*n,char*b,size_t c){auto s=sim_header(r,n);if(s.size()>=c)return -1;std::strcpy(b,s.c_str());return 0;}
inline int httpd_req_get_cookie_val(httpd_req_t*r,const char*n,char*b,size_t*c){auto s=sim_header(r,"Cookie");const auto p=s.find(std::string(n)+"=");if(p==s.npos)return -1;s=s.substr(p+std::strlen(n)+1);s=s.substr(0,s.find(';'));if(s.size()>=*c)return -1;std::strcpy(b,s.c_str());return 0;}
inline int httpd_req_recv(httpd_req_t*r,char*b,size_t n){n=std::min(n,r->body.size()-r->pos);std::memcpy(b,r->body.data()+r->pos,n);r->pos+=n;return int(n);}
enum{HTTPD_SOCK_ERR_TIMEOUT=-3};
inline int httpd_resp_set_status(httpd_req_t*r,const char*s){r->status=s;return 0;}
inline int httpd_resp_set_hdr(httpd_req_t*r,const char*n,const char*v){r->out+=std::string(n)+": "+v+"\r\n";return 0;}
inline int httpd_resp_set_type(httpd_req_t*r,const char*t){return httpd_resp_set_hdr(r,"Content-Type",t);}
int sim_raw(int,const char*,size_t);
inline int sim_begin(httpd_req_t*r,const std::string&len){if(r->sent)return 0;r->sent=true;const auto h="HTTP/1.1 "+(r->status.empty()?"200 OK":r->status)+"\r\n"+r->out+len+"Connection: close\r\n\r\n";return sim_raw(r->fd,h.data(),h.size());}
inline int httpd_resp_send(httpd_req_t*r,const char*b,ssize_t n){if(sim_begin(r,"Content-Length: "+std::to_string(n)+"\r\n"))return -1;return n?sim_raw(r->fd,b,size_t(n)):0;}
inline int httpd_resp_sendstr(httpd_req_t*r,const char*s){return httpd_resp_send(r,s,ssize_t(std::strlen(s)));}
inline int httpd_resp_send_chunk(httpd_req_t*r,const char*b,ssize_t n){if(sim_begin(r,"Transfer-Encoding: chunked\r\n"))return -1;
#ifdef VENTA_DEMO
  return n?sim_raw(r->fd,b,size_t(n)):0;
#endif
  char h[20];const int k=std::snprintf(h,sizeof(h),"%zx\r\n",size_t(n));return sim_raw(r->fd,h,size_t(k))||(n&&sim_raw(r->fd,b,size_t(n)))||sim_raw(r->fd,"\r\n",2)?-1:0;}
// ESPHome Wi-Fi component: joins "goodnet" with any password after one second
namespace esphome {inline uint32_t millis(){return uint32_t(esp_timer_get_time()/1000);}
namespace wifi {constexpr size_t SSID_BUFFER_SIZE=33;
struct WiFiAP{std::string s,p;void set_ssid(const char*x){s=x;}void set_password(const char*x){p=x;}const std::string&get_ssid()const{return s;}const std::string&get_password()const{return p;}};
class WiFiComponent{public:WiFiAP st,apc;bool on=false;uint32_t since=0;
  bool is_disabled(){return !on;}bool is_ap_active(){return sim::ap;}bool is_connected(){return sim::sta;}bool has_ap(){return true;}bool has_sta(){return !st.s.empty();}
  WiFiAP get_sta(){return st;}WiFiAP get_ap(){return apc;}void set_ap(const WiFiAP&a){apc=a;sim::pass=a.p;}
  void set_sta(const WiFiAP&a){st=a;}void clear_sta(){st={};}void enable(){on=true;since=millis();}void disable(){on=false;sim_static=false;sim_ip=inet_addr("192.168.77.10");sim::ap=sim::sta=false;}
  const char*wifi_ssid_to(char(&b)[33]){std::snprintf(b,33,"%s",st.s.c_str());return b;}
  void loop(){if(!on)return;const auto t=millis()-since;if(has_sta()){if(t>1000&&st.s==sim::home){sim::sta=true;sim::ap=false;}else if(t>8000)sim::ap=true;}else if(t>500)sim::ap=true;}};
}}

#define RTC_NOINIT_ATTR
inline bool sim_select_ok(){return sim::select_ok;}
inline const esp_app_desc_t*esp_app_get_description(){std::memset(sim::own.app_elf_sha256,sim::build,32);return &sim::own;}
