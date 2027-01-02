//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// The C99 plugin, so far its declarations, function definitions, compound statements and expressions: the
// trees ISO/IEC 9899:1999 gives, by the grammar of Annex A.2 and the clauses named at each test, and the
// error nodes for what the grammar does not take. Every input is also written back and compared.

#include "parsetree/plugins/c99.h"

#include <gtest/gtest.h>

#include <array>
#include <string>
#include <string_view>

#include "parsetree/parsetree.h"

namespace {

using namespace parsetree;
namespace c99 = parsetree::plugins::c99;

constexpr std::array<const char*, 66> names = {"id",       "num",   "pre",    "post",    "op",      "acc",     "q",      "paren", "sub",      "args",  "unary",
                                               "postfix",  "index", "call",   "member",  "bin",     "cond",    "stmt",   "err",   "miss",     "mname", "mcolon",
                                               "unclosed", "stray", "trunc",  "partial", "colon",   "null",    "string", "char",  "quote",    "chars", "inval",
                                               "unterm",   "decl",  "fndef",  "block",   "storage", "typedef", "type",   "qual",  "fnspec",   "tname", "ptr",
                                               "star",     "array", "bounds", "func",    "params",  "param",   "lparen", "group", "ellipsis", "comma", "eq",
                                               "init",     "ilist", "desig",  "struct",  "skw",     "members", "bitf",   "enum",  "ekw",      "enums", "enumr"};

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

// The children of a node, each rendered, space-separated.
std::string children(const Tree& tree, std::uint32_t n) {
  std::string out;
  for (std::uint32_t c = tree[n].first_child; c != none; c = tree[c].next_sibling) {
    if (!out.empty()) out += " ";
    render(tree, c, out);
  }
  return out;
}

// Parses the input, which must be taken whole, and writes the tree back, which must give the input.
void read(std::string_view input, Workspace& ws, Tree& tree) {
  const Result res = parse_tree<c99::grammar>(input, ws, tree);
  EXPECT_TRUE(res.completed()) << input;
  EXPECT_EQ(res.position, input.size()) << input;
  std::string written;
  EXPECT_TRUE(write<c99::grammar>(tree, ws, written)) << input;
  EXPECT_EQ(written, input);
}

// The external declarations of a translation unit.
std::string whole(std::string_view input) {
  Workspace ws;
  Tree tree;
  read(input, ws, tree);
  return children(tree, 0);
}

// The block items of the body of a function definition, void f(void), that holds the input and ends
// with the tail.
std::string inside(std::string_view input, std::string_view tail) {
  const std::string text = "void f(void) {" + std::string(input) + std::string(tail);
  Workspace ws;
  Tree tree;
  read(text, ws, tree);
  const std::uint32_t definition = tree[0].first_child;
  if (definition == none || tree[definition].next_sibling != none) {
    ADD_FAILURE() << "not one external declaration: " << text;
    return children(tree, 0);
  }
  std::string shell;
  std::uint32_t last = none;
  for (std::uint32_t c = tree[definition].first_child; c != none; c = tree[c].next_sibling) {
    if (tree[c].next_sibling == none) {
      last = c;
      break;
    }
    if (!shell.empty()) shell += " ";
    render(tree, c, shell);
  }
  EXPECT_EQ(shell, "type'void' (func id'f' (params lparen'(' (param type'void')))") << text;
  if (last == none) return "";
  return children(tree, last);
}

// Block items, in a body that is closed.
std::string parse(std::string_view input) { return inside(input, "}"); }

// Block items, in a body the input ends in: the block's own unclosed leaf comes last.
std::string cut_off(std::string_view input) { return inside(input, ""); }

// A.2.3: expression-statement is an optional expression and a semicolon. The expression tests read
// block items in a function body.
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
  EXPECT_EQ(cut_off("\"abc"), "(stmt (string quote'\"' chars'abc' trunc'') unclosed'') unclosed''");
  EXPECT_EQ(parse("\"abc\n;"), "(stmt (string quote'\"' chars'abc' unterm''))");
  EXPECT_EQ(cut_off("\"abc\\"), "(stmt (string quote'\"' chars'abc' inval'\\' trunc'') unclosed'') unclosed''");
  EXPECT_EQ(parse("\"a\\q\n;"), "(stmt (string quote'\"' chars'a' inval'\\q' unterm''))");
  EXPECT_EQ(parse("'';"), "(stmt (char quote''' miss''))");
  EXPECT_EQ(parse("L'';"), "(stmt (char quote'L'' miss''))");
  EXPECT_EQ(cut_off("'a"), "(stmt (char quote''' chars'a' trunc'') unclosed'') unclosed''");
  EXPECT_EQ(parse("'a\n;"), "(stmt (char quote''' chars'a' unterm''))");
  EXPECT_EQ(parse("'\\q';"), "(stmt (char quote''' miss'' inval'\\q'))");
  EXPECT_EQ(parse("'a\\q';"), "(stmt (char quote''' chars'a' inval'\\q'))");
  EXPECT_EQ(cut_off("'"), "(stmt (char quote''' partial'' trunc'') unclosed'') unclosed''");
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
  EXPECT_EQ(cut_off("a ="), "(stmt (bin id'a' op'=' trunc'') unclosed'') unclosed''");
  EXPECT_EQ(parse("a ="), "(stmt (bin id'a' op'=' miss'') unclosed'')");
  EXPECT_EQ(parse(");"), "(stmt (err stray')'))");
  EXPECT_EQ(parse(") ;"), "(stmt (err stray')'))");
  EXPECT_EQ(cut_off("a"), "(stmt id'a' unclosed'') unclosed''");
}

