# Parsetree

[![Release](https://img.shields.io/github/v/tag/tomdionysus/parsetree?sort=semver&label=release)](https://github.com/tomdionysus/parsetree/tags)
[![CI](https://github.com/tomdionysus/parsetree/actions/workflows/ci.yml/badge.svg)](https://github.com/tomdionysus/parsetree/actions/workflows/ci.yml)
[![codecov](https://codecov.io/gh/tomdionysus/parsetree/graph/badge.svg)](https://codecov.io/gh/tomdionysus/parsetree)
[![CodeQL](https://github.com/tomdionysus/parsetree/actions/workflows/codeql.yml/badge.svg)](https://github.com/tomdionysus/parsetree/actions/workflows/codeql.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Structured text to trees and back.

Parsetree is a header-only C++20 library: a fast, single-pass parser for structured
text and data. The engine knows no language. A plugin, which is a compiled
configuration and no code, describes one: a machine of named states, each of which
matches from a ternary search tree, copies until a terminator, matches a pattern or
copies for a length, and then moves to another named state. The states yield nodes
into a tree that keeps every byte of the source, can be edited, and can be written
back out.

## Status

Early, and not released. The engine, the tree, the writer and the JSON plugin are
built and tested. Of the C99 plugin, only expressions are built; the other plugins
are not started. The first release is to carry seven
plugins: JSON, INI, CSV, bencode, C99, JavaScript (ECMAScript 2022) and YAML 1.2.

Planned after those, and neither designed nor built: C beyond C99, C++, JSX,
TypeScript, TSX, Markdown, CMake, Rust, Python and Shell.

The design is [TODO/2027-01-01-design.md](TODO/2027-01-01-design.md), and the plan
is [TODO/ACTIVE.md](TODO/ACTIVE.md).

## Build and test

The library is its headers and needs nothing built. The tests need CMake 3.24, a
C++20 compiler and GoogleTest 1.14.

```sh
cmake -S . -B build -DPARSETREE_BUILD_TESTING=ON -DPARSETREE_WARNINGS_AS_ERRORS=ON
cmake --build build
./build/parsetree_tests
```

`tools/ci.sh <step>` runs one step of the hosted CI: `check`, `release`, `clang`,
`asan`, `package` or `coverage`. `tools/ci.sh fetch` puts the conformance suites
in `build/fetched`; the conformance test skips a suite that is not there.
With `-DPARSETREE_BUILD_BENCH=ON`, `parsetree-bench [--rounds N] FILE...` gives
each file's throughput: the engine alone, the engine building the tree, and the
writer.

## Use

```cmake
find_package(parsetree 0.1 CONFIG REQUIRED)
target_link_libraries(app PRIVATE parsetree::parsetree)
```

## Layout

| Path | Holds |
| --- | --- |
| `parsetree/include/parsetree/` | The library's headers |
| `plugins/<name>/` | A shipped plugin: its header under `include/parsetree/plugins/`, its tests and its test data. Each is a target and an install component of its own |
| `docs/` | [Writing a plugin](docs/writing-a-plugin.md), [parsing in your own code](docs/parsing-in-your-own-code.md), and their example |
| `parsetree/test/` | The library's own tests, which name no language. The plugins add theirs to the one binary, `parsetree_tests` |
| `plugins/<name>/test/data/` | Real files to parse, each under its own licence ([the list](plugins/test-data.md)) |
| `test/package/` | A consumer of the installed package |
| `cmake/` | The package configuration |
| `tools/` | `ci.sh` |
| `TODO/` | The design, the plan and the record |

## Licence

MIT. See [LICENSE](LICENSE).
