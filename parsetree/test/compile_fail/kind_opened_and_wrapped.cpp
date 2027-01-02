//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// expect: kind_opened_and_wrapped(
// The kind a is wrapped and also made a leaf: the writer knows a wrapped node by its kind, so it could not
// tell the leaf from the wrap.

#include "parsetree/plugin.h"

using namespace parsetree;

enum class K : std::uint16_t { a, b };

template <>
struct parsetree::KindNames<K> {
  static constexpr std::array<std::string_view, 2> names{"a", "b"};
};

struct A : Match {
  static constexpr auto rule = match(on("x") >> leaf(K::a) >> go<A>(), on("+") >> wrap(K::a, 2) >> go<A>(), no_match >> leaf(K::b) >> stop(), end >> stop());
};
constexpr auto machine = grammar<K, A>();
