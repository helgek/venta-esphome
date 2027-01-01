#pragma once
#include "original_check_b138.h"
// Way back once the original is no longer on the device: takes the program out of an uploaded
// backup and writes it to its own slot. Order: everything except the first 4 KiB, check of the
// file, first 4 KiB, check of the complete slot, only then the choice for the next start.
// The running firmware stays selected and untouched until the very last step.
namespace venta_b138 {
// Slot: bool running_elsewhere(), erase(offset of 4 KiB), program(offset,p,n), read(offset,p,n),
//       bool expected(p,n) (first 4 KiB, before anything is erased), bool is_original() (digest of the complete slot), bool select() (next start).
template<class Slot> class OriginalRestore:public BackupReader<OriginalRestore<Slot>> {
  using Base=BackupReader<OriginalRestore<Slot>>;friend Base;
  using Base::at_;using Base::result_;using Base::damaged;
  static constexpr uint32_t sector=4096;
 public:
  explicit OriginalRestore(Slot &s):s_(s){if(!s_.running_elsewhere())result_=Verdict::ReadError;}
 private:
  bool bytes(const uint8_t *p,size_t n){
    for(size_t i=0;i<n;++i){
      const uint32_t a=at_+uint32_t(i);
      if(a<program_at||a>=program_end_at)continue;
      block_.push_back(p[i]);
      if(block_.size()<sector)continue;
      const uint32_t o=a+1-program_at-sector;
      if(!o){
        if(block_[0]!=0xe9||!s_.expected(block_.data(),sector)){result_=Verdict::NotOriginal;return false;} // nothing changed so far
        first_=block_;
        if(!s_.erase(0)){result_=Verdict::ReadError;return false;} // from now on the slot cannot start
      }else if(!put(o,block_))return false;
      block_.clear();
    }
    return true;
  }
  bool put(uint32_t o,const std::vector<uint8_t> &b){
    std::vector<uint8_t> back(sector);
    if((o&&!s_.erase(o))||!s_.program(o,b.data(),sector)||!s_.read(o,back.data(),sector)||back!=b){result_=Verdict::ReadError;return false;}
    return true;
  }
  void end(){
    if(damaged()){result_=Verdict::Damaged;return;}
    if(!put(0,first_))return;
    if(!s_.is_original()){s_.erase(0);result_=Verdict::NotOriginal;return;}
    result_=s_.select()?Verdict::Good:Verdict::ReadError;
  }
  Slot &s_;std::vector<uint8_t> block_,first_;
};
}
