//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

#pragma once

// What parsetree-bench measures, for one document and one grammar: the engine alone, the engine building
// the tree, and the writer writing it back, each the least time of a number of rounds. It names no file
// and no clock: main.cpp, the composition root, reads the documents and hands in the clock.

#include <algorithm>
#include <cstdint>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "parsetree/parsetree.h"

namespace parsetree::bench {

struct Document {
  std::string name;
  std::string text;
};

// A monotonic clock, in nanoseconds.
using Clock = std::function<std::uint64_t()>;

struct Measurement {
  std::string name;
  std::uint64_t bytes = 0;
  std::uint64_t nodes = 0;
  // The engine's events, so that the parse into the counting sink cannot be left out.
  std::uint64_t events = 0;
  // The least time of any round, in nanoseconds: the engine into a sink that counts its events, the
  // engine building the tree, and the writer.
  std::uint64_t parse_ns = 0;
  std::uint64_t tree_ns = 0;
  std::uint64_t write_ns = 0;
  bool completed = false;
  bool round_trip = false;
};

// Millions of bytes a second; none for no time.
inline double megabytes_per_second(std::uint64_t bytes, std::uint64_t ns) { return ns == 0 ? 0.0 : static_cast<double>(bytes) * 1e3 / static_cast<double>(ns); }

// The sink that counts the engine's events and keeps nothing.
struct Count {
  std::uint64_t events = 0;
  void open(std::uint16_t, std::uint32_t) { ++events; }
  void close(std::uint32_t) { ++events; }
  void leaf(std::uint16_t, std::uint32_t, std::uint32_t) { ++events; }
  void literal(std::uint32_t, std::uint32_t) { ++events; }
  void trivia(std::uint32_t, std::uint32_t) { ++events; }
};

// Measures document with grammar G over the given rounds; fewer than one is the caller's mistake. The
// tree, the output and the workspace are reused from round to round, as a host that parses many documents
// would reuse them.
template <const auto& G>
Measurement measure(const Document& document, const Clock& now, int rounds) {
  if (rounds < 1) throw std::invalid_argument("parsetree::bench::measure: rounds must be at least 1");
  Measurement m;
  m.name = document.name;
  m.bytes = document.text.size();
  m.parse_ns = m.tree_ns = m.write_ns = std::numeric_limits<std::uint64_t>::max();
  Workspace workspace;
  Tree tree;
  std::string out;
  for (int round = 0; round < rounds; ++round) {
    Count count;
    const std::uint64_t t0 = now();
    parse<G>(document.text, workspace, count);
    const std::uint64_t t1 = now();
    const Result result = parse_tree<G>(document.text, workspace, tree);
    const std::uint64_t t2 = now();
    out.clear();
    const bool wrote = write<G>(tree, workspace, out);
    const std::uint64_t t3 = now();
    m.parse_ns = std::min(m.parse_ns, t1 - t0);
    m.tree_ns = std::min(m.tree_ns, t2 - t1);
    m.write_ns = std::min(m.write_ns, t3 - t2);
    m.events = count.events;
    m.nodes = tree.size();
    m.completed = result.completed();
    m.round_trip = wrote && out == document.text;
  }
  return m;
}

// The sum over a set of documents: bytes and times added, so the rates are over the whole set, and
// completed and round trip only if every document's is.
inline Measurement total(const std::vector<Measurement>& each) {
  Measurement all;
  all.name = "total";
  all.completed = all.round_trip = true;
  for (const auto& m : each) {
    all.bytes += m.bytes;
    all.nodes += m.nodes;
    all.events += m.events;
    all.parse_ns += m.parse_ns;
    all.tree_ns += m.tree_ns;
    all.write_ns += m.write_ns;
    all.completed = all.completed && m.completed;
    all.round_trip = all.round_trip && m.round_trip;
  }
  return all;
}

}  // namespace parsetree::bench
