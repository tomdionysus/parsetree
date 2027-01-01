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

#include <cstdint>
#include <stdexcept>
#include <vector>

namespace parsetree {

enum class Status : std::uint8_t { completed, stopped_at_limit };

enum class Limit : std::uint8_t { no_limit, return_depth, nodes };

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

  // A limit of zero is the caller's mistake.
  const Limits& checked() const {
    if (return_depth == 0) throw std::invalid_argument("parsetree: the return-stack limit is zero");
    if (nodes == 0) throw std::invalid_argument("parsetree: the node limit is zero");
    return *this;
  }
};

// The engine's stacks, sized once by the limits and reused by every parse given this workspace.
class Workspace {
 public:
  explicit Workspace(const Limits& limits = {}) : _limits(limits.checked()), _returns(limits.return_depth) {}

  const Limits& limits() const { return _limits; }
  std::uint32_t* returns() { return _returns.data(); }

 private:
  Limits _limits;
  std::vector<std::uint32_t> _returns;
};

}  // namespace parsetree
