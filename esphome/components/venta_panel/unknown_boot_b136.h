#pragma once
#include <cstdint>
// What to do when the original firmware is not the reviewed AH510 image.
namespace venta_b136 {
enum class Boot:uint8_t {NotStarted,Known,UnknownReturn,UnknownStay,Refused,Alone}; // Alone: replaced by updates of this firmware
constexpr bool unknown(Boot b){return b==Boot::UnknownReturn||b==Boot::UnknownStay;}
// known_ready: the unchanged AH510 start succeeded. known_selected: it already chose the
// reviewed original for the next start and armed its own timer; then nothing is added here.
// Port: other_app(), other_valid(), select_other(), other_selected(). select_other() is the
// only write (next-start choice), attempted once and only for a complete, valid image.
template<class Port> Boot decide(bool known_ready,bool known_selected,Port &p){
  if(known_ready)return Boot::Known;
  if(known_selected)return Boot::Refused;
  if(!p.other_app()||!p.other_valid())return Boot::UnknownStay;
  if(!p.other_selected()&&!p.select_other())return Boot::UnknownStay;
  return p.other_selected()?Boot::UnknownReturn:Boot::UnknownStay;
}
}
