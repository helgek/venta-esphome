#include "wifi_import_b136.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
using namespace esphome::venta_panel::wifi_import_b136;
// argv: image, expected outcome number, expected name, expected password. Synthetic data only.
int main(int argc,char **argv){
  if(argc==1){
    Credentials c;auto none=[](uint32_t,uint8_t *,size_t){return false;};
    assert(import(none,0x5000,c)==Outcome::Unreadable);
    std::vector<uint8_t> blank(0x5000,0xff);auto rb=[&](uint32_t a,uint8_t *o,size_t n){std::memcpy(o,&blank[a],n);return true;};
    assert(import(rb,blank.size(),c)==Outcome::Unreadable&&!c.ssid[0]);
    assert(crc(reinterpret_cast<const uint8_t *>("123456789"),9,0)==0xcbf43926u);
    std::puts("basic ok");return 0;
  }
  std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)),{});
  size_t reads=0;auto r=[&](uint32_t a,uint8_t *o,size_t n){assert(a+n<=d.size());++reads;std::memcpy(o,&d[a],n);return true;};
  Credentials c;const auto o=import(r,d.size(),c);
  if(int(o)!=std::stoi(argv[2])){std::printf("outcome %d\n",int(o));return 1;}
  if(o==Outcome::Imported?(argc<5||std::string(c.ssid.data())!=argv[3]||std::string(c.password.data())!=argv[4]):(c.ssid[0]||c.password[0]))return 2;
  c.wipe();for(char x:c.password)assert(!x);
  // argc 6: an older valid value is present and may be used instead.
  // Any single damaged byte must never crash; a changed value must never be accepted.
  if(o==Outcome::Imported&&argc==5)for(size_t i=0;i<d.size();i+=(i<4096*2?1:97)){
    d[i]^=0x41;Credentials x;if(import(r,d.size(),x)==Outcome::Imported)
      if(std::string(x.ssid.data())!=argv[3]||std::string(x.password.data())!=argv[4])return 3;
    d[i]^=0x41;
  }
  return 0;
}
