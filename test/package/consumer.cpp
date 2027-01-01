//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// Built against the installed package: the version in its headers is the one the caller names.
#include <cstdio>
#include <cstring>

#include "parsetree/version.h"

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  std::printf("consumer built against parsetree %s\n", parsetree::version);
  return std::strcmp(parsetree::version, argv[1]) == 0 ? 0 : 1;
}
