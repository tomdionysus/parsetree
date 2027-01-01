//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// parsetree-bench: throughput per plugin over a set of files (the design, section 13). The composition
// root: it reads the files, owns the clock, and prints. Each file's plugin is chosen by its extension.
//
//   parsetree-bench [--rounds N] FILE...

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "bench/measure.h"
#include "parsetree/plugins/json.h"

namespace {

using parsetree::bench::Measurement;

void print(const Measurement& m) {
  using parsetree::bench::megabytes_per_second;
  std::printf("%-40s %12llu %10llu %10.1f %10.1f %10.1f  %s\n", m.name.c_str(), static_cast<unsigned long long>(m.bytes),
              static_cast<unsigned long long>(m.nodes), megabytes_per_second(m.bytes, m.parse_ns), megabytes_per_second(m.bytes, m.tree_ns),
              megabytes_per_second(m.bytes, m.write_ns),
              !m.completed   ? "stopped at a limit"
              : m.round_trip ? "round trip"
                             : "ROUND TRIP FAILED");
}

}  // namespace

int main(int argc, char** argv) {
  int rounds = 20;
  std::vector<std::string> paths;
  for (int i = 1; i < argc; ++i) {
    const std::string_view arg = argv[i];
    if (arg == "--rounds" && i + 1 < argc) {
      rounds = std::atoi(argv[++i]);
    } else {
      paths.emplace_back(arg);
    }
  }
  if (paths.empty() || rounds < 1) {
    std::fprintf(stderr, "usage: parsetree-bench [--rounds N] FILE...\n");
    return 2;
  }

  const parsetree::bench::Clock now = [] {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
  };

  std::printf("%-40s %12s %10s %10s %10s %10s\n", "file", "bytes", "nodes", "parse MB/s", "tree MB/s", "write MB/s");
  std::vector<Measurement> all;
  int failed = 0;
  for (const auto& path : paths) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
      std::fprintf(stderr, "parsetree-bench: cannot read %s\n", path.c_str());
      ++failed;
      continue;
    }
    parsetree::bench::Document document{path.substr(path.find_last_of('/') + 1),
                                        std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>())};
    if (path.size() < 5 || path.compare(path.size() - 5, 5, ".json") != 0) {
      std::fprintf(stderr, "parsetree-bench: no plugin for %s\n", path.c_str());
      ++failed;
      continue;
    }
    all.push_back(parsetree::bench::measure<parsetree::plugins::json::grammar>(document, now, rounds));
    print(all.back());
    if (all.back().completed && !all.back().round_trip) ++failed;
  }
  if (all.size() > 1) print(parsetree::bench::total(all));
  return failed == 0 ? 0 : 1;
}
