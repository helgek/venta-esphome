#pragma once
#include "store_b138.h"
#include "wifi_import_b136.h"
#include <vector>
// Checks an uploaded backup against the original program that is still on this device, while
// it arrives. Nothing is stored. Accepts the ZIP made by this firmware or the 4 MiB image in it.
namespace venta_b138 {
enum class Verdict:uint8_t {Incomplete,Good,Format,Compressed,ProgramOnly,NotOriginal,OtherDevice,NoOwner,Damaged,ReadError};
constexpr const char *verdict_text(Verdict v){
  switch(v){
    case Verdict::Good:return "The backup is complete and matches this device.";
    case Verdict::Compressed:return "Please unpack this file first and choose the .bin file inside.";
    case Verdict::ProgramOnly:return "This backup contains only the program. Please use a complete one.";
    case Verdict::NotOriginal:return "This backup does not match the original firmware on this device.";
    case Verdict::OtherDevice:return "This backup contains the settings of another device.";
    case Verdict::NoOwner:return "It is not clear which device the settings in this backup belong to.";
    case Verdict::Damaged:return "The file is damaged. Please download the backup again.";
    case Verdict::Incomplete:return "The upload was interrupted. Please try again.";
    case Verdict::ReadError:return "Not possible right now. Please try again.";
    default:return "This is not a backup made by this device.";
  }
}
inline constexpr uint32_t image_size=0x400000,nvs_at=0x9000,nvs_end_at=0xe000,program_at=0x10000,program_end_at=0x1f0000;
// Reads the file format and hands the 4 MiB image on: Derived::bytes(p,n) at address at_, Derived::end().
template<class Derived> class BackupReader {
 public:
  static constexpr uint32_t image=image_size;
  // False as soon as the result is certain; the rest of the file does not matter then.
  bool feed(const uint8_t *p,size_t n){
    while(n&&result_==Verdict::Incomplete){
      if(!body_){header_.push_back(*p++);--n;start();continue;}
      if(at_==image){n=0;break;} // directory at the end of the ZIP
      const size_t k=std::min<size_t>(n,image-at_);
      for(size_t i=0;i<k;++i){crc_^=p[i];for(int j=0;j<8;++j)crc_=(crc_>>1)^(0xedb88320u&(0u-(crc_&1u)));}
      if(!self().bytes(p,k))break;
      p+=k;n-=k;at_+=uint32_t(k);
      if(at_==image)self().end();
    }
    return result_==Verdict::Incomplete;
  }
  Verdict result()const{return result_;}
 protected:
  Derived &self(){return static_cast<Derived&>(*this);}
  bool damaged()const{return zip_&&~crc_!=crc_want_;}
  static uint32_t num(const uint8_t *p,int b){uint32_t v=0;for(int i=0;i<b;++i)v|=uint32_t(p[i])<<(8*i);return v;}
  void start(){
    const auto &h=header_;
    if(h.size()<4)return;
    if(num(h.data(),4)!=0x04034b50){ // plain image: what was read so far belongs to it
      body_=true;const auto first=h;header_.clear();feed(first.data(),first.size());return;
    }
    if(h.size()<30||h.size()<30u+num(&h[26],2)+num(&h[28],2)){if(h.size()>400)result_=Verdict::Format;return;}
    const std::string name(h.begin()+30,h.begin()+30+num(&h[26],2));
    if(num(&h[8],2)||num(&h[6],2)&8){result_=Verdict::Compressed;return;}
    if(name!="original-recovery.bin"||num(&h[22],4)!=image){result_=name.find("app")!=name.npos||name.find("firmware")!=name.npos?Verdict::ProgramOnly:Verdict::Format;return;}
    zip_=true;crc_want_=num(&h[14],4);body_=true;
  }
  uint32_t at_=0;
  Verdict result_=Verdict::Incomplete;
 private:
  std::vector<uint8_t> header_;
  uint32_t crc_=~0u,crc_want_=0;bool body_=false,zip_=false;
};
// Device: bool read(flash address, data, n), n up to 512.
template<class Device> class OriginalCheck:public BackupReader<OriginalCheck<Device>> {
  using Base=BackupReader<OriginalCheck<Device>>;friend Base;
  using Base::at_;using Base::result_;using Base::damaged;
  static constexpr uint32_t nvs=nvs_at,nvs_end=nvs_end_at,program=program_at,program_end=program_end_at;
 public:
  OriginalCheck(Device &d,const std::array<uint8_t,6> &mac):d_(d),mac_(mac){}
  bool settings()const{return used_;} // the backup also holds settings
 private:
  static uint32_t num(const uint8_t *p,int b){uint32_t v=0;for(int i=0;i<b;++i)v|=uint32_t(p[i])<<(8*i);return v;}
  bool bytes(const uint8_t *p,size_t n){
    // Start program, memory layout and the whole program slot must be the same as on this device.
    if(!same(p,n,0x1000,nvs)||!same(p,n,program,program_end))return false;
    // Settings may have changed since the backup. Unchanged ones prove the owner as well.
    if(identical_&&!same(p,n,nvs,nvs_end)){if(result_==Verdict::ReadError)return false;identical_=false;result_=Verdict::Incomplete;}
    for(size_t i=0;i<n;++i){
      const uint32_t a=at_+uint32_t(i);
      if(a<nvs||a>=nvs_end)continue;
      page_.push_back(p[i]);
      if(page_.size()==4096){owner();page_.clear();}
    }
    return true;
  }
  bool same(const uint8_t *p,size_t n,uint32_t from,uint32_t to){
    uint8_t own[512];
    for(size_t i=0;i<n;){
      const uint32_t a=at_+uint32_t(i);
      if(a<from){if(from-a>=n-i)break;i+=from-a;continue;}
      if(a>=to)break;
      const size_t k=std::min<size_t>({sizeof(own),n-i,to-a});
      if(!d_.read(a,own,k)){result_=Verdict::ReadError;return false;}
      if(std::memcmp(own,p+i,k)){result_=Verdict::NotOriginal;return false;}
      i+=k;
    }
    return true;
  }
  // Radio address stored by the Wi-Fi driver of the original firmware.
  void owner(){
    using namespace esphome::venta_panel::wifi_import_b136;const uint8_t *g=page_.data();
    if(std::all_of(page_.begin(),page_.end(),[](uint8_t x){return x==0xff;}))return;
    used_=true;const auto state=u32(g);
    if((state!=0xfffffffeu&&state!=0xfffffffcu&&state!=0xfffffff8u)||wifi_import_b136_crc(g))return;
    for(unsigned i=0;i<entries;){
      const uint8_t *e=g+64+i*entry_size;
      if(((g[32+i/4]>>(2*(i%4)))&3u)!=2u||!entry_ok(e)||!e[2]||e[2]>entries-i){++i;continue;}
      if((key_is(e,"sta.mac")||key_is(e,"cal_mac"))&&(e[1]==0x41||e[1]==0x42)&&num(e+24,2)==6&&e[2]==2)
        (std::memcmp(e+entry_size,mac_.data(),6)?other_:mine_)=true;
      i+=e[2];
    }
  }
  static bool wifi_import_b136_crc(const uint8_t *g){using namespace esphome::venta_panel::wifi_import_b136;return esphome::venta_panel::wifi_import_b136::crc(g+4,24)!=u32(g+28);}
  void end(){
    result_=damaged()?Verdict::Damaged:other_&&!identical_?Verdict::OtherDevice:used_&&!mine_&&!identical_?Verdict::NoOwner:Verdict::Good;
  }
  Device &d_;std::array<uint8_t,6> mac_;
  std::vector<uint8_t> page_;
  bool used_=false,mine_=false,other_=false,identical_=true;
};
}
