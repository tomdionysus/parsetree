//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

#pragma once

// C99 (ISO/IEC 9899:1999), preprocessed source, as a parsetree grammar. This is the hard slice, in progress:
// so far a translation unit of declarations and function definitions (Annex A.2.2 and A.2.4), struct,
// union and enum specifiers among them, compound statements of declarations and expression statements,
// and expressions (A.2.1) without casts, sizeof of a type name and compound literals. Nothing here is
// complete C.
//
// A declaration holds its specifiers as leaves (a typedef name as a node round its identifier), then its
// declarators with comma leaves between. A declarator nests as an expression does: a pointer holds its
// star, its qualifiers and what it points at; an array_declarator and a function_declarator hold what
// stands before the bracket, then the bounds or the parameters; a group holds its opening bracket and the
// declarator inside. An abstract declarator is the same without the name, and an empty one is absent. An
// initialised declarator is an init_declarator of the declarator, the equals sign and the initialiser. A
// braced initialiser is an initializer_list holding its elements with comma leaves between, a trailing
// comma included, and an empty one is an error node round it. A designation stands before the element
// it designates and holds its designators, each a subscript or an accessor leaf and a name, and the
// equals sign. A function definition has the children of a declaration, then the compound statement.
//
// A struct or union specifier holds its keyword, its tag and its members, a node of member declarations;
// a bit-field is a node of the declarator, if it has one, the colon and the width. An enum specifier holds
// its keyword, its tag and its enumerators, a node of enumeration constants with comma leaves between; a
// constant given a value is an enumerator of the name, the equals sign and the value. A specifier without
// a tag lacks a body only in error, with a missing_name leaf, and an empty member or enumerator list is an
// error node round it.
//
// Names are kept in symbol table 0: tag 1 a typedef name, tag 2 any other, enumeration constants among
// them (6.2.3). Tags and members have name spaces of their own and are not kept. A name is looked up where
// the grammar cannot tell a typedef name from another identifier: at the start of an external declaration, a
// block item and a parameter, among specifiers while no type specifier has been seen (6.7.2p2 then makes
// it the declarator), and after the bracket that may open a parameter list or a group (6.7.5.3p11).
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
// Where the grammar differs from the standard's:
// - The left of an assignment may be any expression, where A.2.1 asks for a unary-expression.
// - A name is in scope from its identifier, not from the end of its declarator (6.2.1p7).
// - A declarator may lack its name wherever a declarator stands, not only in a parameter.
// - A keyword is taken as a name where only a name can stand (6.4.1p2).
// - A name declared under typedef with no type specifier before it is not entered as a typedef name.
// - An external declaration that begins with an identifier that is no typedef name is read as a
//   declaration without specifiers, inside an error node.
// - A function body is taken after any outermost declarator whose parameter list follows its bare name,
//   also after an earlier declarator and a comma.
// - In an array declarator, [*] is read as a unary operator without its operand.
// - A member declaration may hold any declaration specifier; under typedef its names are declared.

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
  declaration,
  function_definition,
  compound_statement,
  storage_class,
  typedef_keyword,
  type_specifier,
  type_qualifier,
  function_specifier,
  typedef_name,
  pointer,
  star,
  array_declarator,
  bounds,
  function_declarator,
  parameters,
  parameter,
  open_paren,
  group,
  ellipsis,
  comma,
  equals,
  init_declarator,
  initializer_list,
  designation,
  struct_specifier,
  struct_keyword,
  members,
  bit_field,
  enum_specifier,
  enum_keyword,
  enumerators,
  enumerator,
};

}  // namespace parsetree::plugins::c99

