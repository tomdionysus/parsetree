//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

#pragma once

// The header a program includes: the tree, the limits and the engine, with a plugin of its choice.

#include <string_view>

#include "parsetree/core.h"
#include "parsetree/engine.h"
#include "parsetree/limits.h"
#include "parsetree/tree.h"
#include "parsetree/version.h"
#include "parsetree/writer.h"

namespace parsetree {

// Parses input with grammar G into tree, which the source must outlive. What the parse leaves open is
// closed where it stopped; the node limit is the workspace's.
template <const auto& G>
Result parse_tree(std::string_view input, Workspace& workspace, Tree& tree) {
  TreeBuilder builder(tree, input, workspace.limits().nodes);
  const Result result = parse<G>(input, workspace, builder);
  builder.finish(result.position);
  return result;
}

}  // namespace parsetree
