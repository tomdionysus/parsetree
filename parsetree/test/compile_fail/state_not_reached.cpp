//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// expect: state_not_reached(
// A grammar with a state the parse can never enter.

#include "parsetree/plugin.h"

using namespace parsetree;

enum class K : std::uint16_t { a, b };

template <>
struct parsetree::KindNames<K> {
  static constexpr std::array<std::string_view, 2> names{"a", "b"};
};

struct A : Match {
  static constexpr auto rule = match(on("x") >> leaf(K::a) >> stop(), no_match >> leaf(K::b) >> stop(), end >> stop());
};
struct B : Match {
  static constexpr auto rule = match(on("x") >> leaf(K::a) >> stop(), no_match >> leaf(K::b) >> stop(), end >> stop());
};
constexpr auto machine = grammar<K, A, B>();
