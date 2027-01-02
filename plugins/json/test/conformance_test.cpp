//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// Each plugin against its format's own suite (the design, section 11). The suites are test data, fetched
// into the build tree by tools/ci.sh fetch and never copied into the repository; a suite that has not been
// fetched is skipped, and says so.
//
// JSONTestSuite (MIT licence, Nicolas Seriot), test_parsing: a y_ file is JSON and must give a tree with
// no error node; an n_ file is not, and must give one, or stop at a limit; an i_ file may be either. Each
// that completes must write back byte for byte.

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "parsetree/parsetree.h"
#include "parsetree/plugins/json.h"

namespace {

namespace json = parsetree::plugins::json;

TEST(Conformance, JsonTestSuite) {
  const std::filesystem::path dir = std::filesystem::path(PARSETREE_FETCHED_DIR) / "JSONTestSuite" / "test_parsing";
  if (!std::filesystem::is_directory(dir)) GTEST_SKIP() << dir << " is not fetched: run tools/ci.sh fetch";
  int files = 0;
  for (const auto& entry : std::filesystem::directory_iterator(dir)) {
    const std::string name = entry.path().filename().string();
    if (entry.path().extension() != ".json") continue;
    std::ifstream in(entry.path(), std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    parsetree::Workspace ws;
    parsetree::Tree tree;
    const parsetree::Result res = parsetree::parse_tree<json::grammar>(text, ws, tree);
    bool error = false;
    for (std::uint32_t n = 1; n < tree.size(); ++n) error = error || static_cast<json::Kind>(tree[n].kind) >= json::Kind::error;
    ++files;
    if (name[0] == 'y') {
      EXPECT_TRUE(res.completed()) << name;
      EXPECT_FALSE(error) << name;
    }
    if (name[0] == 'n') {
      EXPECT_TRUE(error || !res.completed()) << name;
    }
    if (!res.completed()) continue;
    std::string out;
    EXPECT_TRUE(parsetree::write<json::grammar>(tree, ws, out)) << name;
    EXPECT_EQ(out, text) << name;
  }
  EXPECT_EQ(files, 318);
}

}  // namespace
