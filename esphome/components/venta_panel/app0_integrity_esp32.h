#pragma once
#ifdef USE_ESP32
#include "app0_integrity.h"
#include "settings_nvs.h"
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
namespace esphome::venta_panel::app0_integrity {
#if defined(ESP_IDF_VERSION_MAJOR) && ESP_IDF_VERSION_MAJOR >= 6
class Sha256 {
  psa_hash_operation_t operation_ = PSA_HASH_OPERATION_INIT;
 public:
  Sha256()=default;
  ~Sha256(){(void)psa_hash_abort(&operation_);}
  Sha256(const Sha256&)=delete;
  Sha256&operator=(const Sha256&)=delete;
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
class Sha256 {
  mbedtls_sha256_context ctx_;
 public:
  Sha256(){mbedtls_sha256_init(&ctx_);}
  ~Sha256(){mbedtls_sha256_free(&ctx_);}
  Sha256(const Sha256&)=delete;
  Sha256 &operator=(const Sha256&)=delete;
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
// Read-only verification; neither boot selection nor any flash write.
inline Result verify_live(settings_nvs::ProbeBoot mode=settings_nvs::ProbeBoot::ReplacementSelected) {
  const auto *part=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_0,"app0");
  auto gate=[&](){
    return settings_nvs::reviewed_layout(mode)&&
           settings_nvs::exact(part,ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_0,0x10000,slot_bytes,"app0");
  };
  auto reader=[&](uint32_t off,uint8_t *out,size_t n){
    return off<=slot_bytes&&n<=slot_bytes-off&&esp_partition_read(part,off,out,n)==ESP_OK;
  };
  return verify<Sha256>(reader,gate);
}
}
#endif
