//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

#pragma once

// The design, section 6: nodes are fixed-size records in one array, linked by index. A leaf's extent is
// its text; an interior node's extent runs from its first token to its last. Literal tokens and trivia
// are stored nowhere.

#include <cstdint>
#include <string_view>
#include <vector>

#include "parsetree/core.h"

namespace parsetree {

struct Node {
  std::uint16_t kind;
  std::uint16_t flags;
  std::uint32_t offset;
  std::uint32_t length;
  std::uint32_t parent;
  std::uint32_t first_child;
  std::uint32_t next_sibling;
};
static_assert(sizeof(Node) == 24, "the design, section 6: 24 bytes a node");

// The kind of the root, which no plugin's enumeration uses: the whole input, holding the top-level nodes.
inline constexpr std::uint16_t root_kind = 0xFFFFu;

// The node was made by leaf: it has text and no children. Without it a node is interior, even with none.
inline constexpr std::uint16_t flag_leaf = 1u;

// The tree belongs to the caller, who may reuse it: reset() keeps the array's capacity.
class Tree {
 public:
  // The root alone, over the whole source. The source is the caller's and must outlive the tree.
  void reset(std::string_view source) {
    _source = source;
    _nodes.clear();
    _nodes.push_back(Node{root_kind, 0, 0, static_cast<std::uint32_t>(source.size()), none, none, none});
  }

  std::string_view source() const { return _source; }
  std::uint32_t root() const { return 0; }
  std::uint32_t size() const { return static_cast<std::uint32_t>(_nodes.size()); }
  const Node& operator[](std::uint32_t index) const { return _nodes[index]; }
  std::string_view text(std::uint32_t index) const { return _source.substr(_nodes[index].offset, _nodes[index].length); }
  bool is_leaf(std::uint32_t index) const { return (_nodes[index].flags & flag_leaf) != 0; }

 private:
  friend class TreeBuilder;

  std::string_view _source;
  std::vector<Node> _nodes;
};

// The sink that builds a tree from the engine's events; literal tokens and trivia it ignores. While a
// node is open, its length field holds the index of its last child, so appending a child is one step
// and the builder needs no stack of its own: the open nodes are the chain of parents.
class TreeBuilder {
 public:
  // Resets the tree to the source. A tree holds at most node_limit nodes, its root included.
  TreeBuilder(Tree& tree, std::string_view source, std::uint32_t node_limit) : _tree(tree), _limit(node_limit) {
    tree.reset(source);
    tree._nodes[0].length = none;
  }

  void open(std::uint16_t kind, std::uint32_t at) {
    const std::uint32_t n = append(kind, 0, at, none);
    if (n != none) _open = n;
  }

  // A close with only the root open is ignored: the balance check is what keeps a plugin from it.
  void close(std::uint32_t at) {
    if (_open != 0) pop(at);
  }

  void leaf(std::uint16_t kind, std::uint32_t from, std::uint32_t to) { append(kind, flag_leaf, from, to - from); }
  void literal(std::uint32_t, std::uint32_t) {}
  void trivia(std::uint32_t, std::uint32_t) {}

  // The node limit is reached: the engine stops.
  bool full() const { return _full; }

  // Closes what the parse left open at the given position, and restores the root's extent.
  void finish(std::uint32_t at) {
    while (_open != 0) pop(at);
    _tree._nodes[0].length = static_cast<std::uint32_t>(_tree._source.size());
  }

 private:
  void pop(std::uint32_t at) {
    Node& node = _tree._nodes[_open];
    node.length = at > node.offset ? at - node.offset : 0;
    _open = node.parent;
  }

  std::uint32_t append(std::uint16_t kind, std::uint16_t flags, std::uint32_t offset, std::uint32_t length) {
    if (_full) return none;
    if (_tree._nodes.size() >= _limit) {
      _full = true;
      return none;
    }
    const auto n = static_cast<std::uint32_t>(_tree._nodes.size());
    _tree._nodes.push_back(Node{kind, flags, offset, length, _open, none, none});
    Node& parent = _tree._nodes[_open];
    if (parent.length == none) {
      parent.first_child = n;
    } else {
      _tree._nodes[parent.length].next_sibling = n;
    }
    parent.length = n;
    return n;
  }

  Tree& _tree;
  std::uint32_t _limit;
  std::uint32_t _open = 0;
  bool _full = false;
};

}  // namespace parsetree