// A.2.4: a translation unit is external declarations; 6.9.1: a function definition is declaration
// specifiers, a declarator and a compound statement.
TEST(C99, FunctionDefinitions) {
  EXPECT_EQ(whole(""), "");
  EXPECT_EQ(whole("int f(int a) { a; }"), "(fndef type'int' (func id'f' (params lparen'(' (param type'int' id'a'))) (block (stmt id'a')))");
  EXPECT_EQ(whole("int main() { }"), "(fndef type'int' (func id'main' (params lparen'(')) (block))");
  EXPECT_EQ(whole("static int *f(void) { ; }"),
            "(fndef storage'static' type'int' (ptr star'*' (func id'f' (params lparen'(' (param type'void')))) (block null';'))");
  EXPECT_EQ(whole("void f(void) { } void g(void) { }"),
            "(fndef type'void' (func id'f' (params lparen'(' (param type'void'))) (block)) "
            "(fndef type'void' (func id'g' (params lparen'(' (param type'void'))) (block))");
}

// 6.8.2: a compound statement holds declarations and statements in any order, and may hold another.
TEST(C99, CompoundStatements) {
  EXPECT_EQ(parse("int x; x = 1; int y = x; { y; }"),
            "(decl type'int' id'x') (stmt (bin id'x' op'=' num'1')) (decl type'int' (init id'y' eq'=' id'x')) (block (stmt id'y'))");
  EXPECT_EQ(parse("{}"), "(block)");
  EXPECT_EQ(parse("{ { } ; }"), "(block (block) null';')");
}

// 6.7: declaration specifiers in any order, then the declarators; 6.7p2 lets a declaration have none
// where it declares a tag, and the grammar lets any.
TEST(C99, Declarations) {
  EXPECT_EQ(whole("int x;"), "(decl type'int' id'x')");
  EXPECT_EQ(whole("extern const unsigned long int x;"), "(decl storage'extern' qual'const' type'unsigned' type'long' type'int' id'x')");
  EXPECT_EQ(whole("static inline int f(void);"), "(decl storage'static' fnspec'inline' type'int' (func id'f' (params lparen'(' (param type'void'))))");
  EXPECT_EQ(whole("int x, y;"), "(decl type'int' id'x' comma',' id'y')");
  EXPECT_EQ(whole("int;"), "(decl type'int')");
  EXPECT_EQ(whole("int x; char y;"), "(decl type'int' id'x') (decl type'char' id'y')");
  EXPECT_EQ(whole("_Bool b; float _Complex c;"), "(decl type'_Bool' id'b') (decl type'float' type'_Complex' id'c')");
  EXPECT_EQ(whole("register volatile short s; auto restrict signed t;"),
            "(decl storage'register' qual'volatile' type'short' id's') (decl storage'auto' qual'restrict' type'signed' id't')");
}

// 6.4.1: a keyword is one only as a whole word.
TEST(C99, KeywordsAreWholeWords) {
  EXPECT_EQ(whole("int integer, constant;"), "(decl type'int' id'integer' comma',' id'constant')");
  EXPECT_EQ(parse("int x; intx;"), "(decl type'int' id'x') (stmt id'intx')");
}

// 6.7.8: an initialiser is an assignment-expression, so the comma after it separates declarators.
TEST(C99, Initialisers) {
  EXPECT_EQ(whole("int x = 1;"), "(decl type'int' (init id'x' eq'=' num'1'))");
  EXPECT_EQ(whole("int x = 1, y = a + b, z;"), "(decl type'int' (init id'x' eq'=' num'1') comma',' (init id'y' eq'=' (bin id'a' op'+' id'b')) comma',' id'z')");
  EXPECT_EQ(whole("int *p = &x;"), "(decl type'int' (init (ptr star'*' id'p') eq'=' (unary pre'&' id'x')))");
  EXPECT_EQ(whole("char s[] = \"ab\";"), "(decl type'char' (init (array id's' (bounds)) eq'=' (string quote'\"' chars'ab')))");
  EXPECT_EQ(whole("int x = a ? b : c;"), "(decl type'int' (init id'x' eq'=' (cond id'a' q'?' id'b' colon':' id'c')))");
}

