#pragma once
#include <cstddef>
#include <cstdint>
// Updates over the network, and operation without the Venta Original Firmware. Host-testable rules.
// An update always goes into the program slot that is not running. The first one therefore replaces
// the Venta Original Firmware; from then on both slots hold versions of this firmware.
namespace venta_b139 {
inline constexpr size_t update_limit=0x1dc000; // the settings lie behind this offset of the second slot
enum class Update:uint8_t {Go,Size,Model,Locked,NotPermanent,Busy,NotStored,FanRuns};
struct Facts {
  bool alone=false;      // the Venta Original Firmware is already gone
  bool confirmed=false;  // model confirmed as AH510
  bool allowed=false;    // owner allowed overwriting, and this is stored
  bool permanent=false;  // this firmware is selected for the next start and has run healthy
  bool busy=false;       // download, return, restart or Wi-Fi change in progress
  size_t size=0;         // 0: unknown, never accepted
};
constexpr Update check(const Facts &f){
  if(!f.size||f.size>update_limit)return Update::Size;
  if(f.busy)return Update::Busy;
  if(f.alone)return Update::Go;
  return !f.confirmed?Update::Model:!f.allowed?Update::Locked:!f.permanent?Update::NotPermanent:Update::Go;
}
constexpr const char *text(Update u){
  switch(u){
    case Update::Go:return "accepted";
    case Update::Size:return "the file is too large or its size is unknown";
    case Update::Model:return "confirm the model on the web page first";
    case Update::Locked:return "the Venta Original Firmware is protected. Allow overwriting on the web page of the device first";
    case Update::NotPermanent:return "switch on permanent operation on the web page of the device first";
    case Update::Busy:return "something else is in progress, please try again in a minute";
    case Update::NotStored:return "the settings could not be saved, please try again";
    default:return "the fan does not stop";
  }
}
// What lies in the first slot while this firmware runs from the second one.
enum class First:uint8_t {Reference,Other,Unreadable};
// Gone only if the owner had allowed it or the first slot holds this very project. Anything else that
// does not match stays an unknown model with locked controls.
constexpr bool original_gone(bool runs_from_first,First first,bool allowed,bool same_project){
  return runs_from_first||(first!=First::Reference&&(allowed||same_project));
}
// Without the Venta Original Firmware the other slot is the way back. A version that has not run
// healthy yet leaves the previous one selected, so that unplugging ends there.
enum class Pick:uint8_t {Own,Other,OtherNow};
constexpr Pick pick(bool crashed_too_often,bool proven,bool other_valid){
  return !other_valid?Pick::Own:crashed_too_often?Pick::OtherNow:proven?Pick::Own:Pick::Other;
}
}
