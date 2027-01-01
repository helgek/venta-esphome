#pragma once
#include "boot_b136.h"
#include "original_restore_b138.h"
// Writes the Venta Original Firmware from an uploaded backup back to the first program slot, without a cable.
// Only while this firmware runs from the second slot, and only if the original is no longer there.
namespace venta_b139 {
using Sha=esphome::venta_panel::app0_integrity::Sha256;
// First 4 KiB of the program 1.0.0.6. Another file is refused before anything is erased.
inline constexpr uint8_t first_block[32]={
  0xa3,0x09,0x8e,0x84,0x43,0xf2,0xcb,0x67,0x1f,0xcc,0x19,0x66,0x5a,0x7d,0x43,0xff,
  0x6c,0xca,0xb5,0x28,0xe2,0xf7,0x9a,0xb6,0x73,0x96,0x57,0x00,0x9b,0xbe,0x6f,0xec};
class RestoreSlot {
 public:
  bool running_elsewhere(){
    const auto *run=esp_ota_get_running_partition();
    p_=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_0,"app0");
    return venta_b136::alone()&&esphome::venta_panel::settings_nvs::reviewed_table()&&run&&run->address==venta_b138::slot_at&&
      p_&&p_->address==venta_b138::program_at&&p_->size==venta_b138::slot_bytes&&!p_->encrypted;
  }
  bool expected(const uint8_t *p,size_t n){
    uint8_t d[32];Sha s;return s.start()&&s.update(p,n)&&s.finish(d)&&!std::memcmp(d,first_block,sizeof(d));
  }
  bool erase(uint32_t o){return inside(o,4096)&&esp_partition_erase_range(p_,o,4096)==ESP_OK;}
  bool program(uint32_t o,const uint8_t *d,size_t n){return inside(o,n)&&esp_partition_write(p_,o,d,n)==ESP_OK;}
  bool read(uint32_t o,uint8_t *d,size_t n){return inside(o,n)&&esp_partition_read(p_,o,d,n)==ESP_OK;}
  // The complete slot, also behind the program: a later start of this firmware checks exactly this.
  bool is_original(){
    auto gate=[]{return true;};auto reader=[this](uint32_t o,uint8_t *d,size_t n){return read(o,d,n);};
    return esphome::venta_panel::app0_integrity::verify<Sha>(reader,gate)==esphome::venta_panel::app0_integrity::Result::Match;
  }
  bool select(){return esp_ota_set_boot_partition(p_)==ESP_OK;}
 private:
  bool inside(uint32_t o,size_t n)const{return p_&&o<=p_->size&&n<=p_->size-o;}
  const esp_partition_t *p_=nullptr;
};
inline bool first_slot_runs(){const auto *run=esp_ota_get_running_partition();return run&&run->address==venta_b138::program_at;}
// This firmware occupies the place of the original: copies itself into the second slot and selects it.
// The first 4 KiB come last, so an interrupted copy can never start. The settings behind it stay.
template<class Pause> bool move_to_second_slot(Pause pause){
  const auto *run=esp_ota_get_running_partition();
  const auto *to=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_1,"app1");
  if(!venta_b136::alone()||!esphome::venta_panel::settings_nvs::reviewed_table()||!first_slot_runs()||
     !to||to->address!=venta_b138::slot_at||to->size!=venta_b138::slot_bytes||to->encrypted)return false;
  esp_partition_pos_t pos{run->address,run->size};esp_image_metadata_t m{};
  if(esp_image_get_metadata(&pos,&m)!=ESP_OK||!m.image_len||m.image_len>venta_b138::area_at)return false;
  std::vector<uint8_t> a(4096),b(4096);
  auto copy=[&](uint32_t o,bool clear){
    return esp_partition_read(run,o,a.data(),4096)==ESP_OK&&(!clear||esp_partition_erase_range(to,o,4096)==ESP_OK)&&
      esp_partition_write(to,o,a.data(),4096)==ESP_OK&&esp_partition_read(to,o,b.data(),4096)==ESP_OK&&a==b;
  };
  if(esp_partition_erase_range(to,0,4096)!=ESP_OK)return false;
  for(uint32_t o=4096;o<m.image_len;o+=4096){if(!copy(o,true))return false;pause();}
  pos={to->address,to->size};
  return copy(0,false)&&esp_image_verify(ESP_IMAGE_VERIFY_SILENT,&pos,&m)==ESP_OK&&esp_ota_set_boot_partition(to)==ESP_OK;
}
}
