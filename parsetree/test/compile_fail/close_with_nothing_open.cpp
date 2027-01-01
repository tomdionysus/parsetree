//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// expect: close_with_nothing_open(
// A close where nothing the plugin opened is open.

#include "parsetree/plugin.h"

using namespace parsetree;

enum class K : std::uint16_t { a, b };

template <>
struct parsetree::KindNames<K> {
  static constexpr std::array<std::string_view, 2> names{"a", "b"};
};

struct A : Match {
  static constexpr auto rule = match(on("x") >> leaf(K::a) >> close() >> go<A>(), no_match >> leaf(K::b) >> stop(), end >> stop());
};
constexpr auto machine = grammar<K, A>();