// 6.7.8: a braced initialiser holds its initialisers, each an assignment-expression or a braced list,
// with commas between and after the last (EXAMPLES 2, 3 and 4).
TEST(C99, BracedInitialisers) {
  EXPECT_EQ(whole("int x[] = { 1, 3, 5 };"), "(decl type'int' (init (array id'x' (bounds)) eq'=' (ilist num'1' comma',' num'3' comma',' num'5')))");
  EXPECT_EQ(whole("int y[2][3] = { { 1, 3, 5 }, { 2, 4, 6 }, };"),
            "(decl type'int' (init (array (array id'y' (bounds num'2')) (bounds num'3')) eq'=' (ilist (ilist num'1' comma',' num'3' comma',' num'5') comma',' "
            "(ilist num'2' comma',' num'4' comma',' num'6') comma',')))");
  EXPECT_EQ(whole("int z[4][3] = { { 1 }, { 2 }, { 3 }, { 4 } };"),
            "(decl type'int' (init (array (array id'z' (bounds num'4')) (bounds num'3')) eq'=' (ilist (ilist num'1') comma',' (ilist num'2') comma',' "
            "(ilist num'3') comma',' (ilist num'4'))))");
  EXPECT_EQ(whole("int a[] = { x = 1, y };"), "(decl type'int' (init (array id'a' (bounds)) eq'=' (ilist (bin id'x' op'=' num'1') comma',' id'y')))");
  EXPECT_EQ(whole("double d[] = { .5, 1. };"), "(decl type'double' (init (array id'd' (bounds)) eq'=' (ilist num'.5' comma',' num'1.')))");
  EXPECT_EQ(parse("int a[] = { 1 }, b = 2;"), "(decl type'int' (init (array id'a' (bounds)) eq'=' (ilist num'1')) comma',' (init id'b' eq'=' num'2'))");
}

// 6.7.8: a designation, designators and an equals sign, stands before the initialiser it designates; a
// subscript designator holds a constant-expression (EXAMPLES 10, 11 and 12).
TEST(C99, Designations) {
  EXPECT_EQ(whole("typedef int div_t; div_t answer = { .quot = 2, .rem = -1 };"),
            "(decl typedef'typedef' type'int' id'div_t') (decl (tname id'div_t') (init id'answer' eq'=' (ilist (desig acc'.' id'quot' eq'=') num'2' comma',' "
            "(desig acc'.' id'rem' eq'=') (unary pre'-' num'1'))))");
  EXPECT_EQ(whole("int w[] = { [0].a = {1}, [1].a[0] = 2 };"),
            "(decl type'int' (init (array id'w' (bounds)) eq'=' (ilist (desig (sub num'0') acc'.' id'a' eq'=') (ilist num'1') comma',' "
            "(desig (sub num'1') acc'.' id'a' (sub num'0') eq'=') num'2')))");
  EXPECT_EQ(whole("int a[MAX] = { 1, 3, 5, 7, 9, [MAX-5] = 8, 6, 4, 2, 0 };"),
            "(decl type'int' (init (array id'a' (bounds id'MAX')) eq'=' (ilist num'1' comma',' num'3' comma',' num'5' comma',' num'7' comma',' num'9' "
            "comma',' (desig (sub (bin id'MAX' op'-' num'5')) eq'=') num'8' comma',' num'6' comma',' num'4' comma',' num'2' comma',' num'0')))");
  EXPECT_EQ(whole("int a[] = { [a ? 1 : 2] = 3 };"),
            "(decl type'int' (init (array id'a' (bounds)) eq'=' (ilist (desig (sub (cond id'a' q'?' num'1' colon':' num'2')) eq'=') num'3')))");
}

// What 6.7.8 does not allow, in error nodes and missing leaves.
TEST(C99, InitialiserErrors) {
  EXPECT_EQ(whole("int a[] = {};"), "(decl type'int' (init (array id'a' (bounds)) eq'=' (err (ilist))))");
  EXPECT_EQ(whole("int a[] = { 1 2 };"), "(decl type'int' (init (array id'a' (bounds)) eq'=' (ilist (err num'1' stray'2'))))");
  EXPECT_EQ(whole("int a[] = { 1;"), "(decl type'int' (init (array id'a' (bounds)) eq'=' (ilist num'1' unclosed'')))");
  EXPECT_EQ(whole("int a[] = { .x 1 };"), "(decl type'int' (init (array id'a' (bounds)) eq'=' (ilist (desig acc'.' id'x' miss'') num'1')))");
  EXPECT_EQ(whole("int a[] = { [0 = 1 };"), "(decl type'int' (init (array id'a' (bounds)) eq'=' (ilist (desig (sub num'0' unclosed'') eq'=') num'1')))");
  EXPECT_EQ(whole("int a[] = {"), "(decl type'int' (init (array id'a' (bounds)) eq'=' (ilist unclosed'')) unclosed'')");
  EXPECT_EQ(whole("int a[] = { 1,"), "(decl type'int' (init (array id'a' (bounds)) eq'=' (ilist num'1' comma',' unclosed'')) unclosed'')");
}

