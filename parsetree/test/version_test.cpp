//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// The rule on versions (CONTRIBUTING.md, "Tags and releases"): the tag, project(parsetree VERSION)
// and the version header are one number.

#include "parsetree/version.h"

#include <gtest/gtest.h>

#include <string>

TEST(Version, IsTheProjectsNumber) { EXPECT_STREQ(parsetree::version, PARSETREE_EXPECTED_VERSION); }

TEST(Version, TheStringIsItsThreeNumbers) {
  const auto joined =
      std::to_string(parsetree::version_major) + "." + std::to_string(parsetree::version_minor) + "." + std::to_string(parsetree::version_patch);
  EXPECT_EQ(std::string(parsetree::version), joined);
}
