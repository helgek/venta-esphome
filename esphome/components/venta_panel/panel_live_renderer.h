#pragma once
#include "display_contract.h"
#include "panel_display.h"
#include <cstdint>

// Encodes B85/B87 state into the panel's five data bytes and a separate
// abstract backlight plan. No GPIO, I2C, LEDC, motor or network access.
namespace esphome::venta_panel::live_display {
using venta_display::Backlight;
using venta_display::Input;
using venta_display::Frame;
using venta_display::NumberKind;
using venta_display::Pattern;
using protocol::Payload;
using protocol::Side;
using protocol::Glyph;

struct Phase {
  bool number_on=true, mode_on=true, wifi_on=true;
  uint8_t hotspot_elements=1;
};
struct DutyPlan {
  Backlight profile=Backlight::Off;
  // Logical OEM PWM channel values (10-bit/full scale). Not a GPIO mapping
  // or an instruction to write LEDC; exact electrical polarity unqualified.
  uint16_t channel0=0, channel1=0;
};
struct Plan {
  Payload payload{};
  protocol::Frame transactions{};
  DutyPlan backlight{};
  bool firmware_marker_unmapped=false;
  bool dark=true;
};
// OEM static table verified against exact saved ELF; the OEM Sleep path
// scales to ~5% with a minimum 1 (confirmed visibly dim at setting 0).
constexpr std::array<uint16_t,11> kCurve{2,9,23,43,73,119,188,291,445,677,1024};
constexpr DutyPlan duties(const Frame &f) {
  if(f.dark||f.backlight_mode==Backlight::Off)return {};
  const auto level=venta_display::clamp_brightness(f.backlight);
  switch(f.backlight_mode) {
    case Backlight::Standby:return {Backlight::Standby,0,200};
    case Backlight::Normal:
      // Independent interpolation for optional normal brightness; default
      // level 10 is the observed OEM full-scale value.
      return {Backlight::Normal,uint16_t(level?kCurve[level]:0),0};
    case Backlight::SleepLow:{
      const auto duty=uint16_t(uint32_t(kCurve[level])*25u/512u);
      return {Backlight::SleepLow,uint16_t(duty?duty:1),0};
    }
    default:return {};
  }
}
constexpr bool lit(Pattern p,bool phase) {
  switch(p) {
    case Pattern::Steady:return true;
    case Pattern::Blink:case Pattern::BlinkTwice:case Pattern::SlowBlink:case Pattern::FastBlink:return phase;
    default:return false;
  }
}
constexpr void pair(Payload &p,Glyph left,Glyph right) {
  protocol::render_glyph(p,Side::Left,left);
  protocol::render_glyph(p,Side::Right,right);
}
inline Plan encode(const Frame &f,const Phase &phase={}) {
  Plan out;
  // Even if a caller accidentally supplies nonzero flags in a blackout,
  // clear *all* segments and both proposed backlight channels.
  if(f.dark||f.backlight_mode==Backlight::Off) {
    out.transactions=protocol::encode_frame(out.payload);
    return out;
  }
  auto &p=out.payload;
  out.dark=false;
  out.backlight=duties(f);
  out.firmware_marker_unmapped=f.firmware_marker_requested;
  protocol::set_element(p,4,f.power);
  // B87 fixed active-screen group; individual physical labels not assigned.
  if(f.plus_minus) {
    constexpr std::array<uint8_t,10> fixed{7,8,12,13,14,15,16,17,18,19};
    for(auto id:fixed)protocol::set_element(p,id,true);
  }
  const bool target_edit=f.number_kind==NumberKind::Target&&f.number_pattern==Pattern::Blink;
  const bool brightness_edit=f.number_kind==NumberKind::Brightness&&f.number_pattern==Pattern::Blink;
  protocol::set_element(p,2,lit(f.automatic,target_edit?phase.number_on:phase.mode_on));
  protocol::set_element(p,3,lit(f.sleep,brightness_edit?phase.number_on:phase.mode_on));
  if(f.stage<=3)
    for(uint8_t i=0;i<f.stage;++i)protocol::set_element(p,uint8_t(9+i),true);
  // Distinct static/OEM warning candidates. Their actual warning-source
  // qualification is external; no raw signal is classified here.
  protocol::set_element(p,0,f.service);
  protocol::set_element(p,1,f.water);
  unsigned wifi=0;
  if(f.wifi==Pattern::AscendingSegments)wifi=phase.hotspot_elements<=4?phase.hotspot_elements:0;
  else if(lit(f.wifi,phase.wifi_on))wifi=f.wifi_dot?1:4;
  for(unsigned i=0;i<wifi;++i)protocol::set_element(p,uint8_t(34+i),true);
  if(lit(f.number_pattern,phase.number_on)) {
    switch(f.number_kind) {
      case NumberKind::Humidity:case NumberKind::Target:case NumberKind::Brightness:
        if(f.number&&*f.number<=99) {
          protocol::render_number(p,*f.number);
          // Both markers track the visible humidity/target number. The
          // individual label-to-bit identity is still unverified.
          if(f.percent&&f.number_kind!=NumberKind::Brightness) {
            protocol::set_element(p,5,true);protocol::set_element(p,6,true);
          }
        }
        break;
      case NumberKind::WaterDashes:case NumberKind::Unavailable:pair(p,Glyph::Dash,Glyph::Dash);break;
      case NumberKind::E1:pair(p,Glyph::E,Glyph::One);break;
      case NumberKind::E2:pair(p,Glyph::E,Glyph::Two);break;
      case NumberKind::E3:pair(p,Glyph::E,Glyph::Three);break;
      case NumberKind::Update:pair(p,Glyph::U,Glyph::P);break;
      default:break;
    }
  }
  out.transactions=protocol::encode_frame(p);
  return out;
}
// Selected initial timing values, pending measurement of OEM blink periods.
// The same number phase drives the corresponding edit indicator.
constexpr uint32_t kBlinkHalfMs=500,kWifiSlowHalfMs=1000,kWifiFastHalfMs=250,
                   kHotspotStepMs=250,kPreviewDurationMs=2000;
constexpr bool blink(uint32_t elapsed,uint32_t half) {return (elapsed/half)%2u==0;}
class Pipeline {
 public:
  Plan update(Input in,uint32_t now) {
    // Each assertion opens exactly one two-flash preview window. Holding the
    // request cannot continuously restart it, including clock rollover.
    if(!in.target_preview||!in.supply||!in.power||!in.automatic||in.sleep||
       in.edit!=venta_display::Edit::None||in.error!=venta_display::Error::None||in.water_warning||in.updating) {
      preview_active_=false;
      preview_expired_=false;
      in.target_preview=false;
    } else {
      if(!preview_active_) {preview_active_=true;preview_epoch_=now;preview_expired_=false;}
      if(uint32_t(now-preview_epoch_)>=kPreviewDurationMs)preview_expired_=true;
      in.target_preview=!preview_expired_;
    }
    auto f=venta_display::render(in);
    if(!initialized_||f.number_kind!=number_kind_||f.number_pattern!=number_pattern_)number_epoch_=now;
    if(!initialized_||f.automatic!=auto_pattern_||f.sleep!=sleep_pattern_)mode_epoch_=now;
    if(!initialized_||f.wifi!=wifi_pattern_||f.wifi_dot!=wifi_dot_)wifi_epoch_=now;
    initialized_=true;
    number_kind_=f.number_kind;number_pattern_=f.number_pattern;
    auto_pattern_=f.automatic;sleep_pattern_=f.sleep;wifi_pattern_=f.wifi;wifi_dot_=f.wifi_dot;
    const auto n=uint32_t(now-number_epoch_), m=uint32_t(now-mode_epoch_),w=uint32_t(now-wifi_epoch_);
    const bool n_on=f.number_pattern==Pattern::BlinkTwice
      ?blink(uint32_t(now-preview_epoch_),kBlinkHalfMs):blink(n,kBlinkHalfMs);
    const auto wifi_half=f.wifi==Pattern::SlowBlink?kWifiSlowHalfMs:kWifiFastHalfMs;
    Phase phase{n_on,blink(m,kBlinkHalfMs),blink(w,wifi_half),uint8_t(1+(w/kHotspotStepMs)%4u)};
    return encode(f,phase);
  }
 private:
  bool initialized_=false,preview_active_=false,preview_expired_=false,wifi_dot_=false;
  uint32_t preview_epoch_=0,number_epoch_=0,mode_epoch_=0,wifi_epoch_=0;
  NumberKind number_kind_=NumberKind::Blank;
  Pattern number_pattern_=Pattern::Off,auto_pattern_=Pattern::Off,sleep_pattern_=Pattern::Off,wifi_pattern_=Pattern::Off;
};
}