// 6.7.5.1: a pointer is a star, its qualifiers, and what it points at.
TEST(C99, Pointers) {
  EXPECT_EQ(whole("int *p;"), "(decl type'int' (ptr star'*' id'p'))");
  EXPECT_EQ(whole("int * const * volatile p;"), "(decl type'int' (ptr star'*' qual'const' (ptr star'*' qual'volatile' id'p')))");
  EXPECT_EQ(whole("int *p, q, **r;"), "(decl type'int' (ptr star'*' id'p') comma',' id'q' comma',' (ptr star'*' (ptr star'*' id'r')))");
}

// 6.7.5.2: an array declarator, its size an assignment-expression or absent; in a parameter, static and
// qualifiers may stand before it.
TEST(C99, Arrays) {
  EXPECT_EQ(whole("int a[3];"), "(decl type'int' (array id'a' (bounds num'3')))");
  EXPECT_EQ(whole("int a[];"), "(decl type'int' (array id'a' (bounds)))");
  EXPECT_EQ(whole("int a[2][3];"), "(decl type'int' (array (array id'a' (bounds num'2')) (bounds num'3')))");
  EXPECT_EQ(whole("int a[n + 1];"), "(decl type'int' (array id'a' (bounds (bin id'n' op'+' num'1'))))");
  EXPECT_EQ(whole("void f(int a[static 3], int b[const]);"),
            "(decl type'void' (func id'f' (params lparen'(' (param type'int' (array id'a' (bounds storage'static' num'3'))) "
            "(param type'int' (array id'b' (bounds qual'const'))))))");
}

// 6.7.5: the suffixes of a direct declarator bind tighter than the pointer before it, and brackets
// group.
TEST(C99, DeclaratorsGroup) {
  EXPECT_EQ(whole("int *a[3];"), "(decl type'int' (ptr star'*' (array id'a' (bounds num'3'))))");
  EXPECT_EQ(whole("int (*a)[3];"), "(decl type'int' (array (group lparen'(' (ptr star'*' id'a')) (bounds num'3')))");
  EXPECT_EQ(whole("int (x);"), "(decl type'int' (group lparen'(' id'x'))");
  EXPECT_EQ(whole("int ((x));"), "(decl type'int' (group lparen'(' (group lparen'(' id'x')))");
}

// 6.7.5.3: a function declarator with a parameter type list, an identifier list, or nothing; the examples
// are 6.7.5.3p16's and 7.14.1.1's.
TEST(C99, FunctionDeclarators) {
  EXPECT_EQ(whole("int f(void);"), "(decl type'int' (func id'f' (params lparen'(' (param type'void'))))");
  EXPECT_EQ(whole("int f();"), "(decl type'int' (func id'f' (params lparen'(')))");
  EXPECT_EQ(whole("int f(int a, char *b);"), "(decl type'int' (func id'f' (params lparen'(' (param type'int' id'a') (param type'char' (ptr star'*' id'b')))))");
  EXPECT_EQ(whole("int f(int, ...);"), "(decl type'int' (func id'f' (params lparen'(' (param type'int') ellipsis'...')))");
  EXPECT_EQ(whole("int f(a, b);"), "(decl type'int' (func id'f' (params lparen'(' id'a' id'b')))");
  EXPECT_EQ(whole("int *f(void);"), "(decl type'int' (ptr star'*' (func id'f' (params lparen'(' (param type'void')))))");
  EXPECT_EQ(whole("int (*fp)(int);"), "(decl type'int' (func (group lparen'(' (ptr star'*' id'fp')) (params lparen'(' (param type'int'))))");
  EXPECT_EQ(whole("int (*apfi[3])(int *x, int *y);"),
            "(decl type'int' (func (group lparen'(' (ptr star'*' (array id'apfi' (bounds num'3')))) "
            "(params lparen'(' (param type'int' (ptr star'*' id'x')) (param type'int' (ptr star'*' id'y')))))");
  EXPECT_EQ(whole("void (*signal(int sig, void (*func)(int)))(int);"),
            "(decl type'void' (func (group lparen'(' (ptr star'*' (func id'signal' (params lparen'(' (param type'int' id'sig') "
            "(param type'void' (func (group lparen'(' (ptr star'*' id'func')) (params lparen'(' (param type'int')))))))) "
            "(params lparen'(' (param type'int'))))");
}

// 6.7.5.3 and 6.7.6: a parameter's declarator may be abstract, the same shape without its name.
TEST(C99, AbstractDeclaratorsInParameters) {
  EXPECT_EQ(whole("void f(int *, int [3], int (*)(void), int (void), int *[2], int (*)[2]);"),
            "(decl type'void' (func id'f' (params lparen'(' (param type'int' (ptr star'*')) (param type'int' (array (bounds num'3'))) "
            "(param type'int' (func (group lparen'(' (ptr star'*')) (params lparen'(' (param type'void')))) "
            "(param type'int' (func (params lparen'(' (param type'void')))) (param type'int' (ptr star'*' (array (bounds num'2')))) "
            "(param type'int' (array (group lparen'(' (ptr star'*')) (bounds num'2'))))))");
}

