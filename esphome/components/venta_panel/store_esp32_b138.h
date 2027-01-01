#pragma once
#include "store_b138.h"
#include "settings_nvs.h"
#include <esp_image_format.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
// The only file that writes settings: the last 16 KiB of the second program slot, behind the
// replacement firmware. The original program and its own settings lie outside and are never written.
namespace venta_b138 {
inline constexpr uint32_t slot_at=0x1f0000,slot_bytes=0x1e0000,area_at=slot_bytes-area_size;
static_assert(slot_at+area_at==0x3cc000&&slot_at+slot_bytes==0x3d0000);
class FlashArea {
 public:
  // Refuses unless the memory layout is the reviewed one and the program ends before the area.
  bool open(){
    if(p_)return true;
    const auto *p=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_1,"app1");
    if(!p||p->address!=slot_at||p->size!=slot_bytes||p->encrypted)return false;
    const auto *run=esp_ota_get_running_partition();
    if(!esphome::venta_panel::settings_nvs::reviewed_table()||!run||(run->address!=slot_at&&run->address!=0x10000))return false;
    esp_partition_pos_t pos{p->address,p->size};esp_image_metadata_t m{};
    // Running from the first slot, an interrupted update may have left no program here. That is fine:
    // no update ever writes behind area_at. Anything that is a program must end before the area.
    const bool program=esp_image_get_metadata(&pos,&m)==ESP_OK&&m.image_len;
    if(program?m.image_len>area_at:run->address==slot_at)return false;
    p_=p;return true;
  }
  bool read(uint32_t at,uint8_t *d,size_t n){return inside(at,n)&&esp_partition_read(p_,area_at+at,d,n)==ESP_OK;}
  bool program(uint32_t at,const uint8_t *d,size_t n){return inside(at,n)&&esp_partition_write(p_,area_at+at,d,n)==ESP_OK;}
  bool erase(uint32_t at){return inside(at,block_size)&&at%block_size==0&&esp_partition_erase_range(p_,area_at+at,block_size)==ESP_OK;}
 private:
  bool inside(uint32_t at,size_t n)const{return p_&&at<=area_size&&n<=area_size-at;}
  const esp_partition_t *p_=nullptr;
};
}
