//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

#pragma once

// C99 (ISO/IEC 9899:1999), preprocessed source, as a parsetree grammar. This is the hard slice, in progress:
// so far expressions (Annex A.2.1) as expression statements, without casts, sizeof of a type name and
// compound literals, which need declarations. Nothing here is complete C.
//
// A string is a node holding its literals, since adjacent literals are one primary expression (5.1.1.2,
// phase 6). Each literal is a quote leaf, its opening quote with the prefix if it has one, and a characters
// leaf: what stands between the quotes, up to the first byte 6.4.5 does not allow there, a bad escape or a
// line end. From that byte to the closing quote is an invalid leaf. A quote missing at a line end is an
// empty unterminated leaf, and one missing at the end of input an empty truncated leaf. A character
// constant is built the same way; an empty one holds a missing leaf.
//
// Precedence, the higher binding tighter: comma 1, assignment 2 (right), conditional 3 (right), || 4, && 5,
// | 6, ^ 7, & 8, equality 9, relational 10, shift 11, additive 12, multiplicative 13. A unary operand is
// read with a minimum of 14, above them all.
//
// The grammar takes more than the standard's: the left of an assignment may be any expression, where
// A.2.1 asks for a unary-expression.

#include <cstdint>

#include "parsetree/plugin.h"

namespace parsetree::plugins::c99 {

enum class Kind : std::uint16_t {
  identifier,
  constant,
  prefix_operator,
  postfix_operator,
  binary_operator,
  accessor,
  question,
  parenthesised,
  subscript,
  arguments,
  unary,
  postfix,
  index,
  call,
  member,
  binary,
  conditional,
  expression_statement,
  error,
  missing,
  missing_name,
  missing_colon,
  unclosed,
  stray,
  truncated,
  partial,
  colon,
  null_statement,
  string,
  character_constant,
  quote,
  characters,
  invalid,
  unterminated,
};

}  // namespace parsetree::plugins::c99

template <>
struct parsetree::KindNames<parsetree::plugins::c99::Kind> {
  static constexpr std::array<std::string_view, 34> names{
      "identifier", "constant",      "prefix_operator", "postfix_operator", "binary_operator", "accessor",
      "question",   "parenthesised", "subscript",       "arguments",        "unary",           "postfix",
      "index",      "call",          "member",          "binary",           "conditional",     "expression_statement",
      "error",      "missing",       "missing_name",    "missing_colon",    "unclosed",        "stray",
      "truncated",  "partial",       "colon",           "null_statement",   "string",          "character_constant",
      "quote",      "characters",    "invalid",         "unterminated"};
};

namespace parsetree::plugins::c99 {

namespace states {

inline constexpr SkipRule space = parsetree::skip(bytes(" \t\n\r\f\v"));
inline constexpr ByteSet digit = range('0', '9');
// 6.4.2.1, with every byte of 0x80 and above let in (the design, section 12).
inline constexpr ByteSet first = range('a', 'z') | range('A', 'Z') | bytes("_") | range(0x80, 0xff);
inline constexpr ByteSet word = first | digit;
inline constexpr ByteSet hex = digit | range('a', 'f') | range('A', 'F');
// 6.4.3, a universal character name.
inline constexpr auto universal = either(sequence("\\u", hex, hex, hex, hex), sequence("\\U", hex, hex, hex, hex, hex, hex, hex, hex));
inline constexpr auto name = sequence(either(first, universal), zero_or_more(either(word, universal)));
// 6.4.4.4, an escape sequence: simple, octal (its further digits are plain characters here), hexadecimal,
// or a universal character name.
inline constexpr auto escape = either(sequence("\\", bytes("'\"?\\abfnrtv01234567")), sequence("\\x", one_or_more(hex)), universal);
// 6.4.5, an s-char-sequence, which may be empty, and 6.4.4.4, a c-char-sequence, which may not.
inline constexpr auto string_characters = zero_or_more(either(~bytes("\"\\\n"), escape));
inline constexpr auto constant_characters = one_or_more(either(~bytes("'\\\n"), escape));
// What a literal cannot hold, up to its closing quote or the end of the line: a backslash takes the byte
// after it, unless that is the line end.
inline constexpr auto rest_of_string = one_or_more(either(~bytes("\"\\\n"), sequence("\\", optional(~bytes("\n")))));
inline constexpr auto rest_of_constant = one_or_more(either(~bytes("'\\\n"), sequence("\\", optional(~bytes("\n")))));
// 6.4.8, a preprocessing number: every constant that begins with a digit, or a point and a digit.
inline constexpr auto number = sequence(either(digit, sequence(".", digit)), zero_or_more(either(sequence(bytes("eEpP"), bytes("+-")), word, ".")));

struct Statement;
struct StatementEnd;
struct Stray;
struct Operand;
struct Prefixed;
struct ParenClose;
struct Name;
struct Constant;
struct Postfix;
struct SubscriptClose;
struct ArgumentFirst;
struct ArgumentNext;
struct Member;
struct Question;
struct Colon;
struct Conditional;
struct Binary;
struct Joined;
struct String;
struct StringClose;
struct StringBad;
struct StringNext;
struct Character;
struct CharacterClose;
struct CharacterBad;

// A.2.3, expression-statement, one after another; without its expression it is the null statement. The
// expression is read with the comma's precedence.
struct Statement : Match {
  static constexpr auto skip = space;
  static constexpr auto rule =
      match(on(";") >> leaf(Kind::null_statement) >> go<Statement>(), no_match >> set(frame(0), 1) >> call<Operand, StatementEnd>(), end >> stop());
};
struct StatementEnd : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on(";") >> wrap(Kind::expression_statement, 1) >> go<Statement>(), no_match >> go<Stray>(),
                                     end >> leaf(Kind::unclosed) >> wrap(Kind::expression_statement, 2) >> stop());
};
// What no expression could take, up to a semicolon or whitespace, joined to the expression before it.
struct Stray : Span {
  static constexpr auto rule =
      span(~bytes("; \t\n\r\f\v"), matched >> leaf(Kind::stray) >> wrap(Kind::error, 2) >> go<StatementEnd>(), no_match >> stop(), end >> stop());
};

