//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// The guides' examples, compiled and run, so docs/writing-a-plugin.md and
// docs/parsing-in-your-own-code.md cannot drift from what the library does. What each test expects comes
// from the example grammar's own description and the design, section 7.

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "docs/examples/settings.h"
#include "parsetree/parsetree.h"

namespace {

using namespace parsetree;
namespace settings = example::settings;

std::uint16_t k(settings::Kind kind) { return static_cast<std::uint16_t>(kind); }

// The children of a node, as (kind, text) pairs.
std::vector<std::pair<std::uint16_t, std::string_view>> children(const Tree& tree, std::uint32_t node) {
  std::vector<std::pair<std::uint16_t, std::string_view>> out;
  for (std::uint32_t c = tree[node].first_child; c != none; c = tree[c].next_sibling) out.emplace_back(tree[c].kind, tree.text(c));
  return out;
}

// A sink of one's own, from docs/parsing-in-your-own-code.md: it counts the settings and keeps their
// names, and builds no tree.
struct Names {
  std::string_view source;
  std::vector<std::string_view> names;
  std::uint32_t settings = 0;

  void open(std::uint16_t kind, std::uint32_t) {
    if (kind == k(settings::Kind::setting)) ++settings;
  }
  void close(std::uint32_t) {}
  void leaf(std::uint16_t kind, std::uint32_t from, std::uint32_t to) {
    if (kind == k(settings::Kind::name)) names.push_back(source.substr(from, to - from));
  }
  void literal(std::uint32_t, std::uint32_t) {}
  void trivia(std::uint32_t, std::uint32_t) {}
  bool full() const { return false; }
};

// Every byte of the input is in exactly one token, in order: the design, section 7.
struct Tiling {
  std::uint32_t at = 0;
  bool ok = true;
  void token(std::uint32_t b, std::uint32_t e) {
    ok = ok && b == at && e >= b;
    at = e;
  }
  void open(std::uint16_t, std::uint32_t) {}
  void close(std::uint32_t) {}
  void leaf(std::uint16_t, std::uint32_t b, std::uint32_t e) { token(b, e); }
  void literal(std::uint32_t b, std::uint32_t e) { token(b, e); }
  void trivia(std::uint32_t b, std::uint32_t e) { token(b, e); }
  bool full() const { return false; }
};

TEST(Docs, TheSettingsExampleGivesTheTreeItsGuideDescribes) {
  const std::string_view input = "# a comment\nname = parsetree\nverbose\nempty =\n!!! junk\n";
  Workspace ws;
  Tree tree;
  const Result r = parse_tree<settings::grammar>(input, ws, tree);
  ASSERT_TRUE(r.completed());
  const auto top = children(tree, tree.root());
  ASSERT_EQ(top.size(), 4u);
  for (const auto& [kind, text] : top) EXPECT_EQ(kind, k(settings::Kind::setting)) << text;

  std::uint32_t s = tree[tree.root()].first_child;
  using V = std::vector<std::pair<std::uint16_t, std::string_view>>;
  EXPECT_EQ(children(tree, s), (V{{k(settings::Kind::name), "name"}, {k(settings::Kind::value), "parsetree"}}));
  s = tree[s].next_sibling;
  EXPECT_EQ(children(tree, s), (V{{k(settings::Kind::name), "verbose"}}));
  s = tree[s].next_sibling;
  EXPECT_EQ(children(tree, s), (V{{k(settings::Kind::name), "empty"}, {k(settings::Kind::value), ""}}));
  s = tree[s].next_sibling;
  EXPECT_EQ(children(tree, s), (V{{k(settings::Kind::error), "!!! junk"}}));
}

TEST(Docs, TheSettingsExampleTilesAndRoundTripsEveryInput) {
  for (const char* input : {"", "a", "a=", "a = 1", "a = 1\r\nb = 2\r\n", "=", "= 1", "  # only a comment", "a b = c", "!\n!\n", "a =  spaced  \n", "#\n#"}) {
    Workspace ws;
    Tiling audit;
    const Result r = parse<settings::grammar>(input, ws, audit);
    EXPECT_TRUE(audit.ok && audit.at == std::string_view(input).size() && r.position == audit.at) << input;

    Tree tree;
    parse_tree<settings::grammar>(input, ws, tree);
    std::string out;
    EXPECT_TRUE(write<settings::grammar>(tree, ws, out)) << input;
    EXPECT_EQ(out, input);
  }
}

TEST(Docs, ASinkOfOnesOwnSeesTheEventsWithNoTree) {
  const std::string_view input = "a = 1\nb\nc = 3\n";
  Workspace ws;
  Names sink{input, {}, 0};
  const Result r = parse<settings::grammar>(input, ws, sink);
  EXPECT_TRUE(r.completed());
  EXPECT_EQ(sink.settings, 3u);
  EXPECT_EQ(sink.names, (std::vector<std::string_view>{"a", "b", "c"}));
}

TEST(Docs, ANodeLimitStopsTheParseAndSaysWhere) {
  Workspace ws{Limits{.return_depth = 16, .nodes = 4}};
  Tree tree;
  const Result r = parse_tree<settings::grammar>("a = 1\nb = 2\nc = 3\n", ws, tree);
  EXPECT_FALSE(r.completed());
  EXPECT_EQ(r.status, Status::stopped_at_limit);
  EXPECT_EQ(r.limit, Limit::nodes);
}

}  // namespace
