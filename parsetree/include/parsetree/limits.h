//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

#pragma once

// The design, section 9: every resource is bounded by a limit the caller passes; the result of a parse
// is a value that says whether it completed or which limit stopped it, and where; the engine allocates
// nothing of its own, and its stacks live in a workspace the caller constructs and may reuse.

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "parsetree/symbols.h"

namespace parsetree {

enum class Status : std::uint8_t { completed, stopped_at_limit };

enum class Limit : std::uint8_t { no_limit, return_depth, nodes, symbols };

struct Result {
  Status status = Status::completed;
  Limit limit = Limit::no_limit;
  // Where the parse ended: the cursor at stop, or where the limit was reached.
  std::uint32_t position = 0;

  constexpr bool completed() const { return status == Status::completed; }
  friend constexpr bool operator==(const Result&, const Result&) = default;
};

struct Limits {
  // Calls in progress at once.
  std::uint32_t return_depth = 4096;
  // Nodes in a tree, its root included.
  std::uint32_t nodes = 0xFFFFFFFEu;
  // Declarations and open scopes in one symbol table, together.
  std::uint32_t symbols = 1048576;

  // A limit of zero is the caller's mistake.
  const Limits& checked() const {
    if (return_depth == 0) throw std::invalid_argument("parsetree: the return-stack limit is zero");
    if (nodes == 0) throw std::invalid_argument("parsetree: the node limit is zero");
    if (symbols == 0) throw std::invalid_argument("parsetree: the symbol limit is zero");
    return *this;
  }
};

// The engine's stacks, sized once by the limits and reused by every parse given this workspace.
class Workspace {
 public:
  explicit Workspace(const Limits& limits = {}) : _limits(limits.checked()), _returns(limits.return_depth) {}

  const Limits& limits() const { return _limits; }
  std::uint32_t* returns() { return _returns.data(); }

  // The saved frame registers, per_frame of them at each depth the return-stack limit allows. The store
  // grows the first time a grammar with frame registers uses the workspace, and is kept.
  std::uint64_t* frames(std::uint32_t per_frame) {
    const std::size_t n = std::size_t{_limits.return_depth} * per_frame;
    if (_frames.size() < n) _frames.resize(n);
    return _frames.data();
  }

  // The grammar's symbol tables, each emptied. There are none until a grammar with tables uses the
  // workspace, and their storage is kept.
  SymbolTable* symbols(std::uint32_t tables) {
    if (_symbols.size() < tables) _symbols.resize(tables);
    for (std::uint32_t i = 0; i < tables; ++i) _symbols[i].reset(_limits.symbols);
    return _symbols.data();
  }

 private:
  Limits _limits;
  std::vector<std::uint32_t> _returns;
  std::vector<std::uint64_t> _frames;
  std::vector<SymbolTable> _symbols;
};

}  // namespace parsetree
