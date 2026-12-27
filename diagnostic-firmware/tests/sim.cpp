// The real server and backup code on a PC. Usage: sim <flash.bin> <running slot address>
// The partition table is read from the flash file. Flash writes other than the start selection abort.
#include "sim_idf.h"
inline int esp_flash_read_encrypted(void*,uint32_t a,void*b,uint32_t n){return esp_flash_read(nullptr,b,a,n);}
#include "../main/diagnostic_server.h"
#include <csignal>
#include <fstream>
#include <iterator>
#include <mutex>
#include <strings.h>
static httpd_uri_t on_get{},on_post{};static std::mutex one;
int sim_raw(int fd,const char*b,size_t n){while(n){const auto k=::send(fd,b,n,MSG_NOSIGNAL);if(k<=0)return -1;b+=k;n-=size_t(k);}return 0;}
std::string sim_header(httpd_req_t*r,const char*name){
  size_t p=0;const auto n=std::strlen(name);
  while((p=r->head.find("\r\n",p))!=std::string::npos){p+=2;if(!strncasecmp(r->head.c_str()+p,name,n)&&r->head[p+n]==':'){auto e=r->head.find("\r\n",p);auto v=r->head.substr(p+n+1,e-p-n-1);while(!v.empty()&&v[0]==' ')v.erase(0,1);return v;}}
  return {};
}
static void one_request(int c){
  timeval t{3,0};setsockopt(c,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof(t));std::string in;char b[2048];size_t e;
  while((e=in.find("\r\n\r\n"))==std::string::npos){const auto k=::recv(c,b,sizeof(b),0);if(k<=0){::close(c);return;}in.append(b,size_t(k));}
  httpd_req_t r{};r.fd=c;r.head=in.substr(0,e+2);r.body=in.substr(e+4);r.method=in.rfind("POST",0)==0?HTTP_POST:HTTP_GET;
  const auto s=in.find(' '),q=in.find(' ',s+1);std::snprintf(r.uri,sizeof(r.uri),"%s",in.substr(s+1,q-s-1).c_str());r.content_len=size_t(std::atoi(sim_header(&r,"Content-Length").c_str()));
  while(r.body.size()<r.content_len){const auto k=::recv(c,b,sizeof(b),0);if(k<=0)break;r.body.append(b,size_t(k));}
  {std::lock_guard<std::mutex> l(one);(r.method==HTTP_POST?on_post:on_get).handler(&r);}
  ::shutdown(c,SHUT_WR);while(::recv(c,b,sizeof(b),0)>0){}::close(c);
}
int httpd_start(httpd_handle_t*h,const httpd_config_t*){*h=reinterpret_cast<void*>(1);return 0;}
int httpd_stop(httpd_handle_t){return 0;}
int httpd_register_uri_handler(httpd_handle_t,const httpd_uri_t*u){(u->method==HTTP_POST?on_post:on_get)=*u;return 0;}
int main(int argc,char**argv){
  std::signal(SIGPIPE,SIG_IGN);if(argc<4)return 2;
  std::ifstream f(argv[1],std::ios::binary);sim::flash.assign(std::istreambuf_iterator<char>(f),{});
  for(size_t at=0x8000;at<0x9000;at+=32){const uint8_t *e=&sim::flash[at];if(e[0]!=0xaa||e[1]!=0x50)break;
    esp_partition_t p{esp_partition_type_t(e[2]),esp_partition_subtype_t(e[3]),0,0,{},bool(e[28]&1)};std::memcpy(&p.address,e+4,4);std::memcpy(&p.size,e+8,4);std::memcpy(p.label,e+12,16);sim::parts.push_back(p);}
  sim::run_at=sim::boot_at=uint32_t(std::strtoul(argv[2],nullptr,0));std::strcpy(sim::own.version,"test");
  if(const char *u=std::getenv("SIM_UPTIME"))sim::uptime=std::atoll(u)*1000000;
  std::ifstream pf(argv[3]);static std::string page(std::istreambuf_iterator<char>(pf),{});
  using venta_diag::Route;Route none(false),never(true),lost(true);
  const bool route=!none.tick(false,99999)&&!never.tick(false,44999)&&never.home()&&never.tick(false,45000)&&!never.home()&&!never.tick(false,200000)&&
    !lost.tick(true,40000)&&!lost.tick(false,99999)&&lost.home()&&lost.tick(false,100000);
  venta_diag::saved::Credentials wifi;const bool found=venta_diag::saved_wifi(wifi);
  std::printf("route=%d saved=%d name=%s key=%d\n",route,found,std::getenv("SIM_SHOW")?wifi.ssid.data():"",int(std::strlen(wifi.password.data())));std::fflush(stdout);
  venta_diag::begin();venta_diag::page_data=page.data();venta_diag::page_size=page.size();if(!venta_diag::serve())return 3;
  std::printf("next=0x%x writes=%d\n",sim::boot_at,sim::boots.load());std::fflush(stdout);
  const int s=::socket(AF_INET,SOCK_STREAM,0);int y=1;setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&y,sizeof(y));sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(80);a.sin_addr.s_addr=INADDR_ANY;
  if(::bind(s,reinterpret_cast<sockaddr*>(&a),sizeof(a))||::listen(s,16)){std::perror("bind");return 4;}
  std::thread([s]{for(;;){const int c=::accept(s,nullptr,nullptr);if(c>=0)std::thread(one_request,c).detach();}}).detach();
  std::printf("ready\n");std::fflush(stdout);
  while(!venta_diag::time_to_leave())std::this_thread::sleep_for(std::chrono::milliseconds(50));
  std::printf("restart\n");std::fflush(stdout);std::this_thread::sleep_for(std::chrono::milliseconds(200));std::_Exit(0);
}