// 6.7.7: a typedef name is a type specifier once declared, wherever typedef stood among the specifiers.
TEST(C99, TypedefNames) {
  EXPECT_EQ(whole("typedef int T; T x;"), "(decl typedef'typedef' type'int' id'T') (decl (tname id'T') id'x')");
  EXPECT_EQ(whole("typedef int T; T *p, q;"), "(decl typedef'typedef' type'int' id'T') (decl (tname id'T') (ptr star'*' id'p') comma',' id'q')");
  EXPECT_EQ(whole("typedef int T; const T x; static T y;"),
            "(decl typedef'typedef' type'int' id'T') (decl qual'const' (tname id'T') id'x') (decl storage'static' (tname id'T') id'y')");
  EXPECT_EQ(whole("int typedef T; T x;"), "(decl type'int' typedef'typedef' id'T') (decl (tname id'T') id'x')");
  EXPECT_EQ(whole("typedef int T, *P; P p;"), "(decl typedef'typedef' type'int' id'T' comma',' (ptr star'*' id'P')) (decl (tname id'P') id'p')");
  EXPECT_EQ(whole("typedef int (*F)(void); F g;"),
            "(decl typedef'typedef' type'int' (func (group lparen'(' (ptr star'*' id'F')) (params lparen'(' (param type'void')))) "
            "(decl (tname id'F') id'g')");
  EXPECT_EQ(whole("typedef int T; T f(T a) { T b; }"),
            "(decl typedef'typedef' type'int' id'T') (fndef (tname id'T') (func id'f' (params lparen'(' (param (tname id'T') id'a'))) "
            "(block (decl (tname id'T') id'b')))");
}

// 6.8.2 and 6.7.7: at the start of a block item a typedef name begins a declaration and any other name
// an expression.
TEST(C99, DeclarationOrExpression) {
  EXPECT_EQ(whole("typedef int T; void f(void) { T * x; }"),
            "(decl typedef'typedef' type'int' id'T') (fndef type'void' (func id'f' (params lparen'(' (param type'void'))) "
            "(block (decl (tname id'T') (ptr star'*' id'x'))))");
  EXPECT_EQ(parse("T * x;"), "(stmt (bin id'T' op'*' id'x'))");
  EXPECT_EQ(parse("typedef int T; T * x; T (y);"),
            "(decl typedef'typedef' type'int' id'T') (decl (tname id'T') (ptr star'*' id'x')) (decl (tname id'T') (group lparen'(' id'y'))");
  EXPECT_EQ(parse("f (y);"), "(stmt (call id'f' (args id'y')))");
}

// 6.2.1p4: a name declared in a block hides the outer one until the block ends; 6.7.2p2 and 6.7.7p3: once
// a type specifier has been seen, a typedef name is the declarator.
TEST(C99, ScopeOfTypedefNames) {
  EXPECT_EQ(whole("typedef int T; void f(void) { int T; T = 1; } T x;"),
            "(decl typedef'typedef' type'int' id'T') (fndef type'void' (func id'f' (params lparen'(' (param type'void'))) "
            "(block (decl type'int' id'T') (stmt (bin id'T' op'=' num'1')))) (decl (tname id'T') id'x')");
  EXPECT_EQ(parse("typedef int T; { T T; T; { T; } } T x;"),
            "(decl typedef'typedef' type'int' id'T') (block (decl (tname id'T') id'T') (stmt id'T') (block (stmt id'T'))) (decl (tname id'T') id'x')");
  EXPECT_EQ(parse("typedef int T; { int T; } T x;"), "(decl typedef'typedef' type'int' id'T') (block (decl type'int' id'T')) (decl (tname id'T') id'x')");
  EXPECT_EQ(whole("void f(void) { typedef int T; T x; } T;"),
            "(fndef type'void' (func id'f' (params lparen'(' (param type'void'))) (block (decl typedef'typedef' type'int' id'T') (decl (tname id'T') id'x'))) "
            "(err (decl id'T'))");
}

// 6.2.1p4: a parameter's scope ends with the function declarator, unless the declarator is a function
// definition's, and then with its body.
TEST(C99, ScopeOfParameters) {
  EXPECT_EQ(whole("typedef int T; void f(int T); T x;"),
            "(decl typedef'typedef' type'int' id'T') (decl type'void' (func id'f' (params lparen'(' (param type'int' id'T')))) (decl (tname id'T') id'x')");
  EXPECT_EQ(whole("typedef int T; void f(int T) { T * x; } T y;"),
            "(decl typedef'typedef' type'int' id'T') (fndef type'void' (func id'f' (params lparen'(' (param type'int' id'T'))) "
            "(block (stmt (bin id'T' op'*' id'x')))) (decl (tname id'T') id'y')");
  EXPECT_EQ(whole("typedef int T; int *f(int T) { T; }"),
            "(decl typedef'typedef' type'int' id'T') (fndef type'int' (ptr star'*' (func id'f' (params lparen'(' (param type'int' id'T')))) "
            "(block (stmt id'T')))");
  EXPECT_EQ(whole("typedef int T; void g(void (*cb)(int T)) { T x; }"),
            "(decl typedef'typedef' type'int' id'T') (fndef type'void' (func id'g' (params lparen'(' (param type'void' "
            "(func (group lparen'(' (ptr star'*' id'cb')) (params lparen'(' (param type'int' id'T')))))) (block (decl (tname id'T') id'x')))");
}

