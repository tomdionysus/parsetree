//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

#pragma once

// C99 (ISO/IEC 9899:1999), preprocessed source, as a parsetree grammar. This is the hard slice, in progress:
// so far expressions (Annex A.2.1) as expression statements, without casts, sizeof of a type name, string
// literals and compound literals, which need declarations. Nothing here is complete C.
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
};

}  // namespace parsetree::plugins::c99

template <>
struct parsetree::KindNames<parsetree::plugins::c99::Kind> {
  static constexpr std::array<std::string_view, 28> names{
      "identifier", "constant",      "prefix_operator", "postfix_operator", "binary_operator", "accessor",
      "question",   "parenthesised", "subscript",       "arguments",        "unary",           "postfix",
      "index",      "call",          "member",          "binary",           "conditional",     "expression_statement",
      "error",      "missing",       "missing_name",    "missing_colon",    "unclosed",        "stray",
      "truncated",  "partial",       "colon",           "null_statement"};
};

namespace parsetree::plugins::c99 {

namespace states {

inline constexpr SkipRule space = parsetree::skip(bytes(" \t\n\r\f\v"));
inline constexpr ByteSet digit = range('0', '9');
// 6.4.2.1, with every byte of 0x80 and above let in (the design, section 12).
inline constexpr ByteSet first = range('a', 'z') | range('A', 'Z') | bytes("_") | range(0x80, 0xff);
inline constexpr ByteSet word = first | digit;
inline constexpr auto name = sequence(first, zero_or_more(word));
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
// expression, or a name or constant. Every path from here leaves exactly one node.
struct Operand : Match {
  static constexpr auto skip = space;
  static constexpr ByteSet boundary = word;
  static constexpr auto rule =
      match(on("(") >> open(Kind::parenthesised) >> set(frame(0), 1) >> call<Operand, ParenClose>(),
            on("++", "--", "&", "*", "+", "-", "~", "!", "sizeof") >> leaf(Kind::prefix_operator) >> set(frame(0), 14) >> call<Operand, Prefixed>(),
            no_match >> go<Name>(), end >> go<Name>());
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
                       states::Colon, states::Conditional, states::Binary, states::Joined>();

}  // namespace parsetree::plugins::c99
