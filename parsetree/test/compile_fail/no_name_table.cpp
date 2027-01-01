//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// expect: a grammar's kinds have a name table
// A grammar whose kind enumeration has no KindNames.

#include "parsetree/plugin.h"

using namespace parsetree;

enum class K : std::uint16_t { a, b };

struct A : Match {
  static constexpr auto rule = match(on("x") >> leaf(K::a) >> stop(), no_match >> leaf(K::b) >> stop(), end >> stop());
};
constexpr auto machine = grammar<K, A>();