// 6.7.5.3p11: in a parameter, a bracket and then a typedef name is a parameter list, not a declarator in
// brackets; in a declaration the name is the declarator's.
TEST(C99, ParameterListOrGroup) {
  EXPECT_EQ(whole("typedef int T; void f(int (T));"),
            "(decl typedef'typedef' type'int' id'T') (decl type'void' (func id'f' (params lparen'(' (param type'int' "
            "(func (params lparen'(' (param (tname id'T'))))))))");
  EXPECT_EQ(whole("void f(int (x));"), "(decl type'void' (func id'f' (params lparen'(' (param type'int' (group lparen'(' id'x')))))");
  EXPECT_EQ(parse("typedef int T; { int (T); T; }"), "(decl typedef'typedef' type'int' id'T') (block (decl type'int' (group lparen'(' id'T')) (stmt id'T'))");
}

// What is no declaration is kept, in error nodes and leaves, and the translation unit goes on.
TEST(C99, DeclarationErrors) {
  EXPECT_EQ(whole("int x"), "(decl type'int' id'x' unclosed'')");
  EXPECT_EQ(whole("int"), "(decl type'int' trunc'' unclosed'')");
  EXPECT_EQ(whole("int x y;"), "(decl type'int' id'x' stray'y')");
  EXPECT_EQ(whole("int (x;"), "(decl type'int' (group lparen'(' id'x' unclosed''))");
  EXPECT_EQ(whole("int f(int a;"), "(decl type'int' (func id'f' (params lparen'(' (param type'int' id'a') unclosed'')))");
  EXPECT_EQ(whole("int a[3;"), "(decl type'int' (array id'a' (bounds num'3' unclosed'')))");
  EXPECT_EQ(whole(") int x;"), "stray')' (decl type'int' id'x')");
  EXPECT_EQ(whole("x;"), "(err (decl id'x'))");
  EXPECT_EQ(whole("int x }"), "(decl type'int' id'x' unclosed'') stray'}'");
  EXPECT_EQ(parse("int x"), "(decl type'int' id'x' unclosed'')");
  EXPECT_EQ(whole("void f(void) { a;"), "(fndef type'void' (func id'f' (params lparen'(' (param type'void'))) (block (stmt id'a') unclosed''))");
}

// 6.7.2.1: a struct or union specifier is its keyword, a tag, and members in braces, the tag or the
// members absent; a member declaration is a declaration (EXAMPLE p17, and 6.7.2.3 EXAMPLE 1).
TEST(C99, StructsAndUnions) {
  EXPECT_EQ(whole("struct s { int a; char *b; } x;"),
            "(decl (struct skw'struct' id's' (members (decl type'int' id'a') (decl type'char' (ptr star'*' id'b')))) id'x')");
  EXPECT_EQ(whole("union u { int i; float f; };"), "(decl (struct skw'union' id'u' (members (decl type'int' id'i') (decl type'float' id'f'))))");
  EXPECT_EQ(whole("struct s x;"), "(decl (struct skw'struct' id's') id'x')");
  EXPECT_EQ(whole("struct s;"), "(decl (struct skw'struct' id's'))");
  EXPECT_EQ(whole("struct { int a, b; } p;"), "(decl (struct skw'struct' (members (decl type'int' id'a' comma',' id'b'))) id'p')");
  EXPECT_EQ(whole("struct { int *p, a[3], (*f)(int); } x;"),
            "(decl (struct skw'struct' (members (decl type'int' (ptr star'*' id'p') comma',' (array id'a' (bounds num'3')) comma',' "
            "(func (group lparen'(' (ptr star'*' id'f')) (params lparen'(' (param type'int')))))) id'x')");
  EXPECT_EQ(whole("struct o { struct i { int a; } in; union { int b; } u; } v;"),
            "(decl (struct skw'struct' id'o' (members (decl (struct skw'struct' id'i' (members (decl type'int' id'a'))) id'in') "
            "(decl (struct skw'union' (members (decl type'int' id'b'))) id'u'))) id'v')");
  EXPECT_EQ(whole("static const struct s *p;"), "(decl storage'static' qual'const' (struct skw'struct' id's') (ptr star'*' id'p'))");
  EXPECT_EQ(whole("struct s { int n; double d[]; };"),
            "(decl (struct skw'struct' id's' (members (decl type'int' id'n') (decl type'double' (array id'd' (bounds))))))");
  EXPECT_EQ(whole("struct tnode { int count; struct tnode *left, *right; }; struct tnode s, *sp;"),
            "(decl (struct skw'struct' id'tnode' (members (decl type'int' id'count') (decl (struct skw'struct' id'tnode') (ptr star'*' id'left') "
            "comma',' (ptr star'*' id'right'))))) (decl (struct skw'struct' id'tnode') id's' comma',' (ptr star'*' id'sp'))");
}