template <>
struct parsetree::KindNames<parsetree::plugins::c99::Kind> {
  static constexpr std::array<std::string_view, 66> names{"identifier",
                                                          "constant",
                                                          "prefix_operator",
                                                          "postfix_operator",
                                                          "binary_operator",
                                                          "accessor",
                                                          "question",
                                                          "parenthesised",
                                                          "subscript",
                                                          "arguments",
                                                          "unary",
                                                          "postfix",
                                                          "index",
                                                          "call",
                                                          "member",
                                                          "binary",
                                                          "conditional",
                                                          "expression_statement",
                                                          "error",
                                                          "missing",
                                                          "missing_name",
                                                          "missing_colon",
                                                          "unclosed",
                                                          "stray",
                                                          "truncated",
                                                          "partial",
                                                          "colon",
                                                          "null_statement",
                                                          "string",
                                                          "character_constant",
                                                          "quote",
                                                          "characters",
                                                          "invalid",
                                                          "unterminated",
                                                          "declaration",
                                                          "function_definition",
                                                          "compound_statement",
                                                          "storage_class",
                                                          "typedef_keyword",
                                                          "type_specifier",
                                                          "type_qualifier",
                                                          "function_specifier",
                                                          "typedef_name",
                                                          "pointer",
                                                          "star",
                                                          "array_declarator",
                                                          "bounds",
                                                          "function_declarator",
                                                          "parameters",
                                                          "parameter",
                                                          "open_paren",
                                                          "group",
                                                          "ellipsis",
                                                          "comma",
                                                          "equals",
                                                          "init_declarator",
                                                          "initializer_list",
                                                          "designation",
                                                          "struct_specifier",
                                                          "struct_keyword",
                                                          "members",
                                                          "bit_field",
                                                          "enum_specifier",
                                                          "enum_keyword",
                                                          "enumerators",
                                                          "enumerator"};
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

struct External;
struct ExternalName;
struct ExternalIs;
struct Unspecified;
struct ExternalBad;
struct ExternalStray;
struct Specifiers;
struct SpecifiersWhich;
struct MaybeType;
struct IsType;
struct DeclaratorName;
struct AfterDeclarator;
struct DeclaratorDone;
struct Deferred;
struct Body;
struct Defined;
struct DeclarationEnd;
struct DeclarationStray;
struct NextDeclarator;
struct Initialised;
struct Initialiser;
struct ListStart;
struct ListItem;
struct ListNext;
struct ListStray;
struct Designators;
struct DesignatorClose;
struct DesignatorName;
struct Element;
struct DeclaratorWhich;
struct FieldName;
struct PointerWhich;
struct FieldPointerName;
struct GroupNameWhich;
struct FieldGroupName;
struct EndWhich;
struct StructTag;
struct StructBody;
struct StructOpen;
struct StructDone;
struct MembersFirst;
struct Members;
struct MemberType;
struct MemberTypeIs;
struct MemberBad;
struct MemberStray;
struct MemberEnd;
struct MemberEndStray;
struct BitFieldWhich;
struct EnumTag;
struct EnumBody;
struct EnumOpen;
struct EnumFirst;
struct EnumItem;
struct EnumeratorName;
struct EnumeratorValue;
struct Enumerated;
struct EnumNext;
struct EnumStray;
struct PointerTail;
struct PointerName;
struct PointerEnd;
struct GroupStart;
struct GroupWhich;
struct GroupName;
struct GroupMaybeType;
struct GroupIsType;
struct GroupClose;
struct Suffix;
struct ArrayStart;
struct ArrayClose;
struct ListKind;
struct ListTop;
struct ParameterFirst;
struct ParameterAfterComma;
struct ParameterName;
struct ParameterIs;
struct ParameterNext;
struct ParameterSeparator;
struct ListEnd;
struct Block;
struct Item;
struct ItemParen;
struct ItemPrefixed;
struct ItemName;
struct ItemIs;
struct ItemConstant;
struct ItemStray;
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

// The registers. In the frame, beside the minimum precedence in frame(0): the children of the pointer
// being read; 1 while a declarator has nothing before its suffix and 2 once it has, which is the count
// its suffix wraps; the children of the declaration or parameter being read; the children of the
// parameter list being read; whether a type specifier has been seen; the tag a declared name gets, 1
// under typedef and 2 otherwise; 0 in a declaration and 2 in a parameter, where a declarator may be
// abstract; whether the parameter list being read leaves its scope at its closing bracket; and 1 in an
// external declaration outside every parameter list and body; the children of the designation being
// read; and whether the member being read has a declarator. A member's tag is 0: it is not declared.
inline constexpr Reg in_pointer = frame(2);
inline constexpr Reg core = frame(3);
inline constexpr Reg children = frame(4);
inline constexpr Reg listed = frame(5);
inline constexpr Reg typed = frame(6);
inline constexpr Reg tag = frame(7);
inline constexpr Reg abstract = frame(8);
inline constexpr Reg pops = frame(9);
inline constexpr Reg outermost = frame(10);
inline constexpr Reg designators = frame(11);
inline constexpr Reg named = frame(12);
// Global: what the last lookup found; whether the declarator so far is a bare name; and whether a
// parameter list's scope was left open for a function body that may follow.
inline constexpr Reg found = reg(0);
inline constexpr Reg bare = reg(1);
inline constexpr Reg deferred = reg(2);
inline constexpr Table symbols = table(0);

// 6.7.1, 6.7.2, 6.7.3 and 6.7.4: the keywords among the declaration specifiers.
inline constexpr auto storage_keys = on("extern", "static", "auto", "register");
inline constexpr auto typedef_keys = on("typedef");
inline constexpr auto type_keys = on("void", "char", "short", "int", "long", "float", "double", "signed", "unsigned", "_Bool", "_Complex", "_Imaginary");
inline constexpr auto qualifier_keys = on("const", "restrict", "volatile");
inline constexpr auto function_keys = on("inline");
// 6.7.2.1 and 6.7.2.2: the keywords that begin a struct, union or enum specifier.
inline constexpr auto struct_keys = on("struct", "union");
inline constexpr auto enum_keys = on("enum");

// What the first specifier of a declaration or parameter sets: the children so far, whether a type
// specifier was seen, the tag its names get, whether its declarators may be abstract, and whether it is
// outermost.
template <class A>
constexpr auto declaring(const A& arm, std::uint64_t count, std::uint64_t type, std::uint64_t name_tag, std::uint64_t may_be_abstract, std::uint64_t outer) {
  return arm >> set(children, count) >> set(typed, type) >> set(tag, name_tag) >> set(abstract, may_be_abstract) >> set(outermost, outer);
}

// A.2.4, translation-unit: external declarations, one after another. Each is read by a call that returns
// at its semicolon or after its function body.
struct External : Match {
  static constexpr auto skip = space;
  static constexpr ByteSet boundary = word;
  static constexpr auto rule =
      match(declaring(storage_keys >> leaf(Kind::storage_class), 1, 0, 2, 0, 1) >> call<Specifiers, External>(),
            declaring(typedef_keys >> leaf(Kind::typedef_keyword), 1, 0, 1, 0, 1) >> call<Specifiers, External>(),
            declaring(type_keys >> leaf(Kind::type_specifier), 1, 1, 2, 0, 1) >> call<Specifiers, External>(),
            declaring(qualifier_keys >> leaf(Kind::type_qualifier), 1, 0, 2, 0, 1) >> call<Specifiers, External>(),
            declaring(function_keys >> leaf(Kind::function_specifier), 1, 0, 2, 0, 1) >> call<Specifiers, External>(),
            declaring(struct_keys >> open(Kind::struct_specifier) >> leaf(Kind::struct_keyword), 1, 1, 2, 0, 1) >> call<StructTag, External>(),
            declaring(enum_keys >> open(Kind::enum_specifier) >> leaf(Kind::enum_keyword), 1, 1, 2, 0, 1) >> call<EnumTag, External>(),
            no_match >> go<ExternalName>(), end >> stop());
};
struct ExternalName : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(name, matched >> leaf(Kind::identifier) >> lookup(symbols, found) >> go<ExternalIs>(), no_match >> go<ExternalStray>(),
                                       end >> leaf(Kind::truncated) >> stop());
};
// A typedef name begins a declaration. Any other name is taken for a declarator without specifiers, and
// what is read from it is an error node.
struct ExternalIs : Compare {
  static constexpr auto rule =
      compare(found, 1u, less >> set(children, 0) >> set(typed, 0) >> set(tag, 2) >> set(abstract, 0) >> set(outermost, 1) >> call<Unspecified, ExternalBad>(),
              declaring(equal >> wrap(Kind::typedef_name, 1), 1, 1, 2, 0, 1) >> call<Specifiers, External>(),
              greater >> set(children, 0) >> set(typed, 0) >> set(tag, 2) >> set(abstract, 0) >> set(outermost, 1) >> call<Unspecified, ExternalBad>());
};
struct Unspecified : Take {
  static constexpr auto rule = take(0u, done >> set(bare, 1) >> set(core, 2) >> call<Suffix, AfterDeclarator>(), end >> stop());
};
struct ExternalBad : Take {
  static constexpr auto rule = take(0u, done >> wrap(Kind::error, 1) >> go<External>(), end >> stop());
};
// What begins no external declaration, up to whitespace.
struct ExternalStray : Span {
  static constexpr auto rule = span(~bytes(" \t\n\r\f\v"), matched >> leaf(Kind::stray) >> go<External>(), no_match >> stop(), end >> stop());
};

