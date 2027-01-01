//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// Built against the installed package: the version in its headers is the one the caller names, and an
// installed plugin parses and writes back.
#include <cstdio>
#include <cstring>
#include <string>

#include "parsetree/parsetree.h"
#include "parsetree/plugins/json.h"
#include "parsetree/version.h"

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  std::printf("consumer built against parsetree %s\n", parsetree::version);
  if (std::strcmp(parsetree::version, argv[1]) != 0) return 1;
  parsetree::Workspace ws;
  parsetree::Tree tree;
  const char* input = "{\"a\": [1, 2]}";
  if (!parsetree::parse_tree<parsetree::plugins::json::grammar>(input, ws, tree).completed()) return 1;
  std::string out;
  return parsetree::write<parsetree::plugins::json::grammar>(tree, ws, out) && out == input ? 0 : 1;
}