// A.2.1, unary-expression and primary-expression: a prefix operator and its operand, a parenthesised
// expression, a string, a character constant, or a name or constant. Every path from here leaves exactly
// one node.
struct Operand : Match {
  static constexpr auto skip = space;
  static constexpr ByteSet boundary = word;
  static constexpr auto rule =
      match(on("(") >> open(Kind::parenthesised) >> set(frame(0), 1) >> call<Operand, ParenClose>(),
            on("++", "--", "&", "*", "+", "-", "~", "!", "sizeof") >> leaf(Kind::prefix_operator) >> set(frame(0), 14) >> call<Operand, Prefixed>(),
            on("\"", "L\"") >> open(Kind::string) >> leaf(Kind::quote) >> go<String>(),
            on("'", "L'") >> open(Kind::character_constant) >> leaf(Kind::quote) >> go<Character>(), no_match >> go<Name>(), end >> go<Name>());
};
struct Prefixed : Take {
  static constexpr auto rule = take(0u, done >> wrap(Kind::unary, 2) >> go<Question>(), end >> stop());
};
struct ParenClose : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on(")") >> close() >> go<Postfix>(), no_match >> leaf(Kind::unclosed) >> close() >> go<Postfix>(),
                                     end >> leaf(Kind::unclosed) >> close() >> go<Postfix>());
};
struct Name : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule =
      pattern(name, matched >> leaf(Kind::identifier) >> go<Postfix>(), no_match >> go<Constant>(), end >> leaf(Kind::truncated) >> go<Postfix>());
};
struct Constant : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(number, matched >> leaf(Kind::constant) >> go<Postfix>(), no_match >> leaf(Kind::missing) >> go<Postfix>(),
                                       end >> leaf(Kind::partial) >> go<Postfix>());
};

// 6.4.5, a string literal after its opening quote. The content may be empty, so the pattern always matches.
struct String : Pattern {
  static constexpr auto rule =
      pattern(string_characters, matched >> leaf(Kind::characters) >> go<StringClose>(), no_match >> go<StringClose>(), end >> go<StringClose>());
};
struct StringClose : Match {
  static constexpr auto rule = match(on("\"") >> go<StringNext>(), no_match >> go<StringBad>(), end >> leaf(Kind::truncated) >> go<StringNext>());
};
// At a line end there is nothing to take, and the literal ends there without its quote.
struct StringBad : Pattern {
  static constexpr auto rule =
      pattern(rest_of_string, matched >> leaf(Kind::invalid) >> go<StringClose>(), no_match >> leaf(Kind::unterminated) >> go<StringNext>(), end >> stop());
};
// 5.1.1.2, phase 6: the literals that follow belong to the same string.
struct StringNext : Match {
  static constexpr auto skip = space;
  static constexpr auto rule =
      match(on("\"", "L\"") >> leaf(Kind::quote) >> go<String>(), no_match >> close() >> go<Postfix>(), end >> close() >> go<Postfix>());
};
// 6.4.4.4, a character constant after its opening quote.
struct Character : Pattern {
  static constexpr auto rule = pattern(constant_characters, matched >> leaf(Kind::characters) >> go<CharacterClose>(),
                                       no_match >> leaf(Kind::missing) >> go<CharacterClose>(), end >> leaf(Kind::partial) >> go<CharacterClose>());
};
struct CharacterClose : Match {
  static constexpr auto rule =
      match(on("'") >> close() >> go<Postfix>(), no_match >> go<CharacterBad>(), end >> leaf(Kind::truncated) >> close() >> go<Postfix>());
};
struct CharacterBad : Pattern {
  static constexpr auto rule = pattern(rest_of_constant, matched >> leaf(Kind::invalid) >> go<CharacterClose>(),
                                       no_match >> leaf(Kind::unterminated) >> close() >> go<Postfix>(), end >> stop());
};