// 6.7.2: a struct, union or enum specifier stands wherever a type specifier does.
TEST(C99, TagSpecifiersAreTypeSpecifiers) {
  EXPECT_EQ(whole("void f(struct s *p, union u b);"),
            "(decl type'void' (func id'f' (params lparen'(' (param (struct skw'struct' id's') (ptr star'*' id'p')) (param (struct skw'union' id'u') id'b'))))");
  EXPECT_EQ(whole("void f(int (struct s *));"),
            "(decl type'void' (func id'f' (params lparen'(' (param type'int' (func (params lparen'(' (param (struct skw'struct' id's') (ptr star'*'))))))))");
  EXPECT_EQ(whole("struct s f(enum e x) { }"),
            "(fndef (struct skw'struct' id's') (func id'f' (params lparen'(' (param (enum ekw'enum' id'e') id'x'))) (block))");
  EXPECT_EQ(parse("struct s { int a; } x; x.a = 1;"),
            "(decl (struct skw'struct' id's' (members (decl type'int' id'a'))) id'x') (stmt (bin (member id'x' acc'.' id'a') op'=' num'1'))");
  EXPECT_EQ(whole("typedef struct { int a; } S; S s;"),
            "(decl typedef'typedef' (struct skw'struct' (members (decl type'int' id'a'))) id'S') (decl (tname id'S') id's')");
  EXPECT_EQ(whole("unsigned x; union u y; enum e z;"),
            "(decl type'unsigned' id'x') (decl (struct skw'union' id'u') id'y') (decl (enum ekw'enum' id'e') id'z')");
  EXPECT_EQ(parse("structure; enumerate; unions;"), "(stmt id'structure') (stmt id'enumerate') (stmt id'unions')");
}

// 6.7.2.1: a bit-field is a declarator, which may be absent, a colon and a constant-expression.
TEST(C99, BitFields) {
  EXPECT_EQ(whole("struct { unsigned a : 3, : 0, b : 1; int : 4; } f;"),
            "(decl (struct skw'struct' (members (decl type'unsigned' (bitf id'a' colon':' num'3') comma',' (bitf colon':' num'0') comma',' "
            "(bitf id'b' colon':' num'1')) (decl type'int' (bitf colon':' num'4')))) id'f')");
  EXPECT_EQ(whole("struct { int a : N + 1; } x;"),
            "(decl (struct skw'struct' (members (decl type'int' (bitf id'a' colon':' (bin id'N' op'+' num'1'))))) id'x')");
  EXPECT_EQ(whole("struct { int a : b ? 1 : 2; } x;"),
            "(decl (struct skw'struct' (members (decl type'int' (bitf id'a' colon':' (cond id'b' q'?' num'1' colon':' num'2'))))) id'x')");
  EXPECT_EQ(whole("struct { int *p : 1; } x;"), "(decl (struct skw'struct' (members (decl type'int' (bitf (ptr star'*' id'p') colon':' num'1')))) id'x')");
}

// 6.7.2.2: an enum specifier is its keyword, a tag, and enumerators in braces, with commas between and
// one allowed after the last; an enumerator may be given a value (EXAMPLE p5).
TEST(C99, Enumerations) {
  EXPECT_EQ(whole("enum color { red, green, blue } c;"), "(decl (enum ekw'enum' id'color' (enums id'red' comma',' id'green' comma',' id'blue')) id'c')");
  EXPECT_EQ(whole("enum e { a = 1, b, c = a + 2, };"),
            "(decl (enum ekw'enum' id'e' (enums (enumr id'a' eq'=' num'1') comma',' id'b' comma',' (enumr id'c' eq'=' (bin id'a' op'+' num'2')) comma',')))");
  EXPECT_EQ(whole("enum e x;"), "(decl (enum ekw'enum' id'e') id'x')");
  EXPECT_EQ(whole("enum { A } x;"), "(decl (enum ekw'enum' (enums id'A')) id'x')");
  EXPECT_EQ(whole("enum { A = 1, B = A ? 2 : 3 };"),
            "(decl (enum ekw'enum' (enums (enumr id'A' eq'=' num'1') comma',' (enumr id'B' eq'=' (cond id'A' q'?' num'2' colon':' num'3')))))");
  EXPECT_EQ(parse("enum hue { chartreuse, burgundy, claret=20, winedark }; enum hue col, *cp; col = claret; cp = &col;"),
            "(decl (enum ekw'enum' id'hue' (enums id'chartreuse' comma',' id'burgundy' comma',' (enumr id'claret' eq'=' num'20') comma',' id'winedark'))) "
            "(decl (enum ekw'enum' id'hue') id'col' comma',' (ptr star'*' id'cp')) (stmt (bin id'col' op'=' id'claret')) (stmt (bin id'cp' op'=' (unary pre'&' "
            "id'col')))");
}

