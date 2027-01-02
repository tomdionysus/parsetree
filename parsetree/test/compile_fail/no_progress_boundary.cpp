//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// expect: no_progress(
// A whole key whose byte begins a longer key that ends in the boundary: at "xaa" the walk takes "xa",
// refuses it at the boundary and does not fall back to "x", so the no_match may come at x, and the span
// after it, which stops at x, leads back without consuming.

#include "parsetree/plugin.h"

using namespace parsetree;

enum class K : std::uint16_t { a, b, c };

template <>
struct parsetree::KindNames<K> {
  static constexpr std::array<std::string_view, 3> names{"a", "b", "c"};
};

struct Other;
struct Keys : Match {
  static constexpr ByteSet boundary = bytes("a");
  static constexpr auto rule = match(on("x") >> leaf(K::a) >> go<Keys>(), on("xa") >> leaf(K::b) >> go<Keys>(), no_match >> go<Other>(), end >> stop());
};
struct Other : Span {
  static constexpr auto rule = span(~bytes("x"), matched >> leaf(K::c) >> go<Keys>(), no_match >> go<Keys>(), end >> stop());
};
constexpr auto machine = grammar<K, Keys, Other>();
