//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

#pragma once

// JSON, RFC 8259, as a parsetree grammar. Every input yields a tree that tiles it: what does not fit is an
// error node, a token the grammar expected and did not find is an empty missing leaf, a value cut off by
// the end of input is an empty truncated leaf, and the closing quote of a string cut off by it is an empty
// unterminated leaf. A string holds its content up to the first byte RFC 8259 does not allow there, a
// control byte or a bad escape; from that byte to the closing quote is an invalid leaf.

#include <cstdint>

#include "parsetree/plugin.h"

namespace parsetree::plugins::json {

enum class Kind : std::uint16_t {
  object,
  array,
  member,
  key,
  string,
  number,
  literal_true,
  literal_false,
  literal_null,
  error,
  junk,
  missing,
  missing_colon,
  truncated,
  unclosed,
  unterminated,
  invalid,
};

}  // namespace parsetree::plugins::json

template <>
struct parsetree::KindNames<parsetree::plugins::json::Kind> {
  static constexpr std::array<std::string_view, 17> names{"object",        "array",     "member",   "key",          "string", "number",
                                                          "true",          "false",     "null",     "error",        "junk",   "missing",
                                                          "missing_colon", "truncated", "unclosed", "unterminated", "invalid"};
};

namespace parsetree::plugins::json {

namespace states {

inline constexpr SkipRule whitespace = parsetree::skip(bytes(" \t\n\r"));
inline constexpr ByteSet word = range('a', 'z') | range('A', 'Z') | range('0', '9');
// The bytes that end a run of junk: whitespace and the structural bytes that close or separate.
inline constexpr ByteSet stops = bytes(" \t\n\r,:]}");
inline constexpr ByteSet digit = range('0', '9');
// RFC 8259, section 6: an optional minus, an integer part without leading zeros, an optional fraction and
// an optional exponent.
inline constexpr auto number = sequence(optional("-"), either("0", sequence(range('1', '9'), zero_or_more(digit))), optional(sequence(".", one_or_more(digit))),
                                        optional(sequence(bytes("eE"), optional(bytes("+-")), one_or_more(digit))));
inline constexpr ByteSet hex = digit | range('a', 'f') | range('A', 'F');
// RFC 8259, section 7: any byte but a quote, a backslash or a control byte, or one of the nine escapes.
inline constexpr auto characters =
    zero_or_more(either(~(bytes("\"\\") | range(0x00, 0x1f)), sequence("\\", either(bytes("\"\\/bfnrt"), sequence("u", hex, hex, hex, hex)))));

// Any bytes up to a closing quote, an escaped quote being content, and a backslash at the end of input.
inline constexpr ByteSet any = ~ByteSet{};
inline constexpr auto rest_of_string = either(sequence(one_or_more(either(~bytes("\"\\"), sequence("\\", any))), optional("\\")), "\\");

struct Document;
struct After;
struct Trailing;
struct Value;
struct Number;
struct Junk;
struct String;
struct StringClose;
struct StringBad;
struct ArrayFirst;
struct ArrayNext;
struct ArrayJunk;
struct ObjectFirst;
struct ObjectNext;
struct ObjectJunk;
struct Member;
struct KeyJunk;
struct KeyString;
struct KeyClose;
struct KeyBad;
struct Colon;
struct MemberEnd;

// The text is one value, then nothing but whitespace. The value's states say what the end of input means,
// so the document has one way in: a take of nothing, whose only outcome is done.
struct Document : Take {
  static constexpr auto skip = whitespace;
  static constexpr auto rule = take(0u, done >> call<Value, After>(), end >> stop());
};
struct After : Match {
  static constexpr auto skip = whitespace;
  static constexpr auto rule = match(no_match >> go<Trailing>(), end >> stop());
};
struct Trailing : Span {
  static constexpr auto rule = span(~bytes(" \t\n\r"), matched >> leaf(Kind::junk) >> go<After>(), no_match >> stop(), end >> stop());
};

// A match that runs out of input partway through a key is a no_match: the number and junk states
// that follow take those bytes.
struct Value : Match {
  static constexpr auto skip = whitespace;
  static constexpr ByteSet boundary = word;
  static constexpr auto rule =
      match(on("{") >> open(Kind::object) >> go<ObjectFirst>(), on("[") >> open(Kind::array) >> go<ArrayFirst>(), on("\"") >> go<String>(),
            on("true") >> leaf(Kind::literal_true) >> ret(), on("false") >> leaf(Kind::literal_false) >> ret(), on("null") >> leaf(Kind::literal_null) >> ret(),
            no_match >> go<Number>(), end >> go<Number>());
};
// The longest number; what follows it that the number cannot hold is left for the state after. A number
// cut off by the end of input, such as "-" or "1.", is truncated, and holds what there is of it.
struct Number : Pattern {
  static constexpr auto rule = pattern(number, matched >> leaf(Kind::number) >> ret(), no_match >> go<Junk>(), end >> leaf(Kind::truncated) >> ret());
};
struct Junk : Span {
  static constexpr auto rule =
      span(~stops, matched >> leaf(Kind::error) >> ret(), no_match >> leaf(Kind::missing) >> ret(), end >> leaf(Kind::truncated) >> ret());
};
// The content may be empty, so the pattern always matches.
struct String : Pattern {
  static constexpr auto rule = pattern(characters, matched >> leaf(Kind::string) >> go<StringClose>(), no_match >> go<StringClose>(), end >> go<StringClose>());
};
struct StringClose : Match {
  static constexpr auto rule = match(on("\"") >> ret(), no_match >> go<StringBad>(), end >> leaf(Kind::unterminated) >> ret());
};
// From the byte the content could not hold to the closing quote or the end of input, escapes included: it
// always takes at least that byte, so the quote state follows with one way in.
struct StringBad : Pattern {
  static constexpr auto rule = pattern(rest_of_string, matched >> leaf(Kind::invalid) >> go<StringClose>(), no_match >> stop(), end >> stop());
};

struct ArrayFirst : Match {
  static constexpr auto skip = whitespace;
  static constexpr auto rule = match(on("]") >> close() >> ret(), no_match >> call<Value, ArrayNext>(), end >> leaf(Kind::unclosed) >> close() >> ret());
};
struct ArrayNext : Match {
  static constexpr auto skip = whitespace;
  static constexpr auto rule =
      match(on(",") >> call<Value, ArrayNext>(), on("]") >> close() >> ret(), no_match >> go<ArrayJunk>(), end >> leaf(Kind::unclosed) >> close() >> ret());
};
// Bytes an array cannot hold here, up to the next separator; whatever follows the separator is parsed.
struct ArrayJunk : Span {
  static constexpr auto rule = span(~bytes(" \t\n\r,]"), matched >> leaf(Kind::junk) >> go<ArrayNext>(), no_match >> go<ArrayNext>(), end >> go<ArrayNext>());
};

struct ObjectFirst : Match {
  static constexpr auto skip = whitespace;
  static constexpr auto rule = match(on("}") >> close() >> ret(), no_match >> call<Member, ObjectNext>(), end >> leaf(Kind::unclosed) >> close() >> ret());
};
struct ObjectNext : Match {
  static constexpr auto skip = whitespace;
  static constexpr auto rule =
      match(on(",") >> call<Member, ObjectNext>(), on("}") >> close() >> ret(), no_match >> go<ObjectJunk>(), end >> leaf(Kind::unclosed) >> close() >> ret());
};
// Bytes an object cannot hold here, up to the next separator.
struct ObjectJunk : Span {
  static constexpr auto rule =
      span(~bytes(" \t\n\r,}"), matched >> leaf(Kind::junk) >> go<ObjectNext>(), no_match >> go<ObjectNext>(), end >> go<ObjectNext>());
};

// A member is a key, a colon and a value, each of which may be missing.
struct Member : Match {
  static constexpr auto skip = whitespace;
  static constexpr auto rule =
      match(on("\"") >> open(Kind::member) >> go<KeyString>(), no_match >> open(Kind::error) >> go<KeyJunk>(), end >> leaf(Kind::truncated) >> ret());
};
struct KeyJunk : Span {
  static constexpr auto rule = span(~stops, matched >> leaf(Kind::error) >> go<Colon>(), no_match >> leaf(Kind::missing) >> go<Colon>(),
                                    end >> leaf(Kind::unclosed) >> close() >> ret());
};
struct KeyString : Pattern {
  static constexpr auto rule = pattern(characters, matched >> leaf(Kind::key) >> go<KeyClose>(), no_match >> go<KeyClose>(), end >> go<KeyClose>());
};
struct KeyClose : Match {
  static constexpr auto rule = match(on("\"") >> go<Colon>(), no_match >> go<KeyBad>(), end >> leaf(Kind::unterminated) >> close() >> ret());
};
struct KeyBad : Pattern {
  static constexpr auto rule = pattern(rest_of_string, matched >> leaf(Kind::invalid) >> go<KeyClose>(), no_match >> stop(), end >> stop());
};
struct Colon : Match {
  static constexpr auto skip = whitespace;
  static constexpr auto rule =
      match(on(":") >> call<Value, MemberEnd>(), no_match >> leaf(Kind::missing_colon) >> call<Value, MemberEnd>(), end >> close() >> ret());
};
// Closes the member once its value returns: a take of nothing, whose only outcome is done.
struct MemberEnd : Take {
  static constexpr auto rule = take(0u, done >> close() >> ret(), end >> close() >> ret());
};

}  // namespace states

inline constexpr auto grammar = parsetree::grammar<Kind, states::Document, states::After, states::Trailing, states::Value, states::Number, states::Junk,
                                                   states::String, states::StringClose, states::StringBad, states::ArrayFirst, states::ArrayNext,
                                                   states::ArrayJunk, states::ObjectFirst, states::ObjectNext, states::ObjectJunk, states::Member,
                                                   states::KeyJunk, states::KeyString, states::KeyClose, states::KeyBad, states::Colon, states::MemberEnd>();

}  // namespace parsetree::plugins::json