// 6.2.3: members and tags have name spaces of their own, so a member or a tag named as a typedef name
// leaves it a typedef name; an enumeration constant is an ordinary identifier, and hides one (6.2.1p4).
TEST(C99, NameSpacesOfMembersAndTags) {
  EXPECT_EQ(whole("typedef int T; struct s { int T; } x; T y;"),
            "(decl typedef'typedef' type'int' id'T') (decl (struct skw'struct' id's' (members (decl type'int' id'T'))) id'x') (decl (tname id'T') id'y')");
  EXPECT_EQ(whole("typedef int T; struct { int *T, (T), (*U)(T); } x; T y;"),
            "(decl typedef'typedef' type'int' id'T') (decl (struct skw'struct' (members (decl type'int' (ptr star'*' id'T') comma',' (group lparen'(' id'T') "
            "comma',' (func (group lparen'(' (ptr star'*' id'U')) (params lparen'(' (param (tname id'T'))))))) id'x') (decl (tname id'T') id'y')");
  EXPECT_EQ(
      whole("typedef int T; struct { T T; T : 2; } x; T y;"),
      "(decl typedef'typedef' type'int' id'T') (decl (struct skw'struct' (members (decl (tname id'T') id'T') (decl (tname id'T') (bitf colon':' num'2')))) "
      "id'x') (decl (tname id'T') id'y')");
  EXPECT_EQ(whole("typedef int T; struct T { T a; } t; enum T { B } u; T y;"),
            "(decl typedef'typedef' type'int' id'T') (decl (struct skw'struct' id'T' (members (decl (tname id'T') id'a'))) id't') "
            "(decl (enum ekw'enum' id'T' (enums id'B')) id'u') (decl (tname id'T') id'y')");
  EXPECT_EQ(parse("typedef int T; { enum { T }; T * x; } T y;"),
            "(decl typedef'typedef' type'int' id'T') (block (decl (enum ekw'enum' (enums id'T'))) (stmt (bin id'T' op'*' id'x'))) (decl (tname id'T') id'y')");
  EXPECT_EQ(whole("typedef struct tnode TNODE; struct tnode { int count; TNODE *left, *right; }; TNODE s, *sp;"),
            "(decl typedef'typedef' (struct skw'struct' id'tnode') id'TNODE') (decl (struct skw'struct' id'tnode' (members (decl type'int' id'count') "
            "(decl (tname id'TNODE') (ptr star'*' id'left') comma',' (ptr star'*' id'right'))))) (decl (tname id'TNODE') id's' comma',' (ptr star'*' id'sp'))");
}

// What 6.7.2.1 and 6.7.2.2 do not allow, in error nodes and leaves, and the declaration goes on.
TEST(C99, TagSpecifierErrors) {
  EXPECT_EQ(whole("struct { } x;"), "(decl (struct skw'struct' (err (members))) id'x')");
  EXPECT_EQ(whole("struct;"), "(decl (struct skw'struct' mname''))");
  EXPECT_EQ(whole("struct { int a } x;"), "(decl (struct skw'struct' (members (decl type'int' id'a' unclosed''))) id'x')");
  EXPECT_EQ(whole("struct { int a; 3; } x;"), "(decl (struct skw'struct' (members (decl type'int' id'a') stray'3;')) id'x')");
  EXPECT_EQ(whole("struct { x; } y;"), "(decl (struct skw'struct' (members (err (decl id'x')))) id'y')");
  EXPECT_EQ(whole("struct { int a : ; } x;"), "(decl (struct skw'struct' (members (decl type'int' (bitf id'a' colon':' miss'')))) id'x')");
  EXPECT_EQ(whole("struct { int a;"), "(decl (struct skw'struct' (members (decl type'int' id'a') unclosed'')) trunc'' unclosed'')");
  EXPECT_EQ(whole("enum e {} x;"), "(decl (enum ekw'enum' id'e' (err (enums))) id'x')");
  EXPECT_EQ(whole("enum;"), "(decl (enum ekw'enum' mname''))");
  EXPECT_EQ(whole("enum { a b } x;"), "(decl (enum ekw'enum' (enums (err id'a' stray'b'))) id'x')");
  EXPECT_EQ(whole("enum { , } x;"), "(decl (enum ekw'enum' (enums mname'' comma',')) id'x')");
  EXPECT_EQ(whole("enum { a = } x;"), "(decl (enum ekw'enum' (enums (enumr id'a' eq'=' miss''))) id'x')");
  EXPECT_EQ(whole("enum { a;"), "(decl (enum ekw'enum' (enums id'a' unclosed'')))");
}

}  // namespace
