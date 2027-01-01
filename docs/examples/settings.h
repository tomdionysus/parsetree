//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

#pragma once

// The worked example of docs/writing-a-plugin.md: a settings file of "name = value" lines, with blank
// lines and "#" comments between them. Every input yields a tree that tiles it. A name with no "=" after
// it is a setting with no value (a flag); a setting with nothing after its "=" holds an empty value leaf;
// a line that starts with a byte no name can start with holds an error leaf.

#include <array>
#include <cstdint>
#include <string_view>

#include "parsetree/plugin.h"

namespace example::settings {

enum class Kind : std::uint16_t { setting, name, value, error };

}  // namespace example::settings

template <>
struct parsetree::KindNames<example::settings::Kind> {
  static constexpr std::array<std::string_view, 4> names{"setting", "name", "value", "error"};
};

namespace example::settings {

using namespace parsetree;

// Between settings: spaces, line ends and comments, all trivia.
inline constexpr SkipRule between = skip(bytes(" \t\r\n"), comment("#", "\n"));
// Within a line: spaces and tabs, and the carriage return of a CRLF line end.
inline constexpr SkipRule spaces = skip(bytes(" \t\r"));
inline constexpr ByteSet name_bytes = range('a', 'z') | range('A', 'Z') | range('0', '9') | bytes("_.-");
inline constexpr ByteSet line_bytes = ~bytes("\r\n");
inline constexpr ByteSet junk_bytes = ~bytes("\n");

struct Line;
struct Name;
struct Equals;
struct Value;
struct Junk;

// The entry: at the end of input the parse stops; anything else starts a setting.
struct Line : Match {
  static constexpr auto skip = between;
  static constexpr auto rule = match(no_match >> open(Kind::setting) >> go<Name>(), end >> stop());
};
// A setting's name; a line that does not start with one goes to Junk. A span's end means that the input
// ran out before it had min bytes, which cannot happen here: Line comes here only at a byte.
struct Name : Span {
  static constexpr auto rule = span(name_bytes, matched >> leaf(Kind::name) >> go<Equals>(), no_match >> go<Junk>(), end >> stop());
};
struct Equals : Match {
  static constexpr auto skip = spaces;
  static constexpr auto rule = match(on("=") >> go<Value>(), no_match >> close() >> go<Line>(), end >> close() >> go<Line>());
};
// The rest of the line, which may be empty; trailing spaces are part of the value. With min 0 the span
// always matches, so no_match and end never happen.
struct Value : Span {
  static constexpr auto skip = spaces;
  static constexpr std::uint32_t min = 0;
  static constexpr auto rule = span(line_bytes, matched >> leaf(Kind::value) >> close() >> go<Line>(), no_match >> stop(), end >> stop());
};
// What a line holds from a byte that cannot start a name, up to its end. Line's skip has taken every
// line end, so Junk is entered only at a byte it takes and its no_match never happens; the grammar must
// still say where it goes. Nor can its end.
struct Junk : Span {
  static constexpr auto rule = span(junk_bytes, matched >> leaf(Kind::error) >> close() >> go<Line>(), no_match >> stop(), end >> stop());
};

inline constexpr auto grammar = parsetree::grammar<Kind, Line, Name, Equals, Value, Junk>();

}  // namespace example::settings
