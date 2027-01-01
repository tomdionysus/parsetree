//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// expect: no_progress(
// Two states whose no_match outcomes lead to each other, consuming nothing.

#include "parsetree/plugin.h"

using namespace parsetree;

enum class K : std::uint16_t { a, b };

template <>
struct parsetree::KindNames<K> {
  static constexpr std::array<std::string_view, 2> names{"a", "b"};
};

struct B;
struct A : Match {
  static constexpr auto rule = match(on("x") >> leaf(K::a) >> go<A>(), no_match >> go<B>(), end >> stop());
};
struct B : Match {
  static constexpr auto rule = match(on("y") >> leaf(K::b) >> go<A>(), no_match >> go<A>(), end >> stop());
};
constexpr auto machine = grammar<K, A, B>();
