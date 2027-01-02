//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// The C99 plugin, so far its expressions: the trees ISO/IEC 9899:1999 gives, by the grammar of Annex
// A.2.1 and the clauses of 6.5 named at each test, and the error nodes for what is not an expression.
// Every input is also written back and compared.

#include "parsetree/plugins/c99.h"

#include <gtest/gtest.h>

#include <array>
#include <string>
#include <string_view>

#include "parsetree/parsetree.h"

namespace {

using namespace parsetree;
namespace c99 = parsetree::plugins::c99;

constexpr std::array<const char*, 34> names = {"id",   "num",    "pre",     "post",   "op",       "acc",    "q",     "paren",   "sub",
                                               "args", "unary",  "postfix", "index",  "call",     "member", "bin",   "cond",    "stmt",
                                               "err",  "miss",   "mname",   "mcolon", "unclosed", "stray",  "trunc", "partial", "colon",
                                               "null", "string", "char",    "quote",  "chars",    "inval",  "unterm"};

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

// The top-level nodes, each rendered, space-separated; the tree is written back and must give the input.
std::string parse(std::string_view input) {
  Workspace ws;
  Tree tree;
  const Result res = parse_tree<c99::grammar>(input, ws, tree);
  EXPECT_TRUE(res.completed()) << input;
  EXPECT_EQ(res.position, input.size()) << input;
  std::string written;
  EXPECT_TRUE(write<c99::grammar>(tree, ws, written)) << input;
  EXPECT_EQ(written, input);
  std::string out;
  for (std::uint32_t c = tree[0].first_child; c != none; c = tree[c].next_sibling) {
    if (!out.empty()) out += " ";
    render(tree, c, out);
  }
  return out;
}

// A.2.3: expression-statement is an optional expression and a semicolon.
TEST(C99, ExpressionStatements) {
  EXPECT_EQ(parse("a;"), "(stmt id'a')");
  EXPECT_EQ(parse(" a ;\n b ; "), "(stmt id'a') (stmt id'b')");
  EXPECT_EQ(parse(";"), "null';'");
  EXPECT_EQ(parse(""), "");
}

// 6.4.2.1: an identifier; 6.4.1: sizeof is a keyword only as a whole word.
TEST(C99, Identifiers) {
  EXPECT_EQ(parse("_a1;"), "(stmt id'_a1')");
  EXPECT_EQ(parse("sizeofa;"), "(stmt id'sizeofa')");
}

// 6.4.3: a universal character name may stand in an identifier.
TEST(C99, UniversalCharacterNamesInIdentifiers) {
  EXPECT_EQ(parse("a\\u00e9b;"), "(stmt id'a\\u00e9b')");
  EXPECT_EQ(parse("\\U0001F600;"), "(stmt id'\\U0001F600')");
}

// 6.4.8: a preprocessing number takes a sign only after e, E, p or P.
TEST(C99, Constants) {
  EXPECT_EQ(parse("42;"), "(stmt num'42')");
  EXPECT_EQ(parse("0x1F;"), "(stmt num'0x1F')");
  EXPECT_EQ(parse("1.5e-3f;"), "(stmt num'1.5e-3f')");
  EXPECT_EQ(parse(".5;"), "(stmt num'.5')");
  EXPECT_EQ(parse("10UL;"), "(stmt num'10UL')");
  EXPECT_EQ(parse("0x1p+4;"), "(stmt num'0x1p+4')");
  EXPECT_EQ(parse("1e+2;"), "(stmt num'1e+2')");
  EXPECT_EQ(parse("1+2;"), "(stmt (bin num'1' op'+' num'2'))");
  EXPECT_EQ(parse("0xe+1;"), "(stmt num'0xe+1')");
}

// 6.5.5 and 6.5.6: multiplicative binds tighter than additive, and both group left to right.
TEST(C99, MultiplicativeBindsTighterThanAdditive) {
  EXPECT_EQ(parse("a + b * c;"), "(stmt (bin id'a' op'+' (bin id'b' op'*' id'c')))");
  EXPECT_EQ(parse("a * b + c;"), "(stmt (bin (bin id'a' op'*' id'b') op'+' id'c'))");
  EXPECT_EQ(parse("a - b - c;"), "(stmt (bin (bin id'a' op'-' id'b') op'-' id'c'))");
  EXPECT_EQ(parse("a / b % c;"), "(stmt (bin (bin id'a' op'/' id'b') op'%' id'c'))");
}

// 6.5.5 to 6.5.14: each level of the grammar, from logical OR down to multiplicative, binds tighter
// than the one before.
TEST(C99, EveryBinaryLevelInOrder) {
  EXPECT_EQ(
      parse("a || b && c | d ^ e & f == g < h << i + j * k;"),
      "(stmt (bin id'a' op'||' (bin id'b' op'&&' (bin id'c' op'|' (bin id'd' op'^' (bin id'e' op'&' (bin id'f' op'==' (bin id'g' op'<' (bin id'h' op'<<' (bin "
      "id'i' op'+' (bin id'j' op'*' id'k')))))))))))");
  EXPECT_EQ(
      parse("a * b + c << d < e == f & g ^ h | i && j || k;"),
      "(stmt (bin (bin (bin (bin (bin (bin (bin (bin (bin (bin id'a' op'*' id'b') op'+' id'c') op'<<' id'd') op'<' id'e') op'==' id'f') op'&' id'g') op'^' "
      "id'h') op'|' id'i') op'&&' id'j') op'||' id'k'))");
  EXPECT_EQ(parse("a != b >= c >> d;"), "(stmt (bin id'a' op'!=' (bin id'b' op'>=' (bin id'c' op'>>' id'd'))))");
  EXPECT_EQ(parse("a <= b > c;"), "(stmt (bin (bin id'a' op'<=' id'b') op'>' id'c'))");
}

// 6.5.16: assignment groups right to left; 6.5.17: the comma is the lowest.
TEST(C99, AssignmentAndComma) {
  EXPECT_EQ(parse("a = b = c;"), "(stmt (bin id'a' op'=' (bin id'b' op'=' id'c')))");
  EXPECT_EQ(parse("a += b <<= c;"), "(stmt (bin id'a' op'+=' (bin id'b' op'<<=' id'c')))");
  EXPECT_EQ(parse("a = b + c;"), "(stmt (bin id'a' op'=' (bin id'b' op'+' id'c')))");
  EXPECT_EQ(parse("a, b = c;"), "(stmt (bin id'a' op',' (bin id'b' op'=' id'c')))");
  EXPECT_EQ(parse("a = b, c;"), "(stmt (bin (bin id'a' op'=' id'b') op',' id'c'))");
  EXPECT_EQ(
      parse("a *= b /= c %= d -= e >>= f &= g ^= h |= i;"),
      "(stmt (bin id'a' op'*=' (bin id'b' op'/=' (bin id'c' op'%=' (bin id'd' op'-=' (bin id'e' op'>>=' (bin id'f' op'&=' (bin id'g' op'^=' (bin id'h' op'|=' "
      "id'i')))))))))");
}

// 6.5.15: logical-OR-expression ? expression : conditional-expression.
TEST(C99, Conditional) {
  EXPECT_EQ(parse("a ? b : c;"), "(stmt (cond id'a' q'?' id'b' colon':' id'c'))");
  EXPECT_EQ(parse("a ? b : c ? d : e;"), "(stmt (cond id'a' q'?' id'b' colon':' (cond id'c' q'?' id'd' colon':' id'e')))");
  EXPECT_EQ(parse("a ? b ? c : d : e;"), "(stmt (cond id'a' q'?' (cond id'b' q'?' id'c' colon':' id'd') colon':' id'e'))");
  EXPECT_EQ(parse("a || b ? c : d;"), "(stmt (cond (bin id'a' op'||' id'b') q'?' id'c' colon':' id'd'))");
  EXPECT_EQ(parse("a = b ? c : d;"), "(stmt (bin id'a' op'=' (cond id'b' q'?' id'c' colon':' id'd')))");
  EXPECT_EQ(parse("a ? b, c : d;"), "(stmt (cond id'a' q'?' (bin id'b' op',' id'c') colon':' id'd'))");
  EXPECT_EQ(parse("a ? b : c, d;"), "(stmt (bin (cond id'a' q'?' id'b' colon':' id'c') op',' id'd'))");
  EXPECT_EQ(parse("a ? b : c || d;"), "(stmt (cond id'a' q'?' id'b' colon':' (bin id'c' op'||' id'd')))");
}

// 6.5.3: a unary operator takes a unary (cast) expression, and binds tighter than any binary operator.
TEST(C99, Unary) {
  EXPECT_EQ(parse("-a * b;"), "(stmt (bin (unary pre'-' id'a') op'*' id'b'))");
  EXPECT_EQ(parse("a * -b;"), "(stmt (bin id'a' op'*' (unary pre'-' id'b')))");
  EXPECT_EQ(parse("!~*&a;"), "(stmt (unary pre'!' (unary pre'~' (unary pre'*' (unary pre'&' id'a')))))");
  EXPECT_EQ(parse("++a + --b;"), "(stmt (bin (unary pre'++' id'a') op'+' (unary pre'--' id'b')))");
  EXPECT_EQ(parse("sizeof a + b;"), "(stmt (bin (unary pre'sizeof' id'a') op'+' id'b'))");
  EXPECT_EQ(parse("-a[i];"), "(stmt (unary pre'-' (index id'a' (sub id'i'))))");
  EXPECT_EQ(parse("-a ? b : c;"), "(stmt (cond (unary pre'-' id'a') q'?' id'b' colon':' id'c'))");
}

// 6.5.2: the postfix operators group left to right; 6.4p4: the longest token is taken.
TEST(C99, Postfix) {
  EXPECT_EQ(parse("a[i];"), "(stmt (index id'a' (sub id'i')))");
  EXPECT_EQ(parse("a[i, j];"), "(stmt (index id'a' (sub (bin id'i' op',' id'j'))))");
  EXPECT_EQ(parse("f(a, b);"), "(stmt (call id'f' (args id'a' id'b')))");
  EXPECT_EQ(parse("f();"), "(stmt (call id'f' (args)))");
  EXPECT_EQ(parse("f(a = b, c ? d : e);"), "(stmt (call id'f' (args (bin id'a' op'=' id'b') (cond id'c' q'?' id'd' colon':' id'e'))))");
  EXPECT_EQ(parse("a.b->c;"), "(stmt (member (member id'a' acc'.' id'b') acc'->' id'c'))");
  EXPECT_EQ(parse("a++ + b--;"), "(stmt (bin (postfix id'a' post'++') op'+' (postfix id'b' post'--')))");
  EXPECT_EQ(parse("a+++b;"), "(stmt (bin (postfix id'a' post'++') op'+' id'b'))");
  EXPECT_EQ(parse("f(a)[i].m->n--;"), "(stmt (postfix (member (member (index (call id'f' (args id'a')) (sub id'i')) acc'.' id'm') acc'->' id'n') post'--'))");
}

// 6.5.1: a parenthesised expression is a primary expression.
TEST(C99, Parenthesised) {
  EXPECT_EQ(parse("(a + b) * c;"), "(stmt (bin (paren (bin id'a' op'+' id'b')) op'*' id'c'))");
  EXPECT_EQ(parse("((a));"), "(stmt (paren (paren id'a')))");
  EXPECT_EQ(parse("(a, b)[i];"), "(stmt (index (paren (bin id'a' op',' id'b')) (sub id'i')))");
}

// 6.4.5: a string literal, wide with the prefix L; 6.4.4.4: its escape sequences.
TEST(C99, StringLiterals) {
  EXPECT_EQ(parse("\"abc\";"), "(stmt (string quote'\"' chars'abc'))");
  EXPECT_EQ(parse("\"\";"), "(stmt (string quote'\"' chars''))");
  EXPECT_EQ(parse("L\"abc\";"), "(stmt (string quote'L\"' chars'abc'))");
  EXPECT_EQ(parse("\"a\\n\\\"b\\\\\";"), "(stmt (string quote'\"' chars'a\\n\\\"b\\\\'))");
  EXPECT_EQ(parse("\"\\'\\?\\a\\b\\f\\r\\t\\v\\0\\177\\x1F\\u00e9\\U0001F600\";"),
            "(stmt (string quote'\"' chars'\\'\\?\\a\\b\\f\\r\\t\\v\\0\\177\\x1F\\u00e9\\U0001F600'))");
  EXPECT_EQ(parse("\"it's\";"), "(stmt (string quote'\"' chars'it's'))");
  EXPECT_EQ(parse("\"a; b\";"), "(stmt (string quote'\"' chars'a; b'))");
}

// 5.1.1.2, phase 6, and 6.4.5p4: adjacent literals are one string, wide or not.
TEST(C99, AdjacentStringLiteralsAreOneString) {
  EXPECT_EQ(parse("\"a\" \"b\";"), "(stmt (string quote'\"' chars'a' quote'\"' chars'b'))");
  EXPECT_EQ(parse("\"a\"\n  L\"b\"\"c\";"), "(stmt (string quote'\"' chars'a' quote'L\"' chars'b' quote'\"' chars'c'))");
  EXPECT_EQ(parse("f(\"a\" \"b\", \"c\");"), "(stmt (call id'f' (args (string quote'\"' chars'a' quote'\"' chars'b') (string quote'\"' chars'c'))))");
}

// 6.4.4.4: a character constant holds one or more characters, and is wide with the prefix L.
TEST(C99, CharacterConstants) {
  EXPECT_EQ(parse("'a';"), "(stmt (char quote''' chars'a'))");
  EXPECT_EQ(parse("L'a';"), "(stmt (char quote'L'' chars'a'))");
  EXPECT_EQ(parse("'ab';"), "(stmt (char quote''' chars'ab'))");
  EXPECT_EQ(parse("'\\'';"), "(stmt (char quote''' chars'\\''))");
  EXPECT_EQ(parse("'\\0';"), "(stmt (char quote''' chars'\\0'))");
  EXPECT_EQ(parse("'\\x41';"), "(stmt (char quote''' chars'\\x41'))");
  EXPECT_EQ(parse("'\"';"), "(stmt (char quote''' chars'\"'))");
}

// A.2.1: a string and a character constant are primary expressions; L alone is an identifier.
TEST(C99, LiteralsAreOperands) {
  EXPECT_EQ(parse("\"abc\"[0];"), "(stmt (index (string quote'\"' chars'abc') (sub num'0')))");
  EXPECT_EQ(parse("sizeof \"abc\";"), "(stmt (unary pre'sizeof' (string quote'\"' chars'abc')))");
  EXPECT_EQ(parse("f(\"%d\\n\", 'x');"), "(stmt (call id'f' (args (string quote'\"' chars'%d\\n') (char quote''' chars'x'))))");
  EXPECT_EQ(parse("a = 'b' + 1;"), "(stmt (bin id'a' op'=' (bin (char quote''' chars'b') op'+' num'1')))");
  EXPECT_EQ(parse("L;"), "(stmt id'L')");
  EXPECT_EQ(parse("La + L;"), "(stmt (bin id'La' op'+' id'L'))");
  EXPECT_EQ(parse("L"), "(stmt id'L' unclosed'')");
}

// A literal holds what 6.4.5 and 6.4.4.4 allow; the rest, up to the closing quote, is invalid. A line end
// before the quote leaves it unterminated, and the end of input truncated.
TEST(C99, BadLiterals) {
  EXPECT_EQ(parse("\"a\\qb\";"), "(stmt (string quote'\"' chars'a' inval'\\qb'))");
  EXPECT_EQ(parse("\"a\\xg\";"), "(stmt (string quote'\"' chars'a' inval'\\xg'))");
  EXPECT_EQ(parse("\"abc"), "(stmt (string quote'\"' chars'abc' trunc'') unclosed'')");
  EXPECT_EQ(parse("\"abc\n;"), "(stmt (string quote'\"' chars'abc' unterm''))");
  EXPECT_EQ(parse("\"abc\\"), "(stmt (string quote'\"' chars'abc' inval'\\' trunc'') unclosed'')");
  EXPECT_EQ(parse("\"a\\q\n;"), "(stmt (string quote'\"' chars'a' inval'\\q' unterm''))");
  EXPECT_EQ(parse("'';"), "(stmt (char quote''' miss''))");
  EXPECT_EQ(parse("L'';"), "(stmt (char quote'L'' miss''))");
  EXPECT_EQ(parse("'a"), "(stmt (char quote''' chars'a' trunc'') unclosed'')");
  EXPECT_EQ(parse("'a\n;"), "(stmt (char quote''' chars'a' unterm''))");
  EXPECT_EQ(parse("'\\q';"), "(stmt (char quote''' miss'' inval'\\q'))");
  EXPECT_EQ(parse("'a\\q';"), "(stmt (char quote''' chars'a' inval'\\q'))");
  EXPECT_EQ(parse("'"), "(stmt (char quote''' partial'' trunc'') unclosed'')");
  EXPECT_EQ(parse("L \"a\";"), "(stmt (err id'L' stray'\"a\"'))");
}

// What is not an expression is kept, in error nodes, and the statement goes on.
TEST(C99, ErrorNodes) {
  EXPECT_EQ(parse("a +;"), "(stmt (bin id'a' op'+' miss''))");
  EXPECT_EQ(parse("a"), "(stmt id'a' unclosed'')");
  EXPECT_EQ(parse("(a;"), "(stmt (paren id'a' unclosed''))");
  EXPECT_EQ(parse("a[i;"), "(stmt (index id'a' (sub id'i' unclosed'')))");
  EXPECT_EQ(parse("f(a;"), "(stmt (call id'f' (args id'a' unclosed'')))");
  EXPECT_EQ(parse("a b;"), "(stmt (err id'a' stray'b'))");
  EXPECT_EQ(parse("a ? b;"), "(stmt (cond id'a' q'?' id'b' mcolon'' miss''))");
  EXPECT_EQ(parse("a.;"), "(stmt (member id'a' acc'.' mname''))");
  EXPECT_EQ(parse("a ="), "(stmt (bin id'a' op'=' trunc'') unclosed'')");
}

}  // namespace
