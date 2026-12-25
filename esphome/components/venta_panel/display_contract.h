#pragma once
#include <cstdint>
#include <optional>

// B85 owner-approved semantic contract, refined by the B87 live display
// evidence. No I2C, GPIO, motor, network commands or persistence.
namespace venta_display {
enum class NumberKind:uint8_t {Blank,Humidity,Target,Brightness,WaterDashes,Unavailable,E1,E2,E3,Update};
enum class Pattern:uint8_t {Off,Steady,Blink,BlinkTwice,SlowBlink,FastBlink,AscendingSegments};
enum class Wifi:uint8_t {Disabled,Disconnected,LocalConnected,ControllerConnected,Hotspot};
enum class Edit:uint8_t {None,Target,Brightness};
enum class Error:uint8_t {None,Enclosure,Motor,NetworkSetup};
// Level zero in SleepLow is a visible minimum, unlike blackout.
enum class Backlight:uint8_t {Off,Standby,Normal,SleepLow};

struct Input {
  bool supply=true, power=false, automatic=false, sleep=false;
  bool water_warning=false, service_due=false, updating=false;
  bool auto_dim=true; // owner's configurable automatic dimming
  uint32_t idle_ms=0;
  bool touch_wake=false; // caller keeps display awake for the wake window
  bool target_preview=false; // caller emits exactly two target flashes
  uint8_t target=50, brightness=10, sleep_brightness=0;
  std::optional<uint8_t> humidity, observed_stage; // 0 is observed stopped
  Wifi wifi=Wifi::Disconnected;
  Edit edit=Edit::None;
  Error error=Error::None; // separately qualified source, not a raw GPIO claim
};
struct Frame {
  uint8_t backlight=0;
  Backlight backlight_mode=Backlight::Off;
  bool dark=true, power=false, humidity_label=false, percent=false, plus_minus=false;
  bool water=false, service=false, wifi_dot=false, firmware_marker_requested=false;
  uint8_t stage=0; // 0 -> no stage lamps
  std::optional<uint8_t> number;
  NumberKind number_kind=NumberKind::Blank;
  Pattern number_pattern=Pattern::Off, sleep=Pattern::Off, automatic=Pattern::Off,wifi=Pattern::Off;
};
constexpr uint8_t clamp_brightness(uint8_t n){return n>10?10:n;}
constexpr bool target_ok(uint8_t n){return n>=30&&n<=70;}
inline Frame render(const Input &s) {
  Frame f;
  if(!s.supply)return f;
  // Owner-approved Sleep blackout exceptions: qualified E1, E2, E3 only.
  // WATER, SERVICE and UP do not independently wake the panel.
  const bool wake_error=s.error==Error::Enclosure||s.error==Error::Motor||s.error==Error::NetworkSetup;
  const bool sleep_edit=s.power&&s.edit==Edit::Brightness&&s.sleep;
  const bool target_edit=s.power&&s.edit==Edit::Target&&!s.sleep;
  const bool edit_visible=sleep_edit||target_edit;
  const bool automatic_blackout=s.sleep&&s.auto_dim&&s.idle_ms>=3000&&!s.touch_wake;
  if(automatic_blackout&&!wake_error&&!edit_visible)return f;
  // The OEM minimum Sleep brightness (setting 0) was visibly dim, not
  // black. The owner's separate 3-second blackout clears all segments.
  const bool sleep_low=s.power&&s.sleep&&s.auto_dim&&!s.touch_wake&&!wake_error;
  f.backlight=clamp_brightness(s.brightness);
  if(sleep_low) {
    f.backlight_mode=Backlight::SleepLow;
    f.backlight=clamp_brightness(s.sleep_brightness);
  } else {
    if(f.backlight==0&&(s.touch_wake||wake_error||edit_visible)) f.backlight=10;
    if(!f.backlight)return Frame{};
    f.backlight_mode=(!s.power&&!wake_error&&!s.water_warning&&!s.updating)
      ?Backlight::Standby:Backlight::Normal;
  }
  f.dark=false;f.power=true;f.firmware_marker_requested=true;
  // B87 confirmed connected standby shows only Power. The owner's earlier
  // observation was a flashing WLAN indicator when disconnected in standby.
  if(s.power||s.wifi==Wifi::Disconnected||s.wifi==Wifi::Hotspot) {
    switch(s.wifi){
      case Wifi::Disabled:f.wifi_dot=true;f.wifi=Pattern::Steady;break;
      case Wifi::Disconnected:f.wifi=Pattern::FastBlink;break;
      case Wifi::LocalConnected:f.wifi=Pattern::SlowBlink;break;
      case Wifi::ControllerConnected:f.wifi=Pattern::Steady;break;
      case Wifi::Hotspot:f.wifi=Pattern::AscendingSegments;break;
    }
  }
  // Standby ordinarily retains power and connectivity indication. Alert
  // visibility is independent of requested power; this is a design choice.
  if(s.power){
    f.plus_minus=true;f.humidity_label=true;
    f.sleep=sleep_edit?Pattern::Blink:Pattern::Steady;
    f.automatic=target_edit||(s.automatic&&!s.sleep)?Pattern::Blink:Pattern::Steady;
    if(s.observed_stage&&*s.observed_stage>=1&&*s.observed_stage<=3)
      f.stage=*s.observed_stage;
  }
  f.service=s.service_due&&(s.power||s.water_warning||wake_error||s.updating);
  if(s.error!=Error::None){
    switch(s.error){
      case Error::Enclosure:f.number_kind=NumberKind::E1;break;
      case Error::Motor:f.number_kind=NumberKind::E2;break;
      case Error::NetworkSetup:f.number_kind=NumberKind::E3;break;
      default:break;
    }
    f.number_pattern=Pattern::Steady;
    // Do not display a requested stage as if it were running. Preserve a
    // valid observed nonzero stage to reveal unexpected physical feedback.
    return f;
  }
  if(s.water_warning){
    f.number_kind=NumberKind::WaterDashes;f.number_pattern=Pattern::Blink;
    f.water=true;f.humidity_label=true;return f;
  }
  if(s.updating){f.number_kind=NumberKind::Update;f.number_pattern=Pattern::Steady;return f;}
  if(!s.power)return f;
  if(sleep_edit){f.humidity_label=false;f.percent=false;f.number_kind=NumberKind::Brightness;f.number=clamp_brightness(s.sleep_brightness);f.number_pattern=Pattern::Blink;return f;}
  if(target_edit||(!s.sleep&&s.automatic&&s.target_preview)){
    if(target_ok(s.target)){f.number_kind=NumberKind::Target;f.number=s.target;f.percent=true;
      f.number_pattern=target_edit?Pattern::Blink:Pattern::BlinkTwice;return f;}
  }
  if(s.humidity&&*s.humidity<=99){
    f.number_kind=NumberKind::Humidity;f.number=*s.humidity;f.percent=true;f.number_pattern=Pattern::Steady;
  }else{
    f.number_kind=NumberKind::Unavailable;f.number_pattern=Pattern::Steady;
  }
  return f;
}
}
