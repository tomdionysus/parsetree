//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

#pragma once

// What every part of parsetree uses: the "no index" value and the set of byte values.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace parsetree {

// No index: no node, no state, no transition. Positions and indices are 32-bit (the design, section 2).
inline constexpr std::uint32_t none = 0xFFFFFFFFu;

// A set of byte values, one bit each. Span classes, terminator classes, boundaries and skip rules are these.
struct ByteSet {
  std::array<std::uint64_t, 4> bits{};

  constexpr bool has(unsigned char byte) const { return ((bits[byte >> 6] >> (byte & 63u)) & 1u) != 0; }
  constexpr ByteSet& add(unsigned char byte) {
    bits[byte >> 6] |= std::uint64_t{1} << (byte & 63u);
    return *this;
  }
  constexpr bool empty() const { return (bits[0] | bits[1] | bits[2] | bits[3]) == 0; }

  friend constexpr ByteSet operator|(ByteSet a, const ByteSet& b) {
    for (std::size_t i = 0; i < 4; ++i) a.bits[i] |= b.bits[i];
    return a;
  }
  friend constexpr ByteSet operator-(ByteSet a, const ByteSet& b) {
    for (std::size_t i = 0; i < 4; ++i) a.bits[i] &= ~b.bits[i];
    return a;
  }
  friend constexpr ByteSet operator~(ByteSet a) {
    for (std::size_t i = 0; i < 4; ++i) a.bits[i] = ~a.bits[i];
    return a;
  }
  friend constexpr bool operator==(const ByteSet&, const ByteSet&) = default;
};

// The bytes of a string.
constexpr ByteSet bytes(std::string_view text) {
  ByteSet set;
  for (const char c : text) set.add(static_cast<unsigned char>(c));
  return set;
}

// The bytes from low to high, both included.
constexpr ByteSet range(unsigned char low, unsigned char high) {
  ByteSet set;
  for (unsigned b = low; b <= high; ++b) set.add(static_cast<unsigned char>(b));
  return set;
}

}  // namespace parsetree
