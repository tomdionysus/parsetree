//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

#pragma once

// The design, section 4: a symbol table written during the parse. It maps a name to a tag, with scopes.
// The names are spans of text that outlive the table's use (the input of a parse, the tree's text of a
// write), so a declaration holds a view and no copy.

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>

namespace parsetree {

class SymbolTable {
 public:
  // Empties the table. It then holds at most limit declarations and open scopes, together.
  void reset(std::uint32_t limit) {
    _limit = limit;
    _scopes = 0;
    _entries.clear();
    if (_buckets.empty()) {
      _buckets.assign(64, nil);
    } else {
      std::fill(_buckets.begin(), _buckets.end(), nil);
    }
  }

  // Declares the name in the innermost scope, hiding any earlier declaration of it. An empty name
  // declares nothing. False when the table is full.
  bool declare(std::string_view name, std::uint64_t tag) {
    if (name.empty()) return true;
    if (_entries.size() >= _limit) return false;
    if (_entries.size() >= _buckets.size()) grow();
    const std::uint32_t h = hash(name);
    std::uint32_t& head = _buckets[h & (_buckets.size() - 1)];
    _entries.push_back(Entry{name.data(), tag, static_cast<std::uint32_t>(name.size()), h, head});
    head = static_cast<std::uint32_t>(_entries.size() - 1);
    return true;
  }

  // The tag of the name's innermost declaration, or 0 if it has none.
  std::uint64_t lookup(std::string_view name) const {
    if (name.empty() || _entries.empty()) return 0;
    const std::uint32_t h = hash(name);
    for (std::uint32_t i = _buckets[h & (_buckets.size() - 1)]; i != nil; i = _entries[i].next) {
      const Entry& e = _entries[i];
      if (e.hash == h && e.length == name.size() && std::memcmp(e.text, name.data(), name.size()) == 0) return e.tag;
    }
    return 0;
  }

  // Opens a scope. False when the table is full.
  bool push() {
    if (_entries.size() >= _limit) return false;
    _entries.push_back(Entry{nullptr, 0, 0, 0, nil});
    ++_scopes;
    return true;
  }

  // Leaves the innermost scope, with the declarations made in it. With no scope open it does nothing.
  void pop() {
    if (_scopes == 0) return;
    --_scopes;
    for (;;) {
      const Entry e = _entries.back();
      _entries.pop_back();
      if (e.text == nullptr) return;
      // The declarations leave in reverse order, so each is the head of its chain.
      _buckets[e.hash & (_buckets.size() - 1)] = e.next;
    }
  }

 private:
  static constexpr std::uint32_t nil = 0xFFFFFFFFu;

  // A declaration, or with no text the mark of a scope's start.
  struct Entry {
    const char* text;
    std::uint64_t tag;
    std::uint32_t length;
    std::uint32_t hash;
    std::uint32_t next;  // the declaration before it in its chain
  };

  // FNV-1a.
  static std::uint32_t hash(std::string_view name) {
    std::uint32_t h = 2166136261u;
    for (const char ch : name) h = (h ^ static_cast<unsigned char>(ch)) * 16777619u;
    return h;
  }

  // Doubles the chains and links the declarations again in the order they were made, which keeps each
  // chain innermost first.
  void grow() {
    _buckets.assign(_buckets.size() * 2, nil);
    for (std::uint32_t i = 0; i < _entries.size(); ++i) {
      Entry& e = _entries[i];
      if (e.text == nullptr) continue;
      std::uint32_t& head = _buckets[e.hash & (_buckets.size() - 1)];
      e.next = head;
      head = i;
    }
  }

  std::uint32_t _limit = 0;
  std::uint32_t _scopes = 0;
  std::vector<Entry> _entries;
  std::vector<std::uint32_t> _buckets;
};

}  // namespace parsetree