// 6.7, declaration-specifiers after the first, then the first declarator. While no type specifier has
// been seen an identifier is looked up; once one has, it is the declarator (6.7.2p2).
struct Specifiers : Match {
  static constexpr auto skip = space;
  static constexpr ByteSet boundary = word;
  static constexpr auto rule = match(
      storage_keys >> leaf(Kind::storage_class) >> add(children, 1) >> go<Specifiers>(),
      typedef_keys >> leaf(Kind::typedef_keyword) >> add(children, 1) >> set(tag, 1) >> go<Specifiers>(),
      type_keys >> leaf(Kind::type_specifier) >> add(children, 1) >> set(typed, 1) >> go<Specifiers>(),
      qualifier_keys >> leaf(Kind::type_qualifier) >> add(children, 1) >> go<Specifiers>(),
      function_keys >> leaf(Kind::function_specifier) >> add(children, 1) >> go<Specifiers>(),
      struct_keys >> open(Kind::struct_specifier) >> leaf(Kind::struct_keyword) >> add(children, 1) >> set(typed, 1) >> go<StructTag>(),
      enum_keys >> open(Kind::enum_specifier) >> leaf(Kind::enum_keyword) >> add(children, 1) >> set(typed, 1) >> go<EnumTag>(),
      on("*") >> leaf(Kind::star) >> set(in_pointer, 1) >> call<PointerTail, AfterDeclarator>(),
      on("(") >> leaf(Kind::open_paren) >> set(core, 1) >> set(listed, 1) >> set(pops, 1) >> call<GroupStart, AfterDeclarator>(),
      on("[") >> open(Kind::bounds) >> set(core, 1) >> call<ArrayStart, AfterDeclarator>(), no_match >> go<SpecifiersWhich>(), end >> go<SpecifiersWhich>());
};
struct SpecifiersWhich : Compare {
  static constexpr auto rule = compare(typed, 0u, less >> go<MaybeType>(), equal >> go<MaybeType>(), greater >> go<DeclaratorWhich>());
};
struct MaybeType : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(name, matched >> leaf(Kind::identifier) >> lookup(symbols, found) >> go<IsType>(), no_match >> go<DeclaratorDone>(),
                                       end >> leaf(Kind::truncated) >> add(children, 1) >> go<DeclaratorDone>());
};
struct IsType : Compare {
  static constexpr auto rule = compare(found, 1u, less >> set(bare, 1) >> set(core, 2) >> call<Suffix, AfterDeclarator>(),
                                       equal >> wrap(Kind::typedef_name, 1) >> add(children, 1) >> set(typed, 1) >> go<Specifiers>(),
                                       greater >> set(bare, 1) >> set(core, 2) >> call<Suffix, AfterDeclarator>());
};
// 6.7.5, a declarator that begins with its name. The name is declared here, with the declaration's tag.
struct DeclaratorName : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule =
      pattern(name, matched >> leaf(Kind::identifier) >> declare(symbols, tag) >> set(bare, 1) >> set(core, 2) >> call<Suffix, AfterDeclarator>(),
              no_match >> go<DeclaratorDone>(), end >> leaf(Kind::truncated) >> add(children, 1) >> go<DeclaratorDone>());
};
// A member's name is not declared (6.2.3): where a declarator's name is read, a member's is read by a
// twin state without the declaration.
struct DeclaratorWhich : Compare {
  static constexpr auto rule = compare(tag, 1u, less >> go<FieldName>(), equal >> go<DeclaratorName>(), greater >> go<DeclaratorName>());
};
struct FieldName : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(name, matched >> leaf(Kind::identifier) >> set(bare, 1) >> set(core, 2) >> call<Suffix, AfterDeclarator>(),
                                       no_match >> go<DeclaratorDone>(), end >> leaf(Kind::truncated) >> add(children, 1) >> go<DeclaratorDone>());
};
struct PointerWhich : Compare {
  static constexpr auto rule = compare(tag, 1u, less >> go<FieldPointerName>(), equal >> go<PointerName>(), greater >> go<PointerName>());
};
struct FieldPointerName : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(name, matched >> leaf(Kind::identifier) >> set(bare, 1) >> set(core, 2) >> call<Suffix, PointerEnd>(),
                                       no_match >> wrap(Kind::pointer, in_pointer) >> set(bare, 0) >> ret(),
                                       end >> leaf(Kind::truncated) >> add(in_pointer, 1) >> wrap(Kind::pointer, in_pointer) >> set(bare, 0) >> ret());
};
struct GroupNameWhich : Compare {
  static constexpr auto rule = compare(tag, 1u, less >> go<FieldGroupName>(), equal >> go<GroupName>(), greater >> go<GroupName>());
};
struct FieldGroupName : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(name, matched >> leaf(Kind::identifier) >> set(bare, 1) >> set(core, 2) >> call<Suffix, GroupClose>(),
                                       no_match >> leaf(Kind::missing_name) >> go<GroupClose>(), end >> leaf(Kind::truncated) >> go<GroupClose>());
};
// After a declarator a member's declaration goes on as 6.7.2.1 has it, and any other as 6.7 has it. The
// tag is asked first, since a struct may stand in a parameter list whose scope was left open.
struct EndWhich : Compare {
  static constexpr auto rule = compare(tag, 1u, less >> go<MemberEnd>(), equal >> go<Deferred>(), greater >> go<Deferred>());
};

