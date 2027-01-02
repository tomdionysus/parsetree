//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// The state kinds, outcomes and moves of the design, sections 3 and 4, each on a grammar made for it.

#include "parsetree/engine.h"

#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "parsetree/parsetree.h"
#include "parsetree/tree.h"

namespace {

using namespace parsetree;

enum class K : std::uint16_t { a, b, c, word, rest, len, missing, cut, stray };

}  // namespace

template <>
struct parsetree::KindNames<K> {
  static constexpr std::array<std::string_view, 9> names{"a", "b", "c", "word", "rest", "len", "missing", "cut", "stray"};
};

namespace {

// Records every event as text, so a test states the events it expects.
struct Recorder {
  std::string out;
  void open(std::uint16_t k, std::uint32_t at) { out += "open" + std::to_string(k) + "@" + std::to_string(at) + " "; }
  void close(std::uint32_t at) { out += "close@" + std::to_string(at) + " "; }
  void leaf(std::uint16_t k, std::uint32_t b, std::uint32_t e) { out += "leaf" + std::to_string(k) + "[" + std::to_string(b) + "," + std::to_string(e) + ") "; }
  void literal(std::uint32_t b, std::uint32_t e) { out += "lit[" + std::to_string(b) + "," + std::to_string(e) + ") "; }
  void trivia(std::uint32_t b, std::uint32_t e) { out += "triv[" + std::to_string(b) + "," + std::to_string(e) + ") "; }
  void wrap(std::uint16_t k, std::uint32_t n) { out += "wrap" + std::to_string(k) + "#" + std::to_string(n) + " "; }
};

// Longest key, the return to it, no_match and end.
namespace longest {
struct Keys;
struct Rest;
struct Keys : Match {
  static constexpr auto rule = match(on("a") >> leaf(K::a) >> go<Rest>(), on("abc") >> leaf(K::b) >> go<Rest>(), no_match >> go<Rest>(), end >> stop());
};
struct Rest : Until {
  static constexpr auto rule = until(end >> leaf(K::rest) >> stop());
};
inline constexpr auto grammar = parsetree::grammar<K, Keys, Rest>();
}  // namespace longest

std::string events(std::string_view input) {
  Workspace ws;
  Recorder r;
  const Result res = parse<longest::grammar>(input, ws, r);
  EXPECT_TRUE(res.completed());
  return r.out;
}

TEST(Match, TakesTheLongestKey) { EXPECT_EQ(events("abcd"), "leaf1[0,3) leaf4[3,4) "); }

TEST(Match, ReturnsToTheLongestKeyPassedWhenTheWalkFallsOff) { EXPECT_EQ(events("abx"), "leaf0[0,1) leaf4[1,3) "); }

TEST(Match, NoMatchConsumesNothing) { EXPECT_EQ(events("xyz"), "leaf4[0,3) "); }

TEST(Match, EndOfInputIsNotNoMatch) { EXPECT_EQ(events(""), ""); }

// The end outcome means the cursor is at the end of input. A walk that runs out of input partway through
// a key is a no_match: there are bytes left, and it consumed none of them.
namespace prefix {
struct Keys;
struct Rest;
struct Keys : Match {
  static constexpr auto rule = match(on("abc") >> leaf(K::b) >> stop(), no_match >> go<Rest>(), end >> leaf(K::a) >> stop());
};
struct Rest : Until {
  static constexpr auto rule = until(end >> leaf(K::rest) >> stop());
};
inline constexpr auto grammar = parsetree::grammar<K, Keys, Rest>();
}  // namespace prefix

TEST(Match, AWalkThatRunsOutPartwayThroughAKeyIsNoMatch) {
  Recorder r;
  Workspace ws;
  parse<prefix::grammar>("ab", ws, r);
  EXPECT_EQ(r.out, "leaf4[0,2) ");
}

// A byte that is a whole key: the walk always takes a key there, so a no_match says the next byte is not
// it, though other keys are longer (the design, section 8). Span's no_match would otherwise close a cycle.
namespace sure {
struct Keys;
struct Other;
struct Keys : Match {
  static constexpr auto rule = match(on("x") >> leaf(K::a) >> go<Keys>(), on("yy") >> leaf(K::b) >> go<Keys>(), no_match >> go<Other>(), end >> stop());
};
struct Other : Span {
  static constexpr auto rule = span(~bytes("x"), matched >> leaf(K::stray) >> go<Keys>(), no_match >> go<Keys>(), end >> stop());
};
inline constexpr auto grammar = parsetree::grammar<K, Keys, Other>();
}  // namespace sure

TEST(Match, ANoMatchSaysTheNextByteIsNoWholeKey) {
  Recorder r;
  Workspace ws;
  EXPECT_TRUE(parse<sure::grammar>("xyyzx", ws, r).completed());
  EXPECT_EQ(r.out, "leaf0[0,1) leaf1[1,3) leaf8[3,4) leaf0[4,5) ");
}

// A pattern: the longest match, the return to the longest passed, no_match, and end with the rest of the
// input as its token (the design, sections 3 and 5).
namespace patterns {
struct Word;
struct Rest;
struct Word : Pattern {
  static constexpr auto rule = pattern(either(sequence("a", zero_or_more("b"), optional(sequence("c", "d"))), sequence("[", zero_or_more("b"), "]")),
                                       matched >> leaf(K::a) >> go<Rest>(), no_match >> go<Rest>(), end >> leaf(K::cut) >> stop());
};
struct Rest : Until {
  static constexpr auto rule = until(end >> leaf(K::rest) >> stop());
};
inline constexpr auto grammar = parsetree::grammar<K, Word, Rest>();

// A pattern that may match nothing always matches.
struct Maybe : Pattern {
  static constexpr auto rule = pattern(zero_or_more(bytes("q")), matched >> leaf(K::a) >> stop(), no_match >> stop(), end >> stop());
};
inline constexpr auto maybe = parsetree::grammar<K, Maybe>();
}  // namespace patterns

template <const auto& G>
std::string events_of(std::string_view input) {
  Workspace ws;
  Recorder r;
  const Result res = parse<G>(input, ws, r);
  EXPECT_TRUE(res.completed());
  return r.out;
}

TEST(Pattern, TakesTheLongestMatch) {
  EXPECT_EQ(events_of<patterns::grammar>("abbcdx"), "leaf0[0,5) leaf4[5,6) ");
  EXPECT_EQ(events_of<patterns::grammar>("[bb]"), "leaf0[0,4) leaf4[4,4) ");
}

TEST(Pattern, ReturnsToTheLongestMatchPassedWhenTheInputFallsOff) { EXPECT_EQ(events_of<patterns::grammar>("abcx"), "leaf0[0,2) leaf4[2,4) "); }

TEST(Pattern, NoMatchConsumesNothing) {
  EXPECT_EQ(events_of<patterns::grammar>("x"), "leaf4[0,1) ");
  EXPECT_EQ(events_of<patterns::grammar>("[bbx"), "leaf4[0,4) ");
}

TEST(Pattern, AMatchCutOffByTheEndOfInputIsEndWithTheRestAsItsToken) {
  EXPECT_EQ(events_of<patterns::grammar>("[bb"), "leaf7[0,3) ");
  EXPECT_EQ(events_of<patterns::grammar>(""), "leaf7[0,0) ");
}

TEST(Pattern, APatternThatMayMatchNothingAlwaysMatches) {
  EXPECT_EQ(events_of<patterns::maybe>("qqx"), "leaf0[0,2) ");
  EXPECT_EQ(events_of<patterns::maybe>("x"), "leaf0[0,0) ");
  EXPECT_EQ(events_of<patterns::maybe>(""), "leaf0[0,0) ");
}

// Until with an escape, span, take by a captured register, a skip rule, call and ret. Like every grammar,
// it passes the checks: a count, or its absence, is a leaf, and a ")" with nothing open is a leaf of its
// own, since only Inner, which is called after an open, closes.
namespace kinds {
inline constexpr SkipRule spaces = skip(bytes(" "), comment("/*", "*/"));
struct Top;
struct Inner;
struct Str;
struct Len;
struct Colon;
struct Bytes;
struct Word;
struct Top : Match {
  static constexpr auto skip = spaces;
  static constexpr auto rule = match(on("\"") >> call<Str, Top>(), on("#") >> call<Len, Top>(), on("(") >> open(K::c) >> call<Inner, Top>(),
                                     on(")") >> leaf(K::stray) >> go<Top>(), no_match >> call<Word, Top>(), end >> stop());
};
struct Inner : Match {
  static constexpr auto skip = spaces;
  static constexpr auto rule = match(on("\"") >> call<Str, Inner>(), on("#") >> call<Len, Inner>(), on("(") >> open(K::c) >> call<Inner, Inner>(),
                                     on(")") >> close() >> ret(), no_match >> call<Word, Inner>(), end >> stop());
};
struct Str : Until {
  static constexpr int escape = '\\';
  static constexpr auto rule = until(on("\"") >> leaf(K::a) >> ret(), end >> leaf(K::rest) >> stop());
};
struct Len : Span {
  static constexpr auto rule =
      span(range('0', '9'), matched >> capture(reg(0)) >> leaf(K::len) >> go<Colon>(), no_match >> leaf(K::missing) >> ret(), end >> leaf(K::cut) >> stop());
};
struct Colon : Match {
  static constexpr auto rule = match(on(":") >> go<Bytes>(), no_match >> leaf(K::missing) >> ret(), end >> leaf(K::cut) >> stop());
};
struct Bytes : Take {
  static constexpr auto rule = take(reg(0), done >> leaf(K::b) >> ret(), end >> leaf(K::rest) >> stop());
};
struct Word : Span {
  static constexpr auto rule = span(~bytes(" ()\"#"), matched >> leaf(K::word) >> ret(), no_match >> stop(), end >> stop());
};
inline constexpr auto grammar = parsetree::grammar<K, Top, Inner, Str, Len, Colon, Bytes, Word>();
}  // namespace kinds

std::string run(std::string_view input, Result* result = nullptr, Limits limits = {}) {
  Workspace ws(limits);
  Recorder r;
  const Result res = parse<kinds::grammar>(input, ws, r);
  if (result != nullptr) *result = res;
  return r.out;
}

TEST(Until, TheContentIsTheTokenAndTheTerminatorALiteral) { EXPECT_EQ(run("\"ab\""), "lit[0,1) leaf0[1,3) lit[3,4) "); }

TEST(Until, AnEscapedTerminatorIsContent) { EXPECT_EQ(run("\"a\\\"b\""), "lit[0,1) leaf0[1,5) lit[5,6) "); }

TEST(Until, EndConsumesToTheEndOfInput) { EXPECT_EQ(run("\"abc"), "lit[0,1) leaf4[1,4) "); }

TEST(Take, ConsumesTheCountCapturedInARegister) { EXPECT_EQ(run("#3:a\"(x"), "lit[0,1) leaf5[1,2) lit[2,3) leaf1[3,6) leaf3[6,7) "); }

TEST(Take, EndConsumesWhatRemains) { EXPECT_EQ(run("#9:ab"), "lit[0,1) leaf5[1,2) lit[2,3) leaf4[3,5) "); }

TEST(Skip, SpacesAndCommentsAreTrivia) { EXPECT_EQ(run("  /* c */ x /* open"), "triv[0,10) leaf3[10,11) triv[11,19) "); }

TEST(Call, OpensNestAndReturnToTheCaller) {
  EXPECT_EQ(run("(a(b))"), "open2@0 lit[0,1) leaf3[1,2) open2@2 lit[2,3) leaf3[3,4) lit[4,5) close@5 lit[5,6) close@6 ");
}

// Frame and global registers (the design, section 3): f takes as many bytes as the frame register holds,
// g as many as the global one. A digit sets both; "[" opens a node and calls with the frame register 2.
namespace frames {
struct Top;
struct Body;
struct TakeF;
struct TakeG;
struct Top : Match {
  static constexpr auto rule =
      match(on("1") >> leaf(K::len) >> set(frame(0), 1) >> set(reg(0), 1) >> go<Top>(), on("[") >> open(K::c) >> set(frame(0), 2) >> call<Body, Top>(),
            on("f") >> call<TakeF, Top>(), on("g") >> call<TakeG, Top>(), no_match >> stop(), end >> stop());
};
struct Body : Match {
  static constexpr auto rule =
      match(on("3") >> leaf(K::len) >> set(frame(0), 3) >> set(reg(0), 3) >> go<Body>(), on("[") >> open(K::c) >> call<Body, Body>(),
            on("f") >> call<TakeF, Body>(), on("g") >> call<TakeG, Body>(), on("]") >> close() >> ret(), no_match >> stop(), end >> stop());
};
struct TakeF : Take {
  static constexpr auto rule = take(frame(0), done >> leaf(K::a) >> ret(), end >> leaf(K::rest) >> stop());
};
struct TakeG : Take {
  static constexpr auto rule = take(reg(0), done >> leaf(K::b) >> ret(), end >> leaf(K::cut) >> stop());
};
inline constexpr auto grammar = parsetree::grammar<K, Top, Body, TakeF, TakeG>();
}  // namespace frames

std::string framed(std::string_view input) {
  Workspace ws;
  Recorder r;
  EXPECT_TRUE(parse<frames::grammar>(input, ws, r).completed());
  return r.out;
}

TEST(Registers, ACallsActionsSetTheFrameOfTheStateCalled) { EXPECT_EQ(framed("1[fxy]"), "leaf5[0,1) open2@1 lit[1,2) lit[2,3) leaf0[3,5) lit[5,6) close@6 "); }

TEST(Registers, AReturnRestoresTheCallersFrame) {
  EXPECT_EQ(framed("1[3fxyz]fq"), "leaf5[0,1) open2@1 lit[1,2) leaf5[2,3) lit[3,4) leaf0[4,7) lit[7,8) close@8 lit[8,9) leaf0[9,10) ");
}

TEST(Registers, AGlobalRegisterKeepsItsValueAcrossAReturn) {
  EXPECT_EQ(framed("1[3]gxyz"), "leaf5[0,1) open2@1 lit[1,2) leaf5[2,3) lit[3,4) close@4 lit[4,5) leaf1[5,8) ");
}

TEST(Registers, ACalledStateStartsWithItsCallersFrame) {
  // The nested call's actions set nothing, so the inner body sees the outer body's 3.
  EXPECT_EQ(framed("1[3[fxyz]]"), "leaf5[0,1) open2@1 lit[1,2) leaf5[2,3) open2@3 lit[3,4) lit[4,5) leaf0[5,8) lit[8,9) close@9 lit[9,10) close@10 ");
}

TEST(Registers, TheWriterReplaysThemToWriteTheSourceBack) {
  for (const std::string_view input : {"1[fxy]", "1[3fxyz]fq", "1[3]gxyz", "1[3[fxyz]]", "f", "[[[fxy]fxy]g]g"}) {
    Workspace ws;
    Tree tree;
    parse_tree<frames::grammar>(input, ws, tree);
    std::string out;
    EXPECT_TRUE(write<frames::grammar>(tree, ws, out)) << input;
    EXPECT_EQ(out, input);
  }
}

// Compare (the design, section 3): a register against a constant or a register, consuming nothing. Here
// the separator after a number depends on it: ":" after a number under 5, "=" after any other.
namespace compared {
struct Num;
struct Against;
struct Colon;
struct Equals;
struct Num : Span {
  static constexpr auto rule =
      span(range('0', '9'), matched >> leaf(K::word) >> capture(reg(0)) >> go<Against>(), no_match >> leaf(K::cut) >> stop(), end >> leaf(K::cut) >> stop());
};
struct Against : Compare {
  static constexpr auto rule = compare(reg(0), 5u, less >> go<Colon>(), equal >> go<Equals>(), greater >> go<Equals>());
};
struct Colon : Match {
  static constexpr auto rule = match(on(":") >> go<Num>(), no_match >> leaf(K::missing) >> stop(), end >> leaf(K::missing) >> stop());
};
struct Equals : Match {
  static constexpr auto rule = match(on("=") >> go<Num>(), no_match >> leaf(K::missing) >> stop(), end >> leaf(K::missing) >> stop());
};
inline constexpr auto grammar = parsetree::grammar<K, Num, Against, Colon, Equals>();
}  // namespace compared

// The same, with the second of two numbers as what the first is compared with; each outcome leaves an
// empty leaf of its own kind.
namespace two {
struct First;
struct Comma;
struct Second;
struct Order;
struct First : Span {
  static constexpr auto rule =
      span(range('0', '9'), matched >> leaf(K::word) >> capture(reg(0)) >> go<Comma>(), no_match >> leaf(K::cut) >> stop(), end >> leaf(K::cut) >> stop());
};
struct Comma : Match {
  static constexpr auto rule = match(on(",") >> go<Second>(), no_match >> leaf(K::missing) >> stop(), end >> leaf(K::missing) >> stop());
};
struct Second : Span {
  static constexpr auto rule =
      span(range('0', '9'), matched >> leaf(K::word) >> capture(reg(1)) >> go<Order>(), no_match >> leaf(K::cut) >> stop(), end >> leaf(K::cut) >> stop());
};
struct Order : Compare {
  static constexpr auto rule = compare(reg(0), reg(1), less >> leaf(K::a) >> stop(), equal >> leaf(K::b) >> stop(), greater >> leaf(K::c) >> stop());
};
inline constexpr auto grammar = parsetree::grammar<K, First, Comma, Second, Order>();
}  // namespace two

template <const auto& G>
std::string recorded(std::string_view input) {
  Workspace ws;
  Recorder r;
  EXPECT_TRUE(parse<G>(input, ws, r).completed());
  return r.out;
}

TEST(Compare, ARegisterAgainstAConstant) {
  EXPECT_EQ(recorded<compared::grammar>("4:5=6="), "leaf3[0,1) lit[1,2) leaf3[2,3) lit[3,4) leaf3[4,5) lit[5,6) leaf7[6,6) ");
  EXPECT_EQ(recorded<compared::grammar>("4="), "leaf3[0,1) leaf6[1,1) ");
  EXPECT_EQ(recorded<compared::grammar>("12:"), "leaf3[0,2) leaf6[2,2) ");
}

TEST(Compare, ARegisterAgainstARegister) {
  EXPECT_EQ(recorded<two::grammar>("3,5"), "leaf3[0,1) lit[1,2) leaf3[2,3) leaf0[3,3) ");
  EXPECT_EQ(recorded<two::grammar>("5,5"), "leaf3[0,1) lit[1,2) leaf3[2,3) leaf1[3,3) ");
  EXPECT_EQ(recorded<two::grammar>("10,9"), "leaf3[0,2) lit[2,3) leaf3[3,4) leaf2[4,4) ");
}

TEST(Compare, TheWriterDecidesItFromTheRegistersItReplays) {
  // The separators are in no leaf: only the replayed register says which to write.
  for (const std::string_view input : {"4:5=6=", "0:9=4:", "", "3,5", "5,5", "10,9"}) {
    Workspace ws;
    Tree tree;
    std::string out;
    if (input.find(',') == std::string_view::npos) {
      parse_tree<compared::grammar>(input, ws, tree);
      EXPECT_TRUE(write<compared::grammar>(tree, ws, out)) << input;
    } else {
      parse_tree<two::grammar>(input, ws, tree);
      EXPECT_TRUE(write<two::grammar>(tree, ws, out)) << input;
    }
    EXPECT_EQ(out, input);
  }
}

// Wrap (the design, section 6): sums, each "+" wrapping the two operands either side of it, so "1+2+3"
// is c(c(1 2) 3); parentheses open an a.
namespace sums {
struct Start;
struct Primary;
struct Num;
struct Outer;
struct OuterJoined;
struct Inner;
struct InnerJoined;
struct Start : Take {
  static constexpr auto rule = take(0u, done >> call<Primary, Outer>(), end >> stop());
};
struct Primary : Match {
  static constexpr auto rule = match(on("(") >> open(K::a) >> call<Primary, Inner>(), no_match >> go<Num>(), end >> go<Num>());
};
struct Num : Span {
  static constexpr auto rule =
      span(range('0', '9'), matched >> leaf(K::word) >> ret(), no_match >> leaf(K::missing) >> ret(), end >> leaf(K::missing) >> ret());
};
struct Outer : Match {
  static constexpr auto rule = match(on("+") >> call<Primary, OuterJoined>(), no_match >> leaf(K::stray) >> stop(), end >> stop());
};
struct OuterJoined : Take {
  static constexpr auto rule = take(0u, done >> wrap(K::c, 2) >> go<Outer>(), end >> stop());
};
struct Inner : Match {
  static constexpr auto rule = match(on("+") >> call<Primary, InnerJoined>(), on(")") >> close() >> ret(), no_match >> leaf(K::stray) >> close() >> ret(),
                                     end >> leaf(K::cut) >> close() >> ret());
};
struct InnerJoined : Take {
  static constexpr auto rule = take(0u, done >> wrap(K::c, 2) >> go<Inner>(), end >> stop());
};
inline constexpr auto grammar = parsetree::grammar<K, Start, Primary, Num, Outer, OuterJoined, Inner, InnerJoined>();
}  // namespace sums

// The tree below node, by the links, as kind(children...).
std::string shape(const Tree& tree, std::uint32_t node) {
  static constexpr std::array<std::string_view, 9> names{"a", "b", "c", "word", "rest", "len", "missing", "cut", "stray"};
  std::string out = node == tree.root() ? "root" : std::string(names[tree[node].kind]);
  if (tree.is_leaf(node)) return out;
  out += "(";
  for (std::uint32_t x = tree[node].first_child; x != none; x = tree[x].next_sibling) {
    if (tree[x].parent != node) return out + "BADPARENT";
    out += shape(tree, x) + (tree[x].next_sibling != none ? " " : "");
  }
  return out + ")";
}

std::string summed(std::string_view input) {
  Workspace ws;
  Tree tree;
  EXPECT_TRUE(parse_tree<sums::grammar>(input, ws, tree).completed());
  return shape(tree, tree.root());
}

TEST(Wrap, TheLastChildrenBecomeANewNodesChildren) {
  EXPECT_EQ(summed("1"), "root(word)");
  EXPECT_EQ(summed("1+2"), "root(c(word word))");
  EXPECT_EQ(summed("1+2+3"), "root(c(c(word word) word))");
}

TEST(Wrap, AChildBeforeTheWrappedOnesMayBeAnyShape) {
  EXPECT_EQ(summed("(1+2)+3"), "root(c(a(c(word word)) word))");
  EXPECT_EQ(summed("((1)+2+(3+4))+5"), "root(c(a(c(c(a(word) word) a(c(word word)))) word))");
}

TEST(Wrap, AWrappedNodeCoversItsChildren) {
  Workspace ws;
  Tree tree;
  parse_tree<sums::grammar>("(1+2)+3", ws, tree);
  const std::uint32_t c = tree[tree.root()].first_child;
  EXPECT_EQ(tree[c].offset, 0u);
  EXPECT_EQ(tree[c].length, 7u);
  EXPECT_EQ(tree[tree[c].first_child].length, 5u);
}

TEST(Wrap, IsAnEventWithItsCount) { EXPECT_EQ(recorded<sums::grammar>("1+2"), "leaf3[0,1) lit[1,2) leaf3[2,3) wrap2#2 "); }

TEST(Wrap, TakesAllTheChildrenWhenThereAreFewer) {
  Tree tree;
  TreeBuilder b(tree, "xy", 100);
  b.wrap(static_cast<std::uint16_t>(K::c), 2);
  b.leaf(static_cast<std::uint16_t>(K::word), 0, 1);
  b.wrap(static_cast<std::uint16_t>(K::a), 5);
  b.finish(2);
  // The empty c is one of the root's children, so the wrap of five takes it and the word.
  EXPECT_EQ(shape(tree, tree.root()), "root(a(c() word))");
  const std::uint32_t a = tree[tree.root()].first_child;
  EXPECT_EQ(tree[a].flags, flag_wrapped);
  EXPECT_EQ(tree[tree[a].first_child].flags, flag_wrapped);
}

TEST(Wrap, FindsTheSiblingBeforeAWrappedNode) {
  Tree tree;
  TreeBuilder b(tree, "xyz", 100);
  b.leaf(static_cast<std::uint16_t>(K::word), 0, 1);
  b.leaf(static_cast<std::uint16_t>(K::word), 1, 2);
  b.leaf(static_cast<std::uint16_t>(K::rest), 2, 3);
  b.wrap(static_cast<std::uint16_t>(K::c), 2);
  b.wrap(static_cast<std::uint16_t>(K::a), 2);
  b.finish(3);
  EXPECT_EQ(shape(tree, tree.root()), "root(a(word c(word rest)))");
  const std::uint32_t a = tree[tree.root()].first_child;
  EXPECT_EQ(tree[a].offset, 0u);
  EXPECT_EQ(tree[a].length, 3u);
}

TEST(Wrap, TheNodeLimitStopsAWrap) {
  Tree tree;
  TreeBuilder b(tree, "x", 2);
  b.leaf(static_cast<std::uint16_t>(K::word), 0, 1);
  b.wrap(static_cast<std::uint16_t>(K::c), 1);
  EXPECT_TRUE(b.full());
}

TEST(Wrap, TheWriterWritesWrappedTreesBack) {
  for (const std::string_view input : {"1", "1+2", "1+2+3", "(1+2)+3", "((1)+2+(3+4))+5", "(", "1+", "(1+2"}) {
    Workspace ws;
    Tree tree;
    parse_tree<sums::grammar>(input, ws, tree);
    std::string out;
    EXPECT_TRUE(write<sums::grammar>(tree, ws, out)) << input;
    EXPECT_EQ(out, input);
  }
}

TEST(Wrap, TheWriterRefusesAWrapOfTheWrongCount) {
  Tree tree;
  TreeBuilder b(tree, "1+2+3", 100);
  b.leaf(static_cast<std::uint16_t>(K::word), 0, 1);
  b.leaf(static_cast<std::uint16_t>(K::word), 2, 3);
  b.leaf(static_cast<std::uint16_t>(K::word), 4, 5);
  b.wrap(static_cast<std::uint16_t>(K::c), 3);
  b.finish(5);
  Workspace ws;
  std::string out;
  EXPECT_FALSE(write<sums::grammar>(tree, ws, out));
}

// A wrap counted by a register (decision 55): the number of children is the input's. Words separated by
// commas; ";" wraps those since the last one in a c, "!" wraps all the root has in an a, and a "~" is a
// child that is not counted.
namespace lists {
struct Start;
struct Item;
struct Sep;
struct Start : Match {
  static constexpr auto rule = match(on(";") >> wrap(K::c, reg(0)) >> go<Start>(), no_match >> go<Item>(), end >> stop());
};
struct Item : Span {
  static constexpr auto rule = span(range('a', 'z'), matched >> leaf(K::word) >> add(reg(0), 1) >> go<Sep>(),
                                    no_match >> leaf(K::missing) >> add(reg(0), 1) >> go<Sep>(), end >> leaf(K::missing) >> add(reg(0), 1) >> go<Sep>());
};
struct Sep : Match {
  static constexpr auto rule = match(on(",") >> go<Item>(), on(";") >> wrap(K::c, reg(0)) >> set(reg(0), 0) >> go<Start>(),
                                     on("!") >> set(reg(0), 0x100000000u) >> wrap(K::a, reg(0)) >> set(reg(0), 0) >> go<Start>(),
                                     on("~") >> leaf(K::rest) >> go<Sep>(), no_match >> leaf(K::stray) >> stop(), end >> stop());
};
inline constexpr auto grammar = parsetree::grammar<K, Start, Item, Sep>();
}  // namespace lists

// The same with the count in a frame register: "(" begins a group, itself a leaf b, and ")" wraps the
// group's children in a c. A group inside a group counts as one child of the outer.
namespace groups {
struct Start;
struct Elem;
struct Word;
struct Item;
struct Inner;
struct Outer;
struct Start : Take {
  static constexpr auto rule = take(0u, done >> set(frame(0), 0) >> call<Elem, Outer>(), end >> stop());
};
struct Elem : Match {
  static constexpr auto rule = match(on("(") >> leaf(K::b) >> add(frame(0), 1) >> go<Item>(), no_match >> go<Word>(), end >> go<Word>());
};
struct Word : Span {
  static constexpr auto rule =
      span(range('a', 'z'), matched >> leaf(K::word) >> ret(), no_match >> leaf(K::missing) >> ret(), end >> leaf(K::missing) >> ret());
};
struct Item : Take {
  static constexpr auto rule = take(0u, done >> set(frame(0), 0) >> call<Elem, Inner>(), end >> stop());
};
struct Inner : Match {
  static constexpr auto rule = match(on(",") >> add(frame(0), 1) >> go<Item>(), on(")") >> add(frame(0), 1) >> wrap(K::c, frame(0)) >> ret(),
                                     no_match >> leaf(K::stray) >> add(frame(0), 2) >> wrap(K::c, frame(0)) >> ret(),
                                     end >> leaf(K::cut) >> add(frame(0), 2) >> wrap(K::c, frame(0)) >> ret());
};
struct Outer : Match {
  static constexpr auto rule = match(on(",") >> set(frame(0), 0) >> call<Elem, Outer>(), no_match >> leaf(K::stray) >> stop(), end >> stop());
};
inline constexpr auto grammar = parsetree::grammar<K, Start, Elem, Word, Item, Inner, Outer>();
}  // namespace groups

template <const auto& G>
std::string round_trip(std::string_view input) {
  Workspace ws;
  Tree tree;
  EXPECT_TRUE(parse_tree<G>(input, ws, tree).completed()) << input;
  std::string out;
  EXPECT_TRUE(write<G>(tree, ws, out)) << input;
  EXPECT_EQ(out, input);
  return shape(tree, tree.root());
}

TEST(CountedWrap, WrapsAsManyChildrenAsTheRegisterHolds) {
  EXPECT_EQ(round_trip<lists::grammar>("x;"), "root(c(word))");
  EXPECT_EQ(round_trip<lists::grammar>("x,y,z;"), "root(c(word word word))");
  EXPECT_EQ(round_trip<lists::grammar>("x,y;z;p,q,r,s;"), "root(c(word word) c(word) c(word word word word))");
  EXPECT_EQ(round_trip<lists::grammar>("x,y"), "root(word word)");
}

TEST(CountedWrap, ACountOfNoneIsAnEmptyNode) {
  EXPECT_EQ(round_trip<lists::grammar>(";"), "root(c())");
  EXPECT_EQ(round_trip<lists::grammar>("x;;y,z;"), "root(c(word) c() c(word word))");
}

TEST(CountedWrap, AnEmptyNodeComesAfterTheLastChild) {
  Tree tree;
  TreeBuilder b(tree, "xy", 100);
  b.leaf(static_cast<std::uint16_t>(K::word), 0, 1);
  b.wrap(static_cast<std::uint16_t>(K::c), 0);
  b.leaf(static_cast<std::uint16_t>(K::word), 1, 2);
  b.finish(2);
  EXPECT_EQ(shape(tree, tree.root()), "root(word c() word)");
  const std::uint32_t c = tree[tree[tree.root()].first_child].next_sibling;
  EXPECT_EQ(tree[c].flags, flag_wrapped);
  EXPECT_EQ(tree[c].offset, 1u);
  EXPECT_EQ(tree[c].length, 0u);
}

TEST(CountedWrap, AChildThatIsNotCountedPushesAnEarlierOneOut) { EXPECT_EQ(round_trip<lists::grammar>("x,y~;"), "root(word c(word rest))"); }

TEST(CountedWrap, ACountOverThirtyTwoBitsTakesAll) {
  EXPECT_EQ(round_trip<lists::grammar>("x,y;z!"), "root(a(c(word word) word))");
  EXPECT_EQ(round_trip<lists::grammar>("x!y;"), "root(a(word) c(word))");
}

TEST(CountedWrap, IsAnEventWithTheCountTheRegisterHeld) {
  EXPECT_EQ(recorded<lists::grammar>("x,y;"), "leaf3[0,1) lit[1,2) leaf3[2,3) lit[3,4) wrap2#2 ");
  EXPECT_EQ(recorded<lists::grammar>("x!"), "leaf3[0,1) lit[1,2) wrap0#4294967295 ");
}

TEST(CountedWrap, AFrameRegisterCountsEachGroupApart) {
  EXPECT_EQ(round_trip<groups::grammar>("x"), "root(word)");
  EXPECT_EQ(round_trip<groups::grammar>("(x,y),z"), "root(c(b word word) word)");
  EXPECT_EQ(round_trip<groups::grammar>("((x),y)"), "root(c(b c(b word) word))");
  EXPECT_EQ(round_trip<groups::grammar>("(x,(y,z),w)"), "root(c(b word c(b word word) word))");
  EXPECT_EQ(round_trip<groups::grammar>("(x,(y"), "root(c(b word c(b word cut) cut))");
}

TEST(CountedWrap, TheWriterRefusesACountTheRegisterDidNotHold) {
  // "x,y;" with the c round the second word alone: the register held two.
  Tree tree;
  TreeBuilder b(tree, "x,y;", 100);
  b.leaf(static_cast<std::uint16_t>(K::word), 0, 1);
  b.leaf(static_cast<std::uint16_t>(K::word), 2, 3);
  b.wrap(static_cast<std::uint16_t>(K::c), 1);
  b.finish(4);
  Workspace ws;
  std::string out;
  EXPECT_FALSE(write<lists::grammar>(tree, ws, out));
}

// Infix (the design, section 5): precedence climbing. An operand, then an infix state in the operand's
// frame, whose minimum is frame(0). A taken operator calls for its right operand with the minimum it sets,
// and on return the three are wrapped in a c.
namespace calc {
struct Operand;
struct Op;
struct Join;
struct Operand : Span {
  static constexpr auto rule =
      span(range('0', '9'), matched >> leaf(K::word) >> go<Op>(), no_match >> leaf(K::missing) >> go<Op>(), end >> leaf(K::missing) >> go<Op>());
};
struct Op : Infix {
  static constexpr ByteSet boundary = range('a', 'z');
  static constexpr auto rule = infix(frame(0), operators(right("=", 1), left("<", 2), left("in", 2), left("<<", 3), left("+", 4), left("-", 4), left("*", 5)),
                                     taken >> leaf(K::rest) >> precedence(frame(0)) >> call<Operand, Join>(), no_match >> ret());
};
struct Join : Take {
  static constexpr auto rule = take(0u, done >> wrap(K::c, 3) >> go<Op>(), end >> stop());
};
inline constexpr auto grammar = parsetree::grammar<K, Operand, Op, Join>();
}  // namespace calc

std::string calculated(std::string_view input, std::uint32_t* at = nullptr) {
  Workspace ws;
  Tree tree;
  const Result r = parse_tree<calc::grammar>(input, ws, tree);
  EXPECT_TRUE(r.completed());
  if (at != nullptr) *at = r.position;
  return shape(tree, tree.root());
}

TEST(Infix, AHigherPrecedenceBindsTighter) {
  EXPECT_EQ(calculated("1+2*3"), "root(c(word rest c(word rest word)))");
  EXPECT_EQ(calculated("1*2+3"), "root(c(c(word rest word) rest word))");
  EXPECT_EQ(calculated("1<2+3*4"), "root(c(word rest c(word rest c(word rest word))))");
}

TEST(Infix, LeftAssociativeOperatorsGroupFromTheLeft) {
  EXPECT_EQ(calculated("1-2-3"), "root(c(c(word rest word) rest word))");
  EXPECT_EQ(calculated("1+2-3+4"), "root(c(c(c(word rest word) rest word) rest word))");
}

TEST(Infix, RightAssociativeOperatorsGroupFromTheRight) {
  EXPECT_EQ(calculated("1=2=3"), "root(c(word rest c(word rest word)))");
  EXPECT_EQ(calculated("1=2+3=4"), "root(c(word rest c(c(word rest word) rest word)))");
}

TEST(Infix, TakesTheLongestOperator) {
  Workspace ws;
  Tree tree;
  parse_tree<calc::grammar>("1<<2<3", ws, tree);
  EXPECT_EQ(shape(tree, tree.root()), "root(c(c(word rest word) rest word))");
  const std::uint32_t inner = tree[tree[tree.root()].first_child].first_child;
  EXPECT_EQ(tree.text(tree[tree[inner].first_child].next_sibling), "<<");
}

TEST(Infix, AnOperatorEndingInTheBoundaryNeedsABreakAfterIt) {
  EXPECT_EQ(calculated("1in2"), "root(c(word rest word))");
  std::uint32_t at = 0;
  EXPECT_EQ(calculated("1inx", &at), "root(word)");
  EXPECT_EQ(at, 1u);
}

TEST(Infix, NoOperatorConsumesNothing) {
  std::uint32_t at = 0;
  EXPECT_EQ(calculated("1", &at), "root(word)");
  EXPECT_EQ(at, 1u);
  EXPECT_EQ(calculated("1?2", &at), "root(word)");
  EXPECT_EQ(at, 1u);
  EXPECT_EQ(calculated("1+", &at), "root(c(word rest missing))");
  EXPECT_EQ(at, 2u);
}

TEST(Infix, TheWriterWritesOperatorTreesBack) {
  for (const std::string_view input : {"1", "", "1+2*3", "1*2+3", "1-2-3", "1=2=3", "1=2+3=4", "1<<2<3", "1in2", "1+", "+", "1<2+3*4"}) {
    Workspace ws;
    Tree tree;
    const Result r = parse_tree<calc::grammar>(input, ws, tree);
    std::string out;
    EXPECT_TRUE(write<calc::grammar>(tree, ws, out)) << input;
    EXPECT_EQ(out, input.substr(0, r.position));
  }
}

TEST(Infix, TheWriterRefusesAnOperatorBelowTheMinimum) {
  // 1+(2-3) with left-associative + and -: the parse would group (1+2)-3, so no parse yields this tree.
  Tree tree;
  TreeBuilder b(tree, "1+2-3", 100);
  b.leaf(static_cast<std::uint16_t>(K::word), 0, 1);
  b.leaf(static_cast<std::uint16_t>(K::rest), 1, 2);
  b.leaf(static_cast<std::uint16_t>(K::word), 2, 3);
  b.leaf(static_cast<std::uint16_t>(K::rest), 3, 4);
  b.leaf(static_cast<std::uint16_t>(K::word), 4, 5);
  b.wrap(static_cast<std::uint16_t>(K::c), 3);
  b.wrap(static_cast<std::uint16_t>(K::c), 3);
  b.finish(5);
  Workspace ws;
  std::string out;
  EXPECT_FALSE(write<calc::grammar>(tree, ws, out));
}

TEST(Infix, TheWriterRefusesAnOperatorNotInTheTable) {
  Tree tree;
  TreeBuilder b(tree, "1%2", 100);
  b.leaf(static_cast<std::uint16_t>(K::word), 0, 1);
  b.leaf(static_cast<std::uint16_t>(K::rest), 1, 2);
  b.leaf(static_cast<std::uint16_t>(K::word), 2, 3);
  b.wrap(static_cast<std::uint16_t>(K::c), 3);
  b.finish(3);
  Workspace ws;
  std::string out;
  EXPECT_FALSE(write<calc::grammar>(tree, ws, out));
}

// Symbol tables (the design, section 4). "!x" declares x with tag 1 and "#x" with tag 2, "?x" looks x
// up, and "{" and "}" open and leave a scope. After a lookup comes an empty leaf that says what it found:
// a for no declaration, b for tag 1, c for tag 2.
namespace scoped {
struct Top;
struct One;
struct Two;
struct Use;
struct Found;
struct Top : Match {
  static constexpr auto rule =
      match(on("!") >> go<One>(), on("#") >> go<Two>(), on("?") >> go<Use>(), on("{") >> leaf(K::rest) >> scope_push(table(0)) >> go<Top>(),
            on("}") >> leaf(K::stray) >> scope_pop(table(0)) >> go<Top>(), no_match >> leaf(K::missing) >> stop(), end >> stop());
};
struct One : Span {
  static constexpr std::uint32_t min = 0;
  static constexpr auto rule = span(range('a', 'z'), matched >> leaf(K::len) >> declare(table(0), 1) >> go<Top>(), no_match >> stop(), end >> stop());
};
struct Two : Span {
  static constexpr std::uint32_t min = 0;
  static constexpr auto rule = span(range('a', 'z'), matched >> leaf(K::cut) >> declare(table(0), 2) >> go<Top>(), no_match >> stop(), end >> stop());
};
struct Use : Span {
  static constexpr std::uint32_t min = 0;
  static constexpr auto rule = span(range('a', 'z'), matched >> leaf(K::word) >> lookup(table(0), reg(0)) >> go<Found>(), no_match >> stop(), end >> stop());
};
struct Found : Compare {
  static constexpr auto rule = compare(reg(0), 1u, less >> leaf(K::a) >> go<Top>(), equal >> leaf(K::b) >> go<Top>(), greater >> leaf(K::c) >> go<Top>());
};
inline constexpr auto grammar = parsetree::grammar<K, Top, One, Two, Use, Found>();
}  // namespace scoped

// Two tables, and a tag from a register: "=5" sets the tag, "!x" declares x with it in table 0, "^x"
// declares x with 7 in table 1, "?x" looks x up in table 0 and "~x" in table 1. The empty leaf after a
// lookup is a for a tag under 2, b for 2 and c for more.
namespace tabled {
struct Top;
struct Tag;
struct Zero;
struct One;
struct UseZero;
struct UseOne;
struct Found;
struct Top : Match {
  static constexpr auto rule = match(on("=") >> go<Tag>(), on("!") >> go<Zero>(), on("^") >> go<One>(), on("?") >> go<UseZero>(), on("~") >> go<UseOne>(),
                                     no_match >> leaf(K::missing) >> stop(), end >> stop());
};
struct Tag : Span {
  static constexpr std::uint32_t min = 0;
  static constexpr auto rule = span(range('0', '9'), matched >> leaf(K::len) >> capture(reg(1)) >> go<Top>(), no_match >> stop(), end >> stop());
};
struct Zero : Span {
  static constexpr std::uint32_t min = 0;
  static constexpr auto rule = span(range('a', 'z'), matched >> leaf(K::cut) >> declare(table(0), reg(1)) >> go<Top>(), no_match >> stop(), end >> stop());
};
struct One : Span {
  static constexpr std::uint32_t min = 0;
  static constexpr auto rule = span(range('a', 'z'), matched >> leaf(K::rest) >> declare(table(1), 7) >> go<Top>(), no_match >> stop(), end >> stop());
};
struct UseZero : Span {
  static constexpr std::uint32_t min = 0;
  static constexpr auto rule = span(range('a', 'z'), matched >> leaf(K::word) >> lookup(table(0), reg(0)) >> go<Found>(), no_match >> stop(), end >> stop());
};
struct UseOne : Span {
  static constexpr std::uint32_t min = 0;
  static constexpr auto rule = span(range('a', 'z'), matched >> leaf(K::stray) >> lookup(table(1), reg(0)) >> go<Found>(), no_match >> stop(), end >> stop());
};
struct Found : Compare {
  static constexpr auto rule = compare(reg(0), 2u, less >> leaf(K::a) >> go<Top>(), equal >> leaf(K::b) >> go<Top>(), greater >> leaf(K::c) >> go<Top>());
};
inline constexpr auto grammar = parsetree::grammar<K, Top, Tag, Zero, One, UseZero, UseOne, Found>();
}  // namespace tabled

template <const auto& G>
std::string shaped(std::string_view input) {
  Workspace ws;
  Tree tree;
  EXPECT_TRUE(parse_tree<G>(input, ws, tree).completed());
  return shape(tree, tree.root());
}

// The lowercase name numbered i, each different.
std::string name_of(std::uint32_t i) {
  std::string out;
  do {
    out += static_cast<char>('a' + i % 26);
    i /= 26;
  } while (i != 0);
  return out + "q";
}

TEST(Symbols, ADeclaredNameLooksUpAsItsTagAndAnyOtherAsNone) {
  EXPECT_EQ(shaped<scoped::grammar>("?x!x?x?y"), "root(word a len word b word a)");
  EXPECT_EQ(shaped<scoped::grammar>("#x?x"), "root(cut word c)");
  EXPECT_EQ(shaped<scoped::grammar>("!ab?a?abc?ab"), "root(len word a word a word b)");
}

TEST(Symbols, ADeclarationHidesAnEarlierOneOfTheName) {
  EXPECT_EQ(shaped<scoped::grammar>("!x#x?x"), "root(len cut word c)");
  EXPECT_EQ(shaped<scoped::grammar>("!x{#x?x}?x"), "root(len rest cut word c stray word b)");
}

TEST(Symbols, LeavingAScopeForgetsWhatWasDeclaredInIt) {
  EXPECT_EQ(shaped<scoped::grammar>("{!x?x}?x"), "root(rest len word b stray word a)");
  EXPECT_EQ(shaped<scoped::grammar>("!x{{#x}?x}?x"), "root(len rest rest cut stray word b stray word b)");
}

TEST(Symbols, LeavingWithNoScopeOpenDoesNothing) {
  EXPECT_EQ(shaped<scoped::grammar>("!x}?x"), "root(len stray word b)");
  EXPECT_EQ(shaped<scoped::grammar>("}{!x}}?x"), "root(stray rest len stray stray word a)");
}

TEST(Symbols, AnEmptyTextDeclaresNothingAndLooksUpAsNone) { EXPECT_EQ(shaped<scoped::grammar>("!?"), "root(len word a)"); }

TEST(Symbols, ATagMayComeFromARegister) {
  EXPECT_EQ(shaped<tabled::grammar>("=2!x?x"), "root(len cut word b)");
  EXPECT_EQ(shaped<tabled::grammar>("=5!x?x=2!y?y?x"), "root(len cut word c len cut word b word c)");
  EXPECT_EQ(shaped<tabled::grammar>("!x?x"), "root(cut word a)");
}

TEST(Symbols, TablesAreApart) {
  EXPECT_EQ(shaped<tabled::grammar>("^x?x~x"), "root(rest word a stray c)");
  EXPECT_EQ(shaped<tabled::grammar>("=2!x~x?x"), "root(len cut stray a word b)");
}

TEST(Symbols, ManyNamesInAScopeComeAndGo) {
  // More names than the table starts with room for, declared in a scope over an x that one of them hides.
  std::string input = "!x{#x";
  std::string expected = "root(len rest cut";
  for (std::uint32_t i = 0; i < 300; ++i) {
    input += "!" + name_of(i);
    expected += " len";
  }
  for (std::uint32_t i = 0; i < 300; i += 37) {
    input += "?" + name_of(i);
    expected += " word b";
  }
  input += "?x}?x?" + name_of(5) + "?" + name_of(299);
  expected += " word c stray word b word a word a)";
  EXPECT_EQ(shaped<scoped::grammar>(input), expected);
}

TEST(Symbols, AWorkspaceUsedAgainStartsWithEmptyTables) {
  Workspace ws;
  Tree tree;
  parse_tree<scoped::grammar>("{!x?x", ws, tree);
  EXPECT_EQ(shape(tree, tree.root()), "root(rest len word b)");
  Tree second;
  parse_tree<scoped::grammar>("?x}!y?y", ws, second);
  EXPECT_EQ(shape(second, second.root()), "root(word a stray len word b)");
}

TEST(Symbols, TheWriterReplaysTheTables) {
  for (const std::string_view input :
       {"", "?x!x?x?y", "#x?x", "!ab?a?abc?ab", "!x#x?x", "!x{#x?x}?x", "{!x?x}?x", "!x{{#x}?x}?x", "!x}?x", "}{!x}}?x", "!?", "{!x{#x?x}?x}?x"}) {
    Workspace ws;
    Tree tree;
    parse_tree<scoped::grammar>(input, ws, tree);
    std::string out;
    EXPECT_TRUE(write<scoped::grammar>(tree, ws, out)) << input;
    EXPECT_EQ(out, input);
  }
  for (const std::string_view input : {"=2!x?x", "=5!x?x=2!y?y?x", "!x?x", "^x?x~x", "=2!x~x?x"}) {
    Workspace ws;
    Tree tree;
    parse_tree<tabled::grammar>(input, ws, tree);
    std::string out;
    EXPECT_TRUE(write<tabled::grammar>(tree, ws, out)) << input;
    EXPECT_EQ(out, input);
  }
}

TEST(Symbols, TheWriterRefusesATreeWhoseLookupWouldFindOtherwise) {
  // "!x?y" with the leaf that says y was found with tag 1: the parse finds no y.
  Tree tree;
  TreeBuilder b(tree, "!x?y", 100);
  b.leaf(static_cast<std::uint16_t>(K::len), 1, 2);
  b.leaf(static_cast<std::uint16_t>(K::word), 3, 4);
  b.leaf(static_cast<std::uint16_t>(K::b), 4, 4);
  b.finish(4);
  Workspace ws;
  std::string out;
  EXPECT_FALSE(write<scoped::grammar>(tree, ws, out));
}

TEST(Limits, TheSymbolLimitStopsTheParseAndSaysWhere) {
  Limits limits;
  limits.symbols = 2;
  Workspace ws(limits);
  Recorder r;
  const Result declared = parse<scoped::grammar>("!a!b!c!d", ws, r);
  EXPECT_EQ(declared.status, Status::stopped_at_limit);
  EXPECT_EQ(declared.limit, Limit::symbols);
  EXPECT_EQ(declared.position, 6u);
  // An open scope counts as a declaration does, and leaving it makes room again.
  Recorder s;
  const Result scopes = parse<scoped::grammar>("{!a}{!b}{{{", ws, s);
  EXPECT_EQ(scopes.limit, Limit::symbols);
  EXPECT_EQ(scopes.position, 11u);
}

TEST(Limits, AZeroSymbolLimitIsTheCallersMistake) {
  Limits limits;
  limits.symbols = 0;
  EXPECT_THROW(Workspace{limits}, std::invalid_argument);
}

TEST(Limits, TheReturnDepthStopsTheParseAndSaysWhere) {
  Result res;
  Limits limits;
  limits.return_depth = 2;
  run("(((", &res, limits);
  EXPECT_EQ(res.status, Status::stopped_at_limit);
  EXPECT_EQ(res.limit, Limit::return_depth);
  EXPECT_EQ(res.position, 3u);
}

TEST(Limits, AZeroLimitIsTheCallersMistake) {
  Limits limits;
  limits.return_depth = 0;
  EXPECT_THROW(Workspace{limits}, std::invalid_argument);
  limits = Limits{};
  limits.nodes = 0;
  EXPECT_THROW(Workspace{limits}, std::invalid_argument);
}

TEST(Limits, ABufferOver4GiBIsTheCallersMistake) {
  const char byte = 0;
  Workspace ws;
  Recorder r;
  // The engine refuses it before reading a byte.
  EXPECT_THROW(parse<kinds::grammar>(std::string_view(&byte, 0x100000000ull), ws, r), std::invalid_argument);
}

TEST(Limits, TheNodeLimitStopsTheParse) {
  Workspace ws;
  Tree tree;
  const std::string_view input = "a b c d";
  TreeBuilder builder(tree, input, 3);
  const Result res = parse<kinds::grammar>(input, ws, builder);
  EXPECT_EQ(res.limit, Limit::nodes);
  EXPECT_EQ(tree.size(), 3u);
}

}  // namespace
