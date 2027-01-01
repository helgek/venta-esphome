#pragma once
// B17 compile-only timed-return controller. No HTTP mutation or GPIO action.
// The sole intended write is OTA boot selection after two original checks.
#include "venta_backup_esp32.h"
#include "venta_backup_web_gate.h"
#include <esp_system.h>
#include <esp_timer.h>
#include <atomic>

namespace venta_backup {
struct ReturnWindow {
  bool verified=false;
  uint32_t captured_ms=0,remaining_ms=0;
};
enum class ReturnPolicy { timed_trial, manual_passive };
enum class ReturnStatus { not_attempted, refused, timer_error, selection_error, readback_error, armed, expired };
class TrialReturnB123 {
  MutationGate &gate_;
  std::atomic<bool> armed_{false};
  std::atomic<bool> early_requested_{false};
  std::atomic<ReturnStatus> status_{ReturnStatus::not_attempted};
  uint64_t deadline_us_=0;
  ReturnPolicy policy_=ReturnPolicy::timed_trial;
  esp_timer_handle_t timer_=nullptr;
  esp_timer_handle_t early_timer_=nullptr;
  static constexpr uint64_t duration_us=300000000ULL;
public:
  // Verified native appended image digest, distinct from SHA of raw app bytes.
  static constexpr uint8_t native_digest[32]={
    0xf1,0x43,0x1d,0x5e,0xe5,0x5c,0x0b,0x55,0x87,0x4f,0x2b,0x7e,0x24,0xcb,0x71,0xa0,
    0xac,0xc8,0x15,0xdf,0x41,0x70,0x2a,0x96,0x1c,0x1f,0xbb,0x5f,0xef,0xc6,0x23,0xa3};
private:
  static void dispatch(void *arg){static_cast<TrialReturnB123*>(arg)->finish();}
  void finish(){
    // No HTTP task, Wi-Fi event, or lease acquisition required for the deadline.
    // Only read-only export can coexist since this is an isolated build.
    if(!armed_.exchange(false,std::memory_order_acq_rel))return;
    status_.store(ReturnStatus::expired);
    if(reviewed_original_partition(BootSelection::original_return))esp_restart();
  }
public:
  explicit TrialReturnB123(MutationGate &gate):gate_(gate){}
  TrialReturnB123(const TrialReturnB123&)=delete; TrialReturnB123& operator=(const TrialReturnB123&)=delete;
  ReturnStatus status()const{return status_.load();}
  bool ready()const{
    return !early_requested_.load(std::memory_order_acquire)&&armed_.load(std::memory_order_acquire)&&
      (policy_==ReturnPolicy::manual_passive
        ? reviewed_original_partition(BootSelection::original_return)!=nullptr
        : uint64_t(esp_timer_get_time())<deadline_us_);
  }
  // B65 read-only snapshot. An armed status is published only after the
  // original hash checks, boot readback and timer start succeeded.
  // Recheck partition identity and timer activity; no mutation or rehash.
  ReturnWindow window()const {
    if(policy_!=ReturnPolicy::timed_trial||status()!=ReturnStatus::armed||!ready()||
       !esp_timer_is_active(timer_)||
       !reviewed_original_partition(BootSelection::original_return))return {};
    const auto clock=esp_timer_get_time();
    if(clock<0||!ready()||status()!=ReturnStatus::armed||
       !esp_timer_is_active(timer_))return {};
    const uint64_t now_ms=uint64_t(clock)/1000, end_ms=deadline_us_/1000;
    if(end_ms<=now_ms+1)return {};
    // Round conservatively; absolute end is fixed for this boot.
    return {true,uint32_t(now_ms),uint32_t(end_ms-now_ms-1)};
  }
  // B28: the already-selected App0 is verified again under the caller's
  // exclusive lease. The original five-minute timer remains armed even if
  // the separate early timer fails. No additional flash write is needed.
  bool request_early_return(MutationGate::Lease &lease){
    if(!lease()||!ready()||early_timer_)return false;
    auto *original=reviewed_original_partition(BootSelection::original_return);
    if(!original||inspect_ah510_original(lease,BootSelection::original_return)!=Result::ok)return false;
    uint8_t digest[32]{};
    if(esp_partition_get_sha256(original,digest)!=ESP_OK||
       std::memcmp(digest,native_digest,sizeof(digest))!=0||!ready())return false;
    esp_timer_create_args_t args{};
    args.callback=dispatch;args.arg=this;args.dispatch_method=ESP_TIMER_TASK;args.name="venta_early";
    if(esp_timer_create(&args,&early_timer_)!=ESP_OK){early_timer_=nullptr;return false;}
    if(esp_timer_start_once(early_timer_,750000)!=ESP_OK){
      esp_timer_delete(early_timer_);early_timer_=nullptr;return false;
    }
    early_requested_.store(true,std::memory_order_release);
    return true;
  }
  // Start in permanent operation: same proof of the original, but the selection stays as it is.
  bool arm_staying(){
    auto expected=ReturnStatus::not_attempted;
    if(!status_.compare_exchange_strong(expected,ReturnStatus::refused))return false;
    policy_=ReturnPolicy::manual_passive;
    MutationGate::Lease locked(gate_);
    if(!locked()||inspect_ah510_original(locked,BootSelection::original_return)!=Result::ok)return false;
    uint8_t digest[32]{};auto *original=reviewed_original_partition(BootSelection::original_return);
    if(!original||esp_partition_get_sha256(original,digest)!=ESP_OK||std::memcmp(digest,native_digest,sizeof(digest))!=0)return false;
    armed_.store(true,std::memory_order_release);status_.store(ReturnStatus::armed);return true;
  }
  // One attempt per boot; never retry boot selection automatically on failure.
  bool arm(ReturnPolicy policy=ReturnPolicy::timed_trial){
    auto expected=ReturnStatus::not_attempted;
    if(!status_.compare_exchange_strong(expected,ReturnStatus::refused))return false;
    policy_=policy;
    MutationGate::Lease locked(gate_);
    if(!locked())return false;
    auto *original=reviewed_original_partition();
    if(!original||inspect_ah510_original(locked)!=Result::ok)return false;
    uint8_t digest[32]{};
    if(esp_partition_get_sha256(original,digest)!=ESP_OK||
       std::memcmp(digest,native_digest,sizeof(digest))!=0)return false;
    esp_timer_create_args_t args{};
    args.callback=dispatch;args.arg=this;args.dispatch_method=ESP_TIMER_TASK;args.name="venta_return";
    if(policy_==ReturnPolicy::timed_trial&&esp_timer_create(&args,&timer_)!=ESP_OK){status_.store(ReturnStatus::timer_error);return false;}
    if(esp_ota_set_boot_partition(original)!=ESP_OK){
      status_.store(ReturnStatus::selection_error);if(timer_){esp_timer_delete(timer_);}
      timer_=nullptr;return false;
    }
    if(!reviewed_original_partition(BootSelection::original_return)){
      status_.store(ReturnStatus::readback_error);if(timer_){esp_timer_delete(timer_);}
      timer_=nullptr;return false;
    }
    // Only the isolated passive profile may use manual mode. App0 is already
    // selected and read back. Never advertise a timed actuator lease here.
    if(policy_==ReturnPolicy::manual_passive){
      armed_.store(true,std::memory_order_release);
      status_.store(ReturnStatus::armed);
      return true;
    }
    deadline_us_=uint64_t(esp_timer_get_time())+duration_us;
    // Publish before starting the timer. The server cannot start until this
    // synchronous on_boot function returns. On timer failure, revoke readiness.
    armed_.store(true,std::memory_order_release);
    if(esp_timer_start_once(timer_,duration_us)!=ESP_OK){
      armed_.store(false,std::memory_order_release);status_.store(ReturnStatus::timer_error);
      if(timer_){esp_timer_delete(timer_);}
      timer_=nullptr;return false;
    }
    status_.store(ReturnStatus::armed);
    return true;
  }
};
}


