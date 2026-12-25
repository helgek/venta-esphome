#pragma once
// Dormant device adapter. Do not register an HTTP route until the exclusive
// mutation lock, authentication/CSRF/consent and transport are implemented.
#if __has_include("boot_choice_b138.h")
#include "boot_choice_b138.h"
#else
namespace venta_b138 {inline constexpr bool staying=false;}
#endif
#include "venta_backup_export.h"
#include <esp_partition.h>
#include <esp_ota_ops.h>
// ESP-IDF 6 / mbedTLS 4 uses PSA instead of the removed legacy SHA API.
// Old IDF and the existing mock-IDF regression retain the legacy path.
#if __has_include(<esp_idf_version.h>)
#include <esp_idf_version.h>
#endif
#if defined(ESP_IDF_VERSION_MAJOR) && ESP_IDF_VERSION_MAJOR >= 6
#include <psa/crypto.h>
#else
#include <mbedtls/sha256.h>
#include <mbedtls/version.h>
#endif
namespace venta_backup {
#if defined(ESP_IDF_VERSION_MAJOR) && ESP_IDF_VERSION_MAJOR >= 6
class EspSha {
  psa_hash_operation_t operation_ = PSA_HASH_OPERATION_INIT;
 public:
  EspSha()=default;
  ~EspSha(){(void)psa_hash_abort(&operation_);}
  EspSha(const EspSha&)=delete;
  EspSha&operator=(const EspSha&)=delete;
  bool start(){
    if(psa_hash_abort(&operation_)!=PSA_SUCCESS)return false;
    operation_=PSA_HASH_OPERATION_INIT;
    return psa_hash_setup(&operation_,PSA_ALG_SHA_256)==PSA_SUCCESS;
  }
  bool update(const uint8_t *p,size_t n){return psa_hash_update(&operation_,p,n)==PSA_SUCCESS;}
  bool finish(uint8_t *p){
    size_t written=0;
    return psa_hash_finish(&operation_,p,32,&written)==PSA_SUCCESS&&written==32;
  }
};
#else
class EspSha {
  mbedtls_sha256_context ctx_;
public:
  EspSha(){mbedtls_sha256_init(&ctx_);}
  ~EspSha(){mbedtls_sha256_free(&ctx_);}
  EspSha(const EspSha&)=delete;
  EspSha& operator=(const EspSha&)=delete;
#if MBEDTLS_VERSION_MAJOR >= 3
  bool start(){return mbedtls_sha256_starts(&ctx_,0)==0;}
  bool update(const uint8_t *p,size_t n){return mbedtls_sha256_update(&ctx_,p,n)==0;}
  bool finish(uint8_t *p){return mbedtls_sha256_finish(&ctx_,p)==0;}
#else
  bool start(){return mbedtls_sha256_starts_ret(&ctx_,0)==0;}
  bool update(const uint8_t *p,size_t n){return mbedtls_sha256_update_ret(&ctx_,p,n)==0;}
  bool finish(uint8_t *p){return mbedtls_sha256_finish_ret(&ctx_,p)==0;}
#endif
};
#endif
inline bool app_identity(const esp_partition_t *p,esp_partition_subtype_t subtype,
                         uint32_t address,const char *label) {
  return p && p->type==ESP_PARTITION_TYPE_APP && p->subtype==subtype &&
    p->address==address && p->size==slot_size && std::strcmp(p->label,label)==0;
}
enum class BootSelection { diagnostic, original_return };
inline const esp_partition_t *reviewed_original_partition(BootSelection selection=BootSelection::diagnostic) {
  auto *original=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_0,"app0");
  if(!app_identity(original,ESP_PARTITION_SUBTYPE_APP_OTA_0,0x10000,"app0")||
     !app_identity(esp_ota_get_running_partition(),ESP_PARTITION_SUBTYPE_APP_OTA_1,0x1f0000,"app1"))
    return nullptr;
  const auto *selected=esp_ota_get_boot_partition();
  if(selection==BootSelection::diagnostic) {
    if(!app_identity(selected,ESP_PARTITION_SUBTYPE_APP_OTA_1,0x1f0000,"app1"))return nullptr;
  } else if(selection==BootSelection::original_return) {
    if(!app_identity(selected,ESP_PARTITION_SUBTYPE_APP_OTA_0,0x10000,"app0")&&
       !(venta_b138::staying&&app_identity(selected,ESP_PARTITION_SUBTYPE_APP_OTA_1,0x1f0000,"app1")))return nullptr;
  } else return nullptr;
  return original;
}
template<class Lease>
Result inspect_ah510_original(Lease &lease,BootSelection selection=BootSelection::diagnostic) {
  if(!lease())return Result::denied;
  auto *original=reviewed_original_partition(selection);
  if(!original)return Result::identity_mismatch;
  EspSha sha; uint8_t buf[chunk_size],digest[32];
  if(!sha.start())return Result::read_failed;
  for(uint32_t off=0;off<ah510_reference.bytes;) {
    size_t n=ah510_reference.bytes-off;if(n>chunk_size)n=chunk_size;
    if(!lease())return Result::denied;
    if(esp_partition_read(original,off,buf,n)!=ESP_OK||!sha.update(buf,n))return Result::read_failed;
    off+=n;
  }
  return sha.finish(digest)&&digest_matches(digest,ah510_reference.sha256)?Result::ok:Result::identity_mismatch;
}
template<class Sink,class Lease>
Result export_ah510_original(Mode mode,Sink &sink,Lease &lease,BootSelection selection=BootSelection::diagnostic) {
  if(!lease())return Result::denied;
  auto *original=reviewed_original_partition(selection);
  if(!original)return Result::identity_mismatch;
  auto read=[&](uint32_t off,uint8_t *p,size_t n) {
    return lease() && off<=ah510_reference.bytes && n<=ah510_reference.bytes-off &&
      esp_partition_read(original,off,p,n)==ESP_OK;
  };
  return stream_reviewed_app<EspSha>(ah510_reference,mode,read,sink,lease);
}
} // namespace venta_backup

