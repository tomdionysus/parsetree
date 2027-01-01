//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// The JSON plugin: the trees RFC 8259's grammar gives, the error nodes of the design, section 8, and the
// tiling invariant of section 6 over the JSON test data.

#include "parsetree/plugins/json.h"

#include <gtest/gtest.h>

#include <array>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

#include "parsetree/parsetree.h"

namespace {

using namespace parsetree;
namespace json = parsetree::plugins::json;

constexpr std::array<const char*, 17> names = {"obj", "arr",  "mem",  "key",    "str",   "num",      "true",   "false", "null",
                                               "err", "junk", "miss", "mcolon", "trunc", "unclosed", "unterm", "inval"};

void render(const Tree& tree, std::uint32_t n, std::string& out) {
  const Node& node = tree[n];
  if (tree.is_leaf(n)) {
    out += names[node.kind];
    out += "'";
    out += tree.text(n);
    out += "'";
    return;
  }
  out += "(";
  out += names[node.kind];
  for (std::uint32_t c = node.first_child; c != none; c = tree[c].next_sibling) {
    out += " ";
    render(tree, c, out);
  }
  out += ")";
}

// The top-level nodes, each rendered, space-separated.
std::string parse(std::string_view input) {
  Workspace ws;
  Tree tree;
  const Result res = parse_tree<json::grammar>(input, ws, tree);
  EXPECT_TRUE(res.completed());
  EXPECT_EQ(res.position, input.size());
  std::string out;
  for (std::uint32_t c = tree[0].first_child; c != none; c = tree[c].next_sibling) {
    if (!out.empty()) out += " ";
    render(tree, c, out);
  }
  return out;
}

TEST(Json, Scalars) {
  EXPECT_EQ(parse("true"), "true'true'");
  EXPECT_EQ(parse(" false "), "false'false'");
  EXPECT_EQ(parse("null"), "null'null'");
  EXPECT_EQ(parse("-12.5e+3"), "num'-12.5e+3'");
  EXPECT_EQ(parse("\"a\\\"b\""), "str'a\\\"b'");
  EXPECT_EQ(parse("\"\""), "str''");
}

// RFC 8259, section 6. What follows the longest number that a number cannot hold is left for the state
// after; a number cut off by the end of input, with no shorter number in it, is truncated.
TEST(Json, ANumberIsRfc8259s) {
  EXPECT_EQ(parse("0"), "num'0'");
  EXPECT_EQ(parse("-0.5E-7"), "num'-0.5E-7'");
  EXPECT_EQ(parse("10e+2"), "num'10e+2'");
  EXPECT_EQ(parse("01"), "num'0' junk'1'");
  EXPECT_EQ(parse("1.0e"), "num'1.0' junk'e'");
  EXPECT_EQ(parse("+1"), "err'+1'");
  EXPECT_EQ(parse(".5"), "err'.5'");
  EXPECT_EQ(parse("[1.]"), "(arr num'1' junk'.')");
  EXPECT_EQ(parse("-"), "trunc'-'");
  EXPECT_EQ(parse("[-"), "(arr trunc'-' unclosed'')");
}

// RFC 8259, section 7. A string holds its content up to the first byte the RFC does not allow there; from
// that byte to the closing quote is invalid, and a closing quote the end of input cut off is unterminated.
TEST(Json, AStringHoldsWhatRfc8259Allows) {
  EXPECT_EQ(parse("\"\\\"\\\\\\/\\b\\f\\n\\r\\t\""), "str'\\\"\\\\\\/\\b\\f\\n\\r\\t'");
  EXPECT_EQ(parse("\"\\u00e9\\uD834\\uDD1E\""), "str'\\u00e9\\uD834\\uDD1E'");
  EXPECT_EQ(parse("\"caf\xc3\xa9 \x7f\""), "str'caf\xc3\xa9 \x7f'");
  EXPECT_EQ(parse("\"a\\xb\""), "str'a' inval'\\xb'");
  EXPECT_EQ(parse("\"a\\u12\""), "str'a' inval'\\u12'");
  EXPECT_EQ(parse(std::string_view("\"a\tb\x01\\\"c\"", 9)), "str'a' inval'\tb\x01\\\"c'");
  EXPECT_EQ(parse(std::string_view("\"\0\"", 3)), std::string("str'' inval'\0'", 14));
  EXPECT_EQ(parse("[\"a\\x\"]"), "(arr str'a' inval'\\x')");
  EXPECT_EQ(parse("[\"a\",\\x]"), "(arr str'a' err'\\x')");
}

TEST(Json, AStringCutOffByTheEndOfInputIsUnterminated) {
  EXPECT_EQ(parse("\""), "str'' unterm''");
  EXPECT_EQ(parse("\"a\\"), "str'a' inval'\\' unterm''");
  EXPECT_EQ(parse("\"a\\u1"), "str'a' inval'\\u1' unterm''");
  EXPECT_EQ(parse("[\"a\\\""), "(arr str'a\\\"' unterm'' unclosed'')");
}

TEST(Json, AKeyHoldsWhatAStringHolds) {
  EXPECT_EQ(parse("{\"a\\n\":1}"), "(obj (mem key'a\\n' num'1'))");
  EXPECT_EQ(parse("{\"a\\q\":1}"), "(obj (mem key'a' inval'\\q' num'1'))");
  EXPECT_EQ(parse("{\"a\\q"), "(obj (mem key'a' inval'\\q' unterm'') unclosed'')");
}

TEST(Json, Arrays) {
  EXPECT_EQ(parse("[]"), "(arr)");
  EXPECT_EQ(parse("[ 1 , [true] ,\"x\"]"), "(arr num'1' (arr true'true') str'x')");
}

TEST(Json, Objects) {
  EXPECT_EQ(parse("{}"), "(obj)");
  EXPECT_EQ(parse("{\"a\": 1, \"b\" : {\"c\":null}}"), "(obj (mem key'a' num'1') (mem key'b' (obj (mem key'c' null'null'))))");
}

TEST(Json, AnInteriorNodeRunsFromItsFirstTokenToItsLast) {
  Workspace ws;
  Tree tree;
  const std::string_view input = " { \"a\" : [ 1 ] } ";
  parse_tree<json::grammar>(input, ws, tree);
  const std::uint32_t object = tree[0].first_child;
  EXPECT_EQ(tree.text(object), "{ \"a\" : [ 1 ] }");
  EXPECT_EQ(tree.text(tree[object].first_child), "\"a\" : [ 1 ]");
}

TEST(Json, AWordWithAKeyAsItsPrefixIsAnError) {
  EXPECT_EQ(parse("truex"), "err'truex'");
  EXPECT_EQ(parse("[nulls]"), "(arr err'nulls')");
}

TEST(Json, BytesAfterTheValueAreJunk) { EXPECT_EQ(parse("1 2 ]"), "num'1' junk'2' junk']'"); }

TEST(Json, AMissingValueIsAnEmptyMissingLeaf) {
  EXPECT_EQ(parse("[1,,2]"), "(arr num'1' miss'' num'2')");
  EXPECT_EQ(parse("{\"a\":}"), "(obj (mem key'a' miss''))");
}

TEST(Json, AMissingColonOrKeyIsAnEmptyMissingLeaf) {
  EXPECT_EQ(parse("{\"a\" 1}"), "(obj (mem key'a' mcolon'' num'1'))");
  EXPECT_EQ(parse("{:1}"), "(obj (err miss'' num'1'))");
}

TEST(Json, AMemberWithABadKeyIsAnErrorNode) { EXPECT_EQ(parse("{a:1}"), "(obj (err err'a' num'1'))"); }

TEST(Json, BytesBetweenElementsAreJunk) {
  EXPECT_EQ(parse("[1 2]"), "(arr num'1' junk'2')");
  EXPECT_EQ(parse("[1}]"), "(arr num'1' junk'}')");
  EXPECT_EQ(parse("{\"a\":1 ]}"), "(obj (mem key'a' num'1') junk']')");
}

TEST(Json, TheEndOfInputIsTruncated) {
  EXPECT_EQ(parse(""), "trunc''");
  EXPECT_EQ(parse("[1"), "(arr num'1' unclosed'')");
  EXPECT_EQ(parse("[1,"), "(arr num'1' trunc'' unclosed'')");
  EXPECT_EQ(parse("{\"a\""), "(obj (mem key'a') unclosed'')");
  EXPECT_EQ(parse("{\"a\":"), "(obj (mem key'a' trunc'') unclosed'')");
  EXPECT_EQ(parse("\"abc"), "str'abc' unterm''");
  EXPECT_EQ(parse("{\"ab"), "(obj (mem key'ab' unterm'') unclosed'')");
  EXPECT_EQ(parse("tru"), "err'tru'");
}

// The design, section 6: the events tile the input, in order, with every open closed.
struct TilingAudit {
  std::uint32_t at = 0;
  int depth = 0;
  bool ok = true;
  void open(std::uint16_t, std::uint32_t p) {
    ok = ok && p == at;
    ++depth;
  }
  void close(std::uint32_t p) {
    ok = ok && p == at && depth > 0;
    --depth;
  }
  void token(std::uint32_t b, std::uint32_t e) {
    ok = ok && b == at && e >= b;
    at = e;
  }
  void leaf(std::uint16_t, std::uint32_t b, std::uint32_t e) { token(b, e); }
  void literal(std::uint32_t b, std::uint32_t e) { token(b, e); }
  void trivia(std::uint32_t b, std::uint32_t e) { token(b, e); }
};

// The design, section 7: the tree and the source's trivia give the input back, byte for byte.
std::string round_trip(std::string_view input) {
  Workspace ws;
  Tree tree;
  parse_tree<json::grammar>(input, ws, tree);
  std::string out;
  EXPECT_TRUE(parsetree::write<json::grammar>(tree, ws, out)) << input;
  return out;
}

// The writer reads the tree's events and its leaves' text: literal tokens come from the grammar, so a
// tree built by hand over a source with no literals in it writes them.
TEST(JsonWriter, LiteralsComeFromTheGrammarNotTheSource) {
  Tree tree;
  const std::string_view source = "1x";
  TreeBuilder b(tree, source, 100);
  b.open(static_cast<std::uint16_t>(json::Kind::array), 0);
  b.leaf(static_cast<std::uint16_t>(json::Kind::number), 0, 1);
  b.leaf(static_cast<std::uint16_t>(json::Kind::string), 1, 2);
  b.close(2);
  b.finish(2);
  Workspace ws;
  std::string out;
  EXPECT_TRUE(parsetree::write<json::grammar>(tree, ws, out));
  EXPECT_EQ(out, "[1,\"x\"]");
}

TEST(JsonWriter, ATreeTheGrammarCannotYieldIsRefused) {
  Tree tree;
  TreeBuilder b(tree, "a", 100);
  b.leaf(static_cast<std::uint16_t>(json::Kind::key), 0, 1);
  b.finish(1);
  Workspace ws;
  std::string out;
  EXPECT_FALSE(parsetree::write<json::grammar>(tree, ws, out));
}

bool tiles(std::string_view input) {
  Workspace ws;
  TilingAudit audit;
  const Result res = parsetree::parse<json::grammar>(input, ws, audit);
  // A parse may leave nodes open at the end of input: the tree builder closes them there.
  return audit.ok && audit.at == input.size() && res.position == input.size();
}

TEST(Json, EveryInputTilesAndRoundTrips) {
  for (const char* input : {"",
                            "[",
                            "{",
                            "{\"",
                            "{\"a\"",
                            "{\"a\":",
                            "[1,",
                            "]",
                            "}",
                            ":",
                            ",",
                            "{]",
                            "[}",
                            "\"\\",
                            "\"a\\xb\"",
                            "\"a\\u1",
                            "{\"a\\q\":1}",
                            "{\"a\\q",
                            "[\"a\\x\"]",
                            "[\"a\",\\x]",
                            "\"a\tb\x01\\\"c\"",
                            "tru",
                            "{{{",
                            "[[[",
                            "{\"a\":1,}",
                            "[1,]",
                            "{\"a\":1}",
                            "[true,false,null,\"x\\\"\",-1.5e3]",
                            "{a:1}",
                            "{:1}",
                            "{\"a\" 1}",
                            "[1 2]",
                            "[1}]",
                            "  \t\n",
                            "1 2 3",
                            "{\"a\" \"b\"}",
                            "-",
                            "nul l",
                            "[\"a\" : 1]",
                            "1.",
                            "01",
                            "1.0e",
                            "[-]",
                            "-0.5E-7",
                            "{\"a\":-"}) {
    EXPECT_TRUE(tiles(input)) << input;
    EXPECT_EQ(round_trip(input), input);
  }
}

TEST(Json, TheTestDataTilesAndRoundTrips) {
  for (const char* name : {"dagda-library_tiny_fanout.json", "miach-sta-paths-i2s.json"}) {
    std::ifstream file(std::string(PARSETREE_SOURCE_DIR) + "/parsetree/test/data/json/" + name, std::ios::binary);
    ASSERT_TRUE(file) << name;
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    EXPECT_TRUE(tiles(text)) << name;
    EXPECT_EQ(round_trip(text), text) << name;
    Workspace ws;
    Tree tree;
    parse_tree<json::grammar>(text, ws, tree);
    std::uint32_t errors = 0;
    for (std::uint32_t n = 0; n < tree.size(); ++n) {
      const auto k = static_cast<json::Kind>(tree[n].kind);
      if (tree[n].kind != root_kind && k >= json::Kind::error) ++errors;
    }
    EXPECT_EQ(errors, 0u) << name;
  }
}

}  // namespace