// 6.7.2.1, struct-or-union-specifier after its keyword: a tag, members, or both. The specifier's states
// run in the frame of the declaration it stands in, and go back to that declaration's specifiers.
struct StructTag : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(name, matched >> leaf(Kind::identifier) >> go<StructBody>(), no_match >> go<StructOpen>(),
                                       end >> leaf(Kind::truncated) >> close() >> go<Specifiers>());
};
struct StructBody : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on("{") >> open(Kind::members) >> set(named, 0) >> call<MembersFirst, StructDone>(),
                                     no_match >> close() >> go<Specifiers>(), end >> close() >> go<Specifiers>());
};
// Without a tag the members are required.
struct StructOpen : Match {
  static constexpr auto skip = space;
  static constexpr auto rule =
      match(on("{") >> open(Kind::members) >> set(named, 0) >> call<MembersFirst, StructDone>(),
            no_match >> leaf(Kind::missing_name) >> close() >> go<Specifiers>(), end >> leaf(Kind::missing_name) >> close() >> go<Specifiers>());
};
struct StructDone : Take {
  static constexpr auto rule = take(0u, done >> close() >> go<Specifiers>(), end >> stop());
};
// 6.7.2.1: a struct-declaration-list holds at least one member declaration, and an empty one is an error
// node round it.
struct MembersFirst : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on("}") >> close() >> wrap(Kind::error, 1) >> ret(), no_match >> go<Members>(), end >> go<Members>());
};
// 6.7.2.1, struct-declaration-list: member declarations up to the closing brace, each read by a call that
// leaves one node. A member's names get tag 0, and under typedef 1.
struct Members : Match {
  static constexpr auto skip = space;
  static constexpr ByteSet boundary = word;
  static constexpr auto rule =
      match(on("}") >> close() >> ret(), declaring(storage_keys >> leaf(Kind::storage_class), 1, 0, 0, 0, 0) >> call<Specifiers, Members>(),
            declaring(typedef_keys >> leaf(Kind::typedef_keyword), 1, 0, 1, 0, 0) >> call<Specifiers, Members>(),
            declaring(type_keys >> leaf(Kind::type_specifier), 1, 1, 0, 0, 0) >> call<Specifiers, Members>(),
            declaring(qualifier_keys >> leaf(Kind::type_qualifier), 1, 0, 0, 0, 0) >> call<Specifiers, Members>(),
            declaring(function_keys >> leaf(Kind::function_specifier), 1, 0, 0, 0, 0) >> call<Specifiers, Members>(),
            declaring(struct_keys >> open(Kind::struct_specifier) >> leaf(Kind::struct_keyword), 1, 1, 0, 0, 0) >> call<StructTag, Members>(),
            declaring(enum_keys >> open(Kind::enum_specifier) >> leaf(Kind::enum_keyword), 1, 1, 0, 0, 0) >> call<EnumTag, Members>(),
            no_match >> go<MemberType>(), end >> leaf(Kind::unclosed) >> close() >> ret());
};
struct MemberType : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(name, matched >> leaf(Kind::identifier) >> lookup(symbols, found) >> go<MemberTypeIs>(), no_match >> go<MemberStray>(),
                                       end >> leaf(Kind::truncated) >> wrap(Kind::error, 1) >> leaf(Kind::unclosed) >> close() >> ret());
};
// A typedef name begins a member declaration. Any other name is taken for a declarator without
// specifiers, as at file scope, and what is read from it is an error node.
struct MemberTypeIs : Compare {
  static constexpr auto rule =
      compare(found, 1u, less >> set(children, 0) >> set(typed, 0) >> set(tag, 0) >> set(abstract, 0) >> set(outermost, 0) >> call<Unspecified, MemberBad>(),
              declaring(equal >> wrap(Kind::typedef_name, 1), 1, 1, 0, 0, 0) >> call<Specifiers, Members>(),
              greater >> set(children, 0) >> set(typed, 0) >> set(tag, 0) >> set(abstract, 0) >> set(outermost, 0) >> call<Unspecified, MemberBad>());
};
struct MemberBad : Take {
  static constexpr auto rule = take(0u, done >> wrap(Kind::error, 1) >> go<Members>(), end >> stop());
};
// What begins no member declaration, up to a closing brace or whitespace.
struct MemberStray : Span {
  static constexpr auto rule = span(~bytes("} \t\n\r\f\v"), matched >> leaf(Kind::stray) >> go<Members>(), no_match >> leaf(Kind::unclosed) >> close() >> ret(),
                                    end >> leaf(Kind::unclosed) >> close() >> ret());
};
// 6.7.2.1, what follows a member's declarator: the end of the declaration, another declarator, or the
// width of a bit-field, a constant-expression.
struct MemberEnd : Match {
  static constexpr auto skip = space;
  static constexpr auto rule =
      match(on(";") >> wrap(Kind::declaration, children) >> ret(), on(",") >> leaf(Kind::comma) >> add(children, 1) >> set(named, 0) >> go<NextDeclarator>(),
            on(":") >> leaf(Kind::colon) >> set(frame(0), 3) >> call<Operand, BitFieldWhich>(), no_match >> go<MemberEndStray>(), end >> go<MemberEndStray>());
};
// What no member declaration could take, up to a semicolon, a brace or whitespace. Before a brace or the
// end of input the declaration ends without its semicolon.
struct MemberEndStray : Span {
  static constexpr auto rule = span(~bytes(";{} \t\n\r\f\v"), matched >> leaf(Kind::stray) >> add(children, 1) >> go<MemberEnd>(),
                                    no_match >> leaf(Kind::unclosed) >> add(children, 1) >> wrap(Kind::declaration, children) >> ret(),
                                    end >> leaf(Kind::unclosed) >> add(children, 1) >> wrap(Kind::declaration, children) >> ret());
};
// A bit-field is one node of its declarator, if it has one, the colon and the width.
struct BitFieldWhich : Compare {
  static constexpr auto rule = compare(named, 1u, less >> wrap(Kind::bit_field, 2) >> add(children, 1) >> go<MemberEnd>(),
                                       equal >> wrap(Kind::bit_field, 3) >> go<MemberEnd>(), greater >> wrap(Kind::bit_field, 3) >> go<MemberEnd>());
};

// 6.7.2.2, enum-specifier after its keyword: a tag, enumerators, or both.
struct EnumTag : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(name, matched >> leaf(Kind::identifier) >> go<EnumBody>(), no_match >> go<EnumOpen>(),
                                       end >> leaf(Kind::truncated) >> close() >> go<Specifiers>());
};
struct EnumBody : Match {
  static constexpr auto skip = space;
  static constexpr auto rule =
      match(on("{") >> open(Kind::enumerators) >> go<EnumFirst>(), no_match >> close() >> go<Specifiers>(), end >> close() >> go<Specifiers>());
};
struct EnumOpen : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on("{") >> open(Kind::enumerators) >> go<EnumFirst>(), no_match >> leaf(Kind::missing_name) >> close() >> go<Specifiers>(),
                                     end >> leaf(Kind::missing_name) >> close() >> go<Specifiers>());
};
// 6.7.2.2, enumerator-list: at least one enumerator, with commas between and one allowed after the last.
// An empty list is an error node round it.
struct EnumFirst : Match {
  static constexpr auto skip = space;
  static constexpr auto rule =
      match(on("}") >> close() >> wrap(Kind::error, 1) >> close() >> go<Specifiers>(), no_match >> go<EnumeratorName>(), end >> go<EnumeratorName>());
};
struct EnumItem : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on("}") >> close() >> close() >> go<Specifiers>(), no_match >> go<EnumeratorName>(), end >> go<EnumeratorName>());
};
// An enumeration constant is an ordinary identifier, in scope from its enumerator (6.2.1p7).
struct EnumeratorName : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(name, matched >> leaf(Kind::identifier) >> declare(symbols, std::uint64_t{2}) >> go<EnumeratorValue>(),
                                       no_match >> leaf(Kind::missing_name) >> go<EnumeratorValue>(), end >> leaf(Kind::truncated) >> go<EnumeratorValue>());
};
struct EnumeratorValue : Match {
  static constexpr auto skip = space;
  static constexpr auto rule =
      match(on("=") >> leaf(Kind::equals) >> set(frame(0), 3) >> call<Operand, Enumerated>(), no_match >> go<EnumNext>(), end >> go<EnumNext>());
};
struct Enumerated : Take {
  static constexpr auto rule = take(0u, done >> wrap(Kind::enumerator, 3) >> go<EnumNext>(), end >> stop());
};
struct EnumNext : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on(",") >> leaf(Kind::comma) >> go<EnumItem>(), on("}") >> close() >> close() >> go<Specifiers>(),
                                     no_match >> go<EnumStray>(), end >> go<EnumStray>());
};
// What no enumerator could take, up to a comma, a semicolon, a closing brace or whitespace, joined to the
// enumerator before it. Before a semicolon or the end of input the list ends without its brace.
struct EnumStray : Span {
  static constexpr auto rule =
      span(~bytes(",;} \t\n\r\f\v"), matched >> leaf(Kind::stray) >> wrap(Kind::error, 2) >> go<EnumNext>(),
           no_match >> leaf(Kind::unclosed) >> close() >> close() >> go<Specifiers>(), end >> leaf(Kind::unclosed) >> close() >> close() >> go<Specifiers>());
};