// A.2.1, postfix-expression: each suffix wraps what stands before it.
struct Postfix : Match {
  static constexpr auto skip = space;
  static constexpr auto rule =
      match(on("[") >> open(Kind::subscript) >> set(frame(0), 1) >> call<Operand, SubscriptClose>(), on("(") >> open(Kind::arguments) >> go<ArgumentFirst>(),
            on(".", "->") >> leaf(Kind::accessor) >> go<Member>(), on("++", "--") >> leaf(Kind::postfix_operator) >> wrap(Kind::postfix, 2) >> go<Postfix>(),
            no_match >> go<Question>(), end >> go<Question>());
};
struct SubscriptClose : Match {
  static constexpr auto skip = space;
  static constexpr auto rule =
      match(on("]") >> close() >> wrap(Kind::index, 2) >> go<Postfix>(), no_match >> leaf(Kind::unclosed) >> close() >> wrap(Kind::index, 2) >> go<Postfix>(),
            end >> leaf(Kind::unclosed) >> close() >> wrap(Kind::index, 2) >> go<Postfix>());
};
// The arguments are assignment-expressions: the comma separates them.
struct ArgumentFirst : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on(")") >> close() >> wrap(Kind::call, 2) >> go<Postfix>(), no_match >> set(frame(0), 2) >> call<Operand, ArgumentNext>(),
                                     end >> leaf(Kind::unclosed) >> close() >> wrap(Kind::call, 2) >> go<Postfix>());
};
struct ArgumentNext : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on(",") >> set(frame(0), 2) >> call<Operand, ArgumentNext>(), on(")") >> close() >> wrap(Kind::call, 2) >> go<Postfix>(),
                                     no_match >> leaf(Kind::unclosed) >> close() >> wrap(Kind::call, 2) >> go<Postfix>(),
                                     end >> leaf(Kind::unclosed) >> close() >> wrap(Kind::call, 2) >> go<Postfix>());
};
struct Member : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(name, matched >> leaf(Kind::identifier) >> wrap(Kind::member, 3) >> go<Postfix>(),
                                       no_match >> leaf(Kind::missing_name) >> wrap(Kind::member, 3) >> go<Postfix>(),
                                       end >> leaf(Kind::truncated) >> wrap(Kind::member, 3) >> go<Postfix>());
};

// A.2.1, conditional-expression: taken where the frame's minimum lets a conditional in. The middle is an
// expression; the last operand is a conditional-expression, so it is read with the conditional's precedence.
// The colon is a leaf, present or missing, so that the node always has five children.
struct Question : Infix {
  static constexpr auto skip = space;
  static constexpr auto rule =
      infix(frame(0), operators(right("?", 3)), taken >> leaf(Kind::question) >> set(frame(0), 1) >> call<Operand, Colon>(), no_match >> go<Binary>());
};
struct Colon : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on(":") >> leaf(Kind::colon) >> set(frame(0), 3) >> call<Operand, Conditional>(),
                                     no_match >> leaf(Kind::missing_colon) >> set(frame(0), 3) >> call<Operand, Conditional>(),
                                     end >> leaf(Kind::missing_colon) >> set(frame(0), 3) >> call<Operand, Conditional>());
};
struct Conditional : Take {
  static constexpr auto rule = take(0u, done >> wrap(Kind::conditional, 5) >> go<Question>(), end >> stop());
};

// A.2.1, from multiplicative-expression to expression: every binary operator, assignment and the comma
// among them, in one table so that the longest operator is always the one taken.
struct Binary : Infix {
  static constexpr auto skip = space;
  static constexpr auto rule =
      infix(frame(0),
            operators(left(",", 1), right("=", 2), right("*=", 2), right("/=", 2), right("%=", 2), right("+=", 2), right("-=", 2), right("<<=", 2),
                      right(">>=", 2), right("&=", 2), right("^=", 2), right("|=", 2), left("||", 4), left("&&", 5), left("|", 6), left("^", 7), left("&", 8),
                      left("==", 9), left("!=", 9), left("<", 10), left(">", 10), left("<=", 10), left(">=", 10), left("<<", 11), left(">>", 11), left("+", 12),
                      left("-", 12), left("*", 13), left("/", 13), left("%", 13)),
            taken >> leaf(Kind::binary_operator) >> precedence(frame(0)) >> call<Operand, Joined>(), no_match >> ret());
};
struct Joined : Take {
  static constexpr auto rule = take(0u, done >> wrap(Kind::binary, 3) >> go<Question>(), end >> stop());
};

}  // namespace states

inline constexpr auto grammar =
    parsetree::grammar<Kind, states::Statement, states::StatementEnd, states::Stray, states::Operand, states::Prefixed, states::ParenClose, states::Name,
                       states::Constant, states::Postfix, states::SubscriptClose, states::ArgumentFirst, states::ArgumentNext, states::Member, states::Question,
                       states::Colon, states::Conditional, states::Binary, states::Joined, states::String, states::StringClose, states::StringBad,
                       states::StringNext, states::Character, states::CharacterClose, states::CharacterBad>();

}  // namespace parsetree::plugins::c99
