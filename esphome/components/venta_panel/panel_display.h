#pragma once
#include "panel_protocol.h"

// Observed logical-element to bus-payload wiring, derived from the address
// mapping and glyph behavior; physical panel markings are not yet validated.
// This renderer has no hardware access and does not initialize the display.
namespace esphome::venta_panel::protocol {
struct ElementBit { uint8_t byte_index; uint8_t mask; };
constexpr std::array<ElementBit, 38> kElements{{
  {4,0x10},{1,0x10},{1,0x04},{4,0x40},{2,0x02},{2,0x01},{0,0x02},{1,0x08},
  {4,0x20},{2,0x08},{2,0x10},{2,0x20},{3,0x01},{4,0x80},{3,0x02},{2,0x40},
  {2,0x04},{2,0x80},{1,0x01},{1,0x02},
  // 0x14–0x1a: left seven-segment digit, a through g
  {4,0x02},{4,0x01},{0,0x10},{3,0x04},{4,0x08},{4,0x04},{0,0x20},
  // 0x1b–0x21: right seven-segment digit, a through g
  {0,0x04},{3,0x80},{3,0x20},{3,0x10},{3,0x08},{0,0x08},{3,0x40},
  // 0x22–0x25: remaining indicators
  {0,0x01},{1,0x80},{1,0x40},{1,0x20}
}};
constexpr bool set_element(Payload &payload, uint8_t id, bool on) {
  if (id >= kElements.size()) return false;
  const auto e = kElements[id];
  auto &v = payload[e.byte_index];
  v = on ? static_cast<uint8_t>(v | e.mask)
         : static_cast<uint8_t>(v & ~e.mask);
  return true;
}
enum class Side : uint8_t { Left, Right };
enum class Glyph : uint8_t {
  Blank=0, Zero=0x3f, One=0x06, Two=0x5b, Three=0x4f,
  Four=0x66, Five=0x6d, Six=0x7d, Seven=0x07, Eight=0x7f,
  Nine=0x6f, Dash=0x40, A=0x77, E=0x79, P=0x73, U=0x3e
};
// Standard seven-segment font: bit 0..6 means a..g, independent of the vendor algorithm.
constexpr std::array<Glyph,10> kDigits{Glyph::Zero,Glyph::One,Glyph::Two,Glyph::Three,
  Glyph::Four,Glyph::Five,Glyph::Six,Glyph::Seven,Glyph::Eight,Glyph::Nine};
constexpr void render_glyph(Payload &p, Side side, Glyph glyph) {
  const uint8_t base = side == Side::Left ? 0x14 : 0x1b;
  const uint8_t bits = static_cast<uint8_t>(glyph);
  for (uint8_t i=0; i<7; ++i) set_element(p, base+i, (bits & (1u<<i)) != 0);
}
constexpr bool render_number(Payload &p, unsigned number) {
  if (number>99) return false;
  render_glyph(p,Side::Left,number<10?Glyph::Blank:kDigits[number/10]);
  render_glyph(p,Side::Right,kDigits[number%10]);
  return true;
}
} // namespace esphome::venta_panel::protocol