// Every declarator is read by a call and leaves one node, counted here.
struct AfterDeclarator : Take {
  static constexpr auto rule = take(0u, done >> add(children, 1) >> set(named, 1) >> go<DeclaratorDone>(), end >> stop());
};
// A parameter ends with its declarator, before the comma or bracket after it.
struct DeclaratorDone : Compare {
  static constexpr auto rule =
      compare(abstract, 1u, less >> go<EndWhich>(), equal >> wrap(Kind::parameter, children) >> ret(), greater >> wrap(Kind::parameter, children) >> ret());
};
// 6.9.1: where a parameter list's scope was left open, a body may follow, and the scope is the body's.
struct Deferred : Compare {
  static constexpr auto rule = compare(deferred, 1u, less >> go<DeclarationEnd>(), equal >> go<Body>(), greater >> go<Body>());
};
struct Body : Match {
  static constexpr auto skip = space;
  static constexpr auto rule =
      match(on("{") >> set(deferred, 0) >> open(Kind::compound_statement) >> set(outermost, 0) >> call<Block, Defined>(),
            no_match >> scope_pop(symbols) >> set(deferred, 0) >> go<DeclarationEnd>(), end >> scope_pop(symbols) >> set(deferred, 0) >> go<DeclarationEnd>());
};
struct Defined : Take {
  static constexpr auto rule = take(0u, done >> add(children, 1) >> wrap(Kind::function_definition, children) >> ret(), end >> stop());
};
// 6.7, what follows a declarator: the end of the declaration, another declarator, or an initialiser.
struct DeclarationEnd : Match {
  static constexpr auto skip = space;
  static constexpr auto rule =
      match(on(";") >> wrap(Kind::declaration, children) >> ret(), on(",") >> leaf(Kind::comma) >> add(children, 1) >> go<NextDeclarator>(),
            on("=") >> leaf(Kind::equals) >> go<Initialiser>(), no_match >> go<DeclarationStray>(), end >> go<DeclarationStray>());
};
// What no declaration could take, up to a semicolon, a brace or whitespace. Before a brace or the end of
// input the declaration ends without its semicolon.
struct DeclarationStray : Span {
  static constexpr auto rule = span(~bytes(";{} \t\n\r\f\v"), matched >> leaf(Kind::stray) >> add(children, 1) >> go<DeclarationEnd>(),
                                    no_match >> leaf(Kind::unclosed) >> add(children, 1) >> wrap(Kind::declaration, children) >> ret(),
                                    end >> leaf(Kind::unclosed) >> add(children, 1) >> wrap(Kind::declaration, children) >> ret());
};
// After a comma a name is always the declarator's.
struct NextDeclarator : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on("*") >> leaf(Kind::star) >> set(in_pointer, 1) >> call<PointerTail, AfterDeclarator>(),
                                     on("(") >> leaf(Kind::open_paren) >> set(core, 1) >> set(listed, 1) >> set(pops, 1) >> call<GroupStart, AfterDeclarator>(),
                                     no_match >> go<DeclaratorWhich>(), end >> go<DeclaratorWhich>());
};
struct Initialised : Take {
  static constexpr auto rule = take(0u, done >> wrap(Kind::init_declarator, 3) >> go<DeclarationEnd>(), end >> stop());
};

// 6.7.8, initializer: an assignment-expression, or a braced list read by a call that leaves one node.
struct Initialiser : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on("{") >> open(Kind::initializer_list) >> set(designators, 0) >> call<ListStart, Initialised>(),
                                     no_match >> set(frame(0), 2) >> call<Operand, Initialised>(), end >> set(frame(0), 2) >> call<Operand, Initialised>());
};
// 6.7.8, initializer-list, at its start and after each comma: a designation, an initialiser, or the
// closing brace, which at the start leaves an empty list, an error. A point before a digit begins a
// constant, not a designator.
struct ListStart : Match {
  static constexpr auto skip = space;
  static constexpr ByteSet boundary = bytes(".") | digit;
  static constexpr auto rule =
      match(on("}") >> close() >> wrap(Kind::error, 1) >> ret(), on("{") >> open(Kind::initializer_list) >> set(designators, 0) >> call<ListStart, ListNext>(),
            on("[") >> open(Kind::subscript) >> set(frame(0), 3) >> call<Operand, DesignatorClose>(),
            on(".") >> leaf(Kind::accessor) >> add(designators, 1) >> go<DesignatorName>(), no_match >> set(frame(0), 2) >> call<Operand, ListNext>(),
            end >> leaf(Kind::unclosed) >> close() >> ret());
};
struct ListItem : Match {
  static constexpr auto skip = space;
  static constexpr ByteSet boundary = bytes(".") | digit;
  static constexpr auto rule = match(on("}") >> close() >> ret(), on("{") >> open(Kind::initializer_list) >> set(designators, 0) >> call<ListStart, ListNext>(),
                                     on("[") >> open(Kind::subscript) >> set(frame(0), 3) >> call<Operand, DesignatorClose>(),
                                     on(".") >> leaf(Kind::accessor) >> add(designators, 1) >> go<DesignatorName>(),
                                     no_match >> set(frame(0), 2) >> call<Operand, ListNext>(), end >> leaf(Kind::unclosed) >> close() >> ret());
};
struct ListNext : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on(",") >> leaf(Kind::comma) >> set(designators, 0) >> go<ListItem>(), on("}") >> close() >> ret(),
                                     no_match >> go<ListStray>(), end >> go<ListStray>());
};
// What no element could take, up to a comma, a semicolon, a closing brace or whitespace, joined to the
// element before it. Before a semicolon or the end of input the list ends without its brace.
struct ListStray : Span {
  static constexpr auto rule = span(~bytes(",;} \t\n\r\f\v"), matched >> leaf(Kind::stray) >> wrap(Kind::error, 2) >> go<ListNext>(),
                                    no_match >> leaf(Kind::unclosed) >> close() >> ret(), end >> leaf(Kind::unclosed) >> close() >> ret());
};
// 6.7.8, designation: designators, then the equals sign, with the element after it.
struct Designators : Match {
  static constexpr auto skip = space;
  static constexpr ByteSet boundary = bytes(".") | digit;
  static constexpr auto rule = match(on("[") >> open(Kind::subscript) >> set(frame(0), 3) >> call<Operand, DesignatorClose>(),
                                     on(".") >> leaf(Kind::accessor) >> add(designators, 1) >> go<DesignatorName>(),
                                     on("=") >> leaf(Kind::equals) >> add(designators, 1) >> wrap(Kind::designation, designators) >> go<Element>(),
                                     no_match >> leaf(Kind::missing) >> add(designators, 1) >> wrap(Kind::designation, designators) >> go<Element>(),
                                     end >> leaf(Kind::missing) >> add(designators, 1) >> wrap(Kind::designation, designators) >> go<Element>());
};
// A subscript designator's constant-expression is a conditional-expression.
struct DesignatorClose : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on("]") >> close() >> add(designators, 1) >> go<Designators>(),
                                     no_match >> leaf(Kind::unclosed) >> close() >> add(designators, 1) >> go<Designators>(),
                                     end >> leaf(Kind::unclosed) >> close() >> add(designators, 1) >> go<Designators>());
};
struct DesignatorName : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(name, matched >> leaf(Kind::identifier) >> add(designators, 1) >> go<Designators>(),
                                       no_match >> leaf(Kind::missing_name) >> add(designators, 1) >> go<Designators>(),
                                       end >> leaf(Kind::truncated) >> add(designators, 1) >> go<Designators>());
};
struct Element : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on("{") >> open(Kind::initializer_list) >> set(designators, 0) >> call<ListStart, ListNext>(),
                                     no_match >> set(frame(0), 2) >> call<Operand, ListNext>(), end >> set(frame(0), 2) >> call<Operand, ListNext>());
};

