//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// parsetree-bench's measurement (the design, section 13: throughput per plugin over a set of files),
// with a fake clock: the least time of the rounds is kept for each stage, and a rate is over the bytes.

#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

#include "bench/measure.h"
#include "parsetree/plugins/json.h"

namespace {

namespace bench = parsetree::bench;
namespace json = parsetree::plugins::json;

// Each reading of the clock is the next of the given times.
bench::Clock fake(std::vector<std::uint64_t> times) {
  auto at = std::make_shared<std::size_t>(0);
  return [times = std::move(times), at] { return times.at((*at)++); };
}

TEST(Bench, KeepsTheLeastTimeOfTheRoundsForEachStage) {
  // Two rounds, four readings each: parse, tree and write take 50, 70 and 30, then 40, 90 and 20.
  const auto m = bench::measure<json::grammar>({"a.json", "[1, {\"b\": \"c\"}]"}, fake({0, 50, 120, 150, 1000, 1040, 1130, 1150}), 2);
  EXPECT_EQ(m.name, "a.json");
  EXPECT_EQ(m.bytes, 15u);
  EXPECT_EQ(m.parse_ns, 40u);
  EXPECT_EQ(m.tree_ns, 70u);
  EXPECT_EQ(m.write_ns, 20u);
  // The root, the array, the number, the object, the member, its key and its value.
  EXPECT_EQ(m.nodes, 7u);
  EXPECT_GT(m.events, 0u);
  EXPECT_TRUE(m.completed);
  EXPECT_TRUE(m.round_trip);
}

TEST(Bench, ARateIsMillionsOfBytesASecond) {
  EXPECT_DOUBLE_EQ(bench::megabytes_per_second(1'000'000, 1'000'000'000), 1.0);
  EXPECT_DOUBLE_EQ(bench::megabytes_per_second(500, 1000), 500.0);
  EXPECT_DOUBLE_EQ(bench::megabytes_per_second(500, 0), 0.0);
}

TEST(Bench, TheTotalIsOverTheWholeSet) {
  bench::Measurement a;
  a.bytes = 100;
  a.parse_ns = 10;
  a.completed = a.round_trip = true;
  bench::Measurement b;
  b.bytes = 300;
  b.parse_ns = 30;
  b.completed = true;
  const auto all = bench::total({a, b});
  EXPECT_EQ(all.bytes, 400u);
  EXPECT_EQ(all.parse_ns, 40u);
  EXPECT_TRUE(all.completed);
  EXPECT_FALSE(all.round_trip);
}

TEST(Bench, FewerThanOneRoundIsTheCallersMistake) { EXPECT_THROW(bench::measure<json::grammar>({"a.json", "1"}, fake({}), 0), std::invalid_argument); }

}  // namespace
