//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// The tree of the design, section 6, built from events as the engine sends them.

#include "parsetree/tree.h"

#include <gtest/gtest.h>

namespace {

using namespace parsetree;

TEST(Tree, TheRootCoversTheWholeSourceAndHoldsTheTopLevelNodes) {
  Tree tree;
  const std::string_view source = "[a,b]";
  TreeBuilder b(tree, source, 100);
  b.open(1, 0);
  b.leaf(2, 1, 2);
  b.leaf(2, 3, 4);
  b.close(5);
  b.finish(5);

  ASSERT_EQ(tree.size(), 4u);
  EXPECT_EQ(tree[0].kind, root_kind);
  EXPECT_EQ(tree.text(0), "[a,b]");
  EXPECT_EQ(tree[0].first_child, 1u);
  EXPECT_EQ(tree[1].parent, 0u);
  EXPECT_EQ(tree.text(1), "[a,b]");
  EXPECT_FALSE(tree.is_leaf(1));
  EXPECT_EQ(tree[1].first_child, 2u);
  EXPECT_EQ(tree[2].next_sibling, 3u);
  EXPECT_EQ(tree[3].next_sibling, none);
  EXPECT_TRUE(tree.is_leaf(2));
  EXPECT_EQ(tree.text(2), "a");
  EXPECT_EQ(tree.text(3), "b");
  EXPECT_EQ(tree[3].parent, 1u);
}

TEST(Tree, AnInteriorNodeWithNoChildrenIsNotALeaf) {
  Tree tree;
  TreeBuilder b(tree, "{}", 100);
  b.open(1, 0);
  b.close(2);
  b.finish(2);
  EXPECT_FALSE(tree.is_leaf(1));
  EXPECT_EQ(tree[1].first_child, none);
  EXPECT_EQ(tree.text(1), "{}");
}

TEST(Tree, FinishClosesWhatTheParseLeftOpen) {
  Tree tree;
  TreeBuilder b(tree, "[[a", 100);
  b.open(1, 0);
  b.open(1, 1);
  b.leaf(2, 2, 3);
  b.finish(3);
  EXPECT_EQ(tree.text(1), "[[a");
  EXPECT_EQ(tree.text(2), "[a");
  EXPECT_EQ(tree.text(0), "[[a");
}

TEST(Tree, ACloseWithOnlyTheRootOpenIsIgnored) {
  Tree tree;
  TreeBuilder b(tree, "]", 100);
  b.close(1);
  b.finish(1);
  EXPECT_EQ(tree.size(), 1u);
  EXPECT_EQ(tree.text(0), "]");
}

TEST(Tree, TheNodeLimitCountsTheRoot) {
  Tree tree;
  TreeBuilder b(tree, "abc", 2);
  b.leaf(2, 0, 1);
  EXPECT_FALSE(b.full());
  b.leaf(2, 1, 2);
  EXPECT_TRUE(b.full());
  EXPECT_EQ(tree.size(), 2u);
}

TEST(Tree, AResetTreeHoldsOnlyTheRoot) {
  Tree tree;
  {
    TreeBuilder b(tree, "ab", 100);
    b.leaf(2, 0, 2);
    b.finish(2);
  }
  TreeBuilder b(tree, "xyz", 100);
  b.finish(0);
  EXPECT_EQ(tree.size(), 1u);
  EXPECT_EQ(tree[0].first_child, none);
  EXPECT_EQ(tree.text(0), "xyz");
}

}  // namespace