// 6.7.5.1, a pointer after its star: its qualifiers, then what it points at, which may be absent.
struct PointerTail : Match {
  static constexpr auto skip = space;
  static constexpr ByteSet boundary = word;
  static constexpr auto rule =
      match(qualifier_keys >> leaf(Kind::type_qualifier) >> add(in_pointer, 1) >> go<PointerTail>(),
            on("*") >> leaf(Kind::star) >> set(in_pointer, 1) >> call<PointerTail, PointerEnd>(),
            on("(") >> leaf(Kind::open_paren) >> set(core, 1) >> set(listed, 1) >> set(pops, 1) >> call<GroupStart, PointerEnd>(),
            on("[") >> open(Kind::bounds) >> set(core, 1) >> call<ArrayStart, PointerEnd>(), no_match >> go<PointerWhich>(), end >> go<PointerWhich>());
};
struct PointerName : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule =
      pattern(name, matched >> leaf(Kind::identifier) >> declare(symbols, tag) >> set(bare, 1) >> set(core, 2) >> call<Suffix, PointerEnd>(),
              no_match >> wrap(Kind::pointer, in_pointer) >> set(bare, 0) >> ret(),
              end >> leaf(Kind::truncated) >> add(in_pointer, 1) >> wrap(Kind::pointer, in_pointer) >> set(bare, 0) >> ret());
};
struct PointerEnd : Take {
  static constexpr auto rule = take(0u, done >> add(in_pointer, 1) >> wrap(Kind::pointer, in_pointer) >> set(bare, 0) >> ret(), end >> stop());
};

