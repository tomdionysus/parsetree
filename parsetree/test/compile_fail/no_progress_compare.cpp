//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// expect: no_progress(
// A compare state, which consumes nothing, whose equal outcome leads back to it: the check does not know
// the registers, so it counts the loop as one that may never end.

#include "parsetree/plugin.h"

using namespace parsetree;

enum class K : std::uint16_t { a, b };

template <>
struct parsetree::KindNames<K> {
  static constexpr std::array<std::string_view, 2> names{"a", "b"};
};

struct C;
struct A : Match {
  static constexpr auto rule = match(on("x") >> leaf(K::a) >> set(reg(0), 1) >> go<C>(), no_match >> leaf(K::b) >> stop(), end >> stop());
};
struct C : Compare {
  static constexpr auto rule = compare(reg(0), 1u, less >> go<A>(), equal >> go<C>(), greater >> go<A>());
};
constexpr auto machine = grammar<K, A, C>();
