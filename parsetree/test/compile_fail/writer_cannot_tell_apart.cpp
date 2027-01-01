//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// expect: writer_cannot_tell_apart(
// The key's outcome and no_match both make a leaf of kind a, so the writer cannot tell them apart. (A
// no_match and an end that both stop are one choice, decision 39, and are not a fault.)

#include "parsetree/plugin.h"

using namespace parsetree;

enum class K : std::uint16_t { a, b };

template <>
struct parsetree::KindNames<K> {
  static constexpr std::array<std::string_view, 2> names{"a", "b"};
};

struct A : Match {
  static constexpr auto rule = match(on("x") >> leaf(K::a) >> stop(), no_match >> leaf(K::a) >> stop(), end >> stop());
};
constexpr auto machine = grammar<K, A>();
