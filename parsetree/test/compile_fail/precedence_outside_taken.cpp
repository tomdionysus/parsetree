//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// expect: precedence_outside_taken(
// A precedence action in a match state: there is no operator whose precedence it could read.

#include "parsetree/plugin.h"

using namespace parsetree;

enum class K : std::uint16_t { a };

template <>
struct parsetree::KindNames<K> {
  static constexpr std::array<std::string_view, 1> names{"a"};
};

struct A : Match {
  static constexpr auto rule = match(on("x") >> leaf(K::a) >> precedence(reg(0)) >> go<A>(), no_match >> stop(), end >> stop());
};
constexpr auto machine = grammar<K, A>();