// After a bracket where a declarator may begin: a parameter list, if it closes at once or a declaration
// specifier follows, and otherwise a declarator in brackets. Where the declarator may be abstract a
// typedef name is a specifier (6.7.5.3p11); elsewhere a name is the declarator's.
struct GroupStart : Match {
  static constexpr auto skip = space;
  static constexpr ByteSet boundary = word;
  static constexpr auto rule = match(
      on(")") >> wrap(Kind::parameters, 1) >> wrap(Kind::function_declarator, 1) >> set(core, 2) >> set(bare, 0) >> go<Suffix>(),
      declaring(storage_keys >> leaf(Kind::storage_class) >> scope_push(symbols), 1, 0, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
      declaring(typedef_keys >> leaf(Kind::typedef_keyword) >> scope_push(symbols), 1, 0, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
      declaring(type_keys >> leaf(Kind::type_specifier) >> scope_push(symbols), 1, 1, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
      declaring(qualifier_keys >> leaf(Kind::type_qualifier) >> scope_push(symbols), 1, 0, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
      declaring(function_keys >> leaf(Kind::function_specifier) >> scope_push(symbols), 1, 0, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
      declaring(struct_keys >> open(Kind::struct_specifier) >> leaf(Kind::struct_keyword) >> scope_push(symbols), 1, 1, 2, 2, 0) >>
          call<StructTag, ParameterNext>(),
      declaring(enum_keys >> open(Kind::enum_specifier) >> leaf(Kind::enum_keyword) >> scope_push(symbols), 1, 1, 2, 2, 0) >> call<EnumTag, ParameterNext>(),
      on("*") >> leaf(Kind::star) >> set(in_pointer, 1) >> call<PointerTail, GroupClose>(),
      on("(") >> leaf(Kind::open_paren) >> set(core, 1) >> set(listed, 1) >> set(pops, 1) >> call<GroupStart, GroupClose>(),
      on("[") >> open(Kind::bounds) >> set(core, 1) >> call<ArrayStart, GroupClose>(), no_match >> go<GroupWhich>(), end >> go<GroupWhich>());
};
struct GroupWhich : Compare {
  static constexpr auto rule = compare(abstract, 0u, less >> go<GroupNameWhich>(), equal >> go<GroupNameWhich>(), greater >> go<GroupMaybeType>());
};
struct GroupName : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule =
      pattern(name, matched >> leaf(Kind::identifier) >> declare(symbols, tag) >> set(bare, 1) >> set(core, 2) >> call<Suffix, GroupClose>(),
              no_match >> leaf(Kind::missing_name) >> go<GroupClose>(), end >> leaf(Kind::truncated) >> go<GroupClose>());
};
struct GroupMaybeType : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(name, matched >> leaf(Kind::identifier) >> lookup(symbols, found) >> go<GroupIsType>(),
                                       no_match >> leaf(Kind::missing_name) >> go<GroupClose>(), end >> leaf(Kind::truncated) >> go<GroupClose>());
};
struct GroupIsType : Compare {
  static constexpr auto rule =
      compare(found, 1u, less >> set(bare, 1) >> set(core, 2) >> call<Suffix, GroupClose>(),
              declaring(equal >> wrap(Kind::typedef_name, 1) >> scope_push(symbols), 1, 1, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
              greater >> set(bare, 1) >> set(core, 2) >> call<Suffix, GroupClose>());
};
struct GroupClose : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on(")") >> wrap(Kind::group, 2) >> set(core, 2) >> go<Suffix>(),
                                     no_match >> leaf(Kind::unclosed) >> wrap(Kind::group, 3) >> set(core, 2) >> go<Suffix>(),
                                     end >> leaf(Kind::unclosed) >> wrap(Kind::group, 3) >> set(core, 2) >> go<Suffix>());
};

// 6.7.5.2 and 6.7.5.3, the suffixes of a direct declarator: each wraps what stands before it, if anything
// does. The end of a declarator returns to whoever called for it.
struct Suffix : Match {
  static constexpr auto skip = space;
  static constexpr auto rule =
      match(on("[") >> open(Kind::bounds) >> go<ArrayStart>(), on("(") >> leaf(Kind::open_paren) >> scope_push(symbols) >> set(listed, 1) >> go<ListKind>(),
            no_match >> ret(), end >> ret());
};
// 6.7.5.2: static and qualifiers, then an assignment-expression, all optional.
struct ArrayStart : Match {
  static constexpr auto skip = space;
  static constexpr ByteSet boundary = word;
  static constexpr auto rule =
      match(on("]") >> close() >> wrap(Kind::array_declarator, core) >> set(core, 2) >> set(bare, 0) >> go<Suffix>(),
            on("static") >> leaf(Kind::storage_class) >> go<ArrayStart>(), qualifier_keys >> leaf(Kind::type_qualifier) >> go<ArrayStart>(),
            no_match >> set(frame(0), 2) >> call<Operand, ArrayClose>(),
            end >> leaf(Kind::unclosed) >> close() >> wrap(Kind::array_declarator, core) >> set(core, 2) >> set(bare, 0) >> go<Suffix>());
};
struct ArrayClose : Match {
  static constexpr auto skip = space;
  static constexpr auto rule =
      match(on("]") >> close() >> wrap(Kind::array_declarator, core) >> set(core, 2) >> set(bare, 0) >> go<Suffix>(),
            no_match >> leaf(Kind::unclosed) >> close() >> wrap(Kind::array_declarator, core) >> set(core, 2) >> set(bare, 0) >> go<Suffix>(),
            end >> leaf(Kind::unclosed) >> close() >> wrap(Kind::array_declarator, core) >> set(core, 2) >> set(bare, 0) >> go<Suffix>());
};

// 6.7.5.3, a parameter list after its bracket, in a scope of its own (6.2.1p4). The list that follows the
// bare name of an outermost declarator may be a function definition's: its scope is left open.
struct ListKind : Compare {
  static constexpr auto rule =
      compare(bare, 1u, less >> set(pops, 1) >> go<ParameterFirst>(), equal >> go<ListTop>(), greater >> set(pops, 1) >> go<ParameterFirst>());
};
struct ListTop : Compare {
  static constexpr auto rule = compare(outermost, 1u, less >> set(pops, 1) >> go<ParameterFirst>(),
                                       equal >> set(pops, 0) >> set(deferred, 1) >> go<ParameterFirst>(), greater >> set(pops, 1) >> go<ParameterFirst>());
};
// A parameter is read by a call, as a declaration is. An identifier that is no typedef name stands for
// itself, as in an identifier-list.
struct ParameterFirst : Match {
  static constexpr auto skip = space;
  static constexpr ByteSet boundary = word;
  static constexpr auto rule =
      match(on(")") >> go<ListEnd>(), declaring(storage_keys >> leaf(Kind::storage_class), 1, 0, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
            declaring(typedef_keys >> leaf(Kind::typedef_keyword), 1, 0, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
            declaring(type_keys >> leaf(Kind::type_specifier), 1, 1, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
            declaring(qualifier_keys >> leaf(Kind::type_qualifier), 1, 0, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
            declaring(function_keys >> leaf(Kind::function_specifier), 1, 0, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
            declaring(struct_keys >> open(Kind::struct_specifier) >> leaf(Kind::struct_keyword), 1, 1, 2, 2, 0) >> call<StructTag, ParameterNext>(),
            declaring(enum_keys >> open(Kind::enum_specifier) >> leaf(Kind::enum_keyword), 1, 1, 2, 2, 0) >> call<EnumTag, ParameterNext>(),
            on("...") >> leaf(Kind::ellipsis) >> add(listed, 1) >> go<ParameterSeparator>(), no_match >> go<ParameterName>(), end >> go<ParameterName>());
};
struct ParameterAfterComma : Match {
  static constexpr auto skip = space;
  static constexpr ByteSet boundary = word;
  static constexpr auto rule =
      match(declaring(storage_keys >> leaf(Kind::storage_class), 1, 0, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
            declaring(typedef_keys >> leaf(Kind::typedef_keyword), 1, 0, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
            declaring(type_keys >> leaf(Kind::type_specifier), 1, 1, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
            declaring(qualifier_keys >> leaf(Kind::type_qualifier), 1, 0, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
            declaring(function_keys >> leaf(Kind::function_specifier), 1, 0, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
            declaring(struct_keys >> open(Kind::struct_specifier) >> leaf(Kind::struct_keyword), 1, 1, 2, 2, 0) >> call<StructTag, ParameterNext>(),
            declaring(enum_keys >> open(Kind::enum_specifier) >> leaf(Kind::enum_keyword), 1, 1, 2, 2, 0) >> call<EnumTag, ParameterNext>(),
            on("...") >> leaf(Kind::ellipsis) >> add(listed, 1) >> go<ParameterSeparator>(), no_match >> go<ParameterName>(), end >> go<ParameterName>());
};
struct ParameterName : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(name, matched >> leaf(Kind::identifier) >> lookup(symbols, found) >> go<ParameterIs>(),
                                       no_match >> leaf(Kind::missing) >> add(listed, 1) >> go<ParameterSeparator>(),
                                       end >> leaf(Kind::truncated) >> add(listed, 1) >> go<ParameterSeparator>());
};
struct ParameterIs : Compare {
  static constexpr auto rule = compare(found, 1u, less >> add(listed, 1) >> go<ParameterSeparator>(),
                                       declaring(equal >> wrap(Kind::typedef_name, 1), 1, 1, 2, 2, 0) >> call<Specifiers, ParameterNext>(),
                                       greater >> add(listed, 1) >> go<ParameterSeparator>());
};
struct ParameterNext : Take {
  static constexpr auto rule = take(0u, done >> add(listed, 1) >> go<ParameterSeparator>(), end >> stop());
};
struct ParameterSeparator : Match {
  static constexpr auto skip = space;
  static constexpr auto rule =
      match(on(",") >> go<ParameterAfterComma>(), on(")") >> go<ListEnd>(), no_match >> leaf(Kind::unclosed) >> add(listed, 1) >> go<ListEnd>(),
            end >> leaf(Kind::unclosed) >> add(listed, 1) >> go<ListEnd>());
};
struct ListEnd : Compare {
  static constexpr auto rule = compare(
      pops, 1u, less >> wrap(Kind::parameters, listed) >> wrap(Kind::function_declarator, core) >> set(core, 2) >> set(bare, 0) >> go<Suffix>(),
      equal >> scope_pop(symbols) >> wrap(Kind::parameters, listed) >> wrap(Kind::function_declarator, core) >> set(core, 2) >> set(bare, 0) >> go<Suffix>(),
      greater >> scope_pop(symbols) >> wrap(Kind::parameters, listed) >> wrap(Kind::function_declarator, core) >> set(core, 2) >> set(bare, 0) >> go<Suffix>());
};

// A.2.3, compound-statement after its brace: block items up to the closing brace, which leaves the
// block's scope. Each item is read by a call that leaves one node.
struct Block : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on("}") >> close() >> scope_pop(symbols) >> ret(), no_match >> call<Item, Block>(),
                                     end >> leaf(Kind::unclosed) >> close() >> scope_pop(symbols) >> ret());
};
// A.2.3, block-item: a declaration, a compound statement, or an expression-statement, which without its
// expression is the null statement. An identifier is looked up: a typedef name begins a declaration, and
// any other name an expression. The expression's first token is read here, so these arms are the
// operand's.
struct Item : Match {
  static constexpr auto skip = space;
  static constexpr ByteSet boundary = word;
  static constexpr auto rule =
      match(on("{") >> open(Kind::compound_statement) >> scope_push(symbols) >> go<Block>(), on(";") >> leaf(Kind::null_statement) >> ret(),
            declaring(storage_keys >> leaf(Kind::storage_class), 1, 0, 2, 0, 0) >> go<Specifiers>(),
            declaring(typedef_keys >> leaf(Kind::typedef_keyword), 1, 0, 1, 0, 0) >> go<Specifiers>(),
            declaring(type_keys >> leaf(Kind::type_specifier), 1, 1, 2, 0, 0) >> go<Specifiers>(),
            declaring(qualifier_keys >> leaf(Kind::type_qualifier), 1, 0, 2, 0, 0) >> go<Specifiers>(),
            declaring(function_keys >> leaf(Kind::function_specifier), 1, 0, 2, 0, 0) >> go<Specifiers>(),
            declaring(struct_keys >> open(Kind::struct_specifier) >> leaf(Kind::struct_keyword), 1, 1, 2, 0, 0) >> go<StructTag>(),
            declaring(enum_keys >> open(Kind::enum_specifier) >> leaf(Kind::enum_keyword), 1, 1, 2, 0, 0) >> go<EnumTag>(),
            on("(") >> open(Kind::parenthesised) >> set(frame(0), 1) >> call<Operand, ItemParen>(),
            on("++", "--", "&", "*", "+", "-", "~", "!", "sizeof") >> leaf(Kind::prefix_operator) >> set(frame(0), 14) >> call<Operand, ItemPrefixed>(),
            on("\"", "L\"") >> open(Kind::string) >> leaf(Kind::quote) >> set(frame(0), 1) >> call<String, StatementEnd>(),
            on("'", "L'") >> open(Kind::character_constant) >> leaf(Kind::quote) >> set(frame(0), 1) >> call<Character, StatementEnd>(),
            no_match >> go<ItemName>(), end >> go<ItemName>());
};
struct ItemParen : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on(")") >> close() >> set(frame(0), 1) >> call<Postfix, StatementEnd>(),
                                     no_match >> leaf(Kind::unclosed) >> close() >> set(frame(0), 1) >> call<Postfix, StatementEnd>(),
                                     end >> leaf(Kind::unclosed) >> close() >> set(frame(0), 1) >> call<Postfix, StatementEnd>());
};
struct ItemPrefixed : Take {
  static constexpr auto rule = take(0u, done >> wrap(Kind::unary, 2) >> set(frame(0), 1) >> call<Question, StatementEnd>(), end >> stop());
};
struct ItemName : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(name, matched >> leaf(Kind::identifier) >> lookup(symbols, found) >> go<ItemIs>(), no_match >> go<ItemConstant>(),
                                       end >> leaf(Kind::truncated) >> set(frame(0), 1) >> call<Postfix, StatementEnd>());
};
struct ItemConstant : Pattern {
  static constexpr auto skip = space;
  static constexpr auto rule = pattern(number, matched >> leaf(Kind::constant) >> set(frame(0), 1) >> call<Postfix, StatementEnd>(),
                                       no_match >> go<ItemStray>(), end >> leaf(Kind::partial) >> set(frame(0), 1) >> call<Postfix, StatementEnd>());
};
// What begins no block item, up to a semicolon, a closing brace or whitespace, in an error node. Every
// byte that stops it was taken before it, so it always takes one.
struct ItemStray : Span {
  static constexpr auto rule = span(~bytes(";} \t\n\r\f\v"), matched >> leaf(Kind::stray) >> wrap(Kind::error, 1) >> go<StatementEnd>(),
                                    no_match >> leaf(Kind::missing) >> wrap(Kind::expression_statement, 1) >> ret(),
                                    end >> leaf(Kind::missing) >> wrap(Kind::expression_statement, 1) >> ret());
};
struct ItemIs : Compare {
  static constexpr auto rule =
      compare(found, 1u, less >> set(frame(0), 1) >> call<Postfix, StatementEnd>(),
              declaring(equal >> wrap(Kind::typedef_name, 1), 1, 1, 2, 0, 0) >> go<Specifiers>(), greater >> set(frame(0), 1) >> call<Postfix, StatementEnd>());
};
// A.2.3, expression-statement, after its expression, which was read with the comma's precedence.
struct StatementEnd : Match {
  static constexpr auto skip = space;
  static constexpr auto rule = match(on(";") >> wrap(Kind::expression_statement, 1) >> ret(), no_match >> go<Stray>(), end >> go<Stray>());
};
// What no expression could take, up to a semicolon, a closing brace or whitespace, joined to the
// expression before it. Before a closing brace or the end of input the statement ends without its
// semicolon.
struct Stray : Span {
  static constexpr auto rule = span(~bytes(";} \t\n\r\f\v"), matched >> leaf(Kind::stray) >> wrap(Kind::error, 2) >> go<StatementEnd>(),
                                    no_match >> leaf(Kind::unclosed) >> wrap(Kind::expression_statement, 2) >> ret(),
                                    end >> leaf(Kind::unclosed) >> wrap(Kind::expression_statement, 2) >> ret());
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

inline constexpr auto grammar = parsetree::grammar<
    Kind, states::External, states::ExternalName, states::ExternalIs, states::Unspecified, states::ExternalBad, states::ExternalStray, states::Specifiers,
    states::SpecifiersWhich, states::MaybeType, states::IsType, states::DeclaratorName, states::AfterDeclarator, states::DeclaratorDone, states::Deferred,
    states::Body, states::Defined, states::DeclarationEnd, states::DeclarationStray, states::NextDeclarator, states::DeclaratorWhich, states::FieldName,
    states::PointerWhich, states::FieldPointerName, states::GroupNameWhich, states::FieldGroupName, states::EndWhich, states::StructTag, states::StructBody,
    states::StructOpen, states::StructDone, states::MembersFirst, states::Members, states::MemberType, states::MemberTypeIs, states::MemberBad,
    states::MemberStray, states::MemberEnd, states::MemberEndStray, states::BitFieldWhich, states::EnumTag, states::EnumBody, states::EnumOpen,
    states::EnumFirst, states::EnumItem, states::EnumeratorName, states::EnumeratorValue, states::Enumerated, states::EnumNext, states::EnumStray,
    states::Initialised, states::Initialiser, states::ListStart, states::ListItem, states::ListNext, states::ListStray, states::Designators,
    states::DesignatorClose, states::DesignatorName, states::Element, states::PointerTail, states::PointerName, states::PointerEnd, states::GroupStart,
    states::GroupWhich, states::GroupName, states::GroupMaybeType, states::GroupIsType, states::GroupClose, states::Suffix, states::ArrayStart,
    states::ArrayClose, states::ListKind, states::ListTop, states::ParameterFirst, states::ParameterAfterComma, states::ParameterName, states::ParameterIs,
    states::ParameterNext, states::ParameterSeparator, states::ListEnd, states::Block, states::Item, states::ItemParen, states::ItemPrefixed, states::ItemName,
    states::ItemIs, states::ItemConstant, states::ItemStray, states::StatementEnd, states::Stray, states::Operand, states::Prefixed, states::ParenClose,
    states::Name, states::Constant, states::Postfix, states::SubscriptClose, states::ArgumentFirst, states::ArgumentNext, states::Member, states::Question,
    states::Colon, states::Conditional, states::Binary, states::Joined, states::String, states::StringClose, states::StringBad, states::StringNext,
    states::Character, states::CharacterClose, states::CharacterBad>();

}  // namespace parsetree::plugins::c99
