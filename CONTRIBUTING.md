# Contributing to Parsetree

The design is `TODO/2027-01-01-design.md`. What is decided is under "Decisions" in
`TODO/ACTIVE.md`; a decision there is not reopened without the maintainer.

## What the library is, and is not

- **Header-only.** The library and the plugins are headers under `parsetree/` and
  `plugins/`. No `.cpp` file belongs to either; a test fails if one appears.
- **Generic.** The engine knows no language. Anything a language needs is a state
  kind or a table that every plugin may use, never a special case for one.
  Nothing under `parsetree/`, its tests included, names a language or includes a
  plugin; a test fails if it does.
- **A language is a directory.** Each plugin is `plugins/<name>/`: its header,
  its tests, its test data and its fuzz target, with a CMake target
  (`parsetree::<name>`) and an install component of its own. The library installs
  alone, and a consumer installs and links only the plugins it names. No list of
  languages is kept outside `plugins/`.
- **A plugin is configuration, not code.** It is a compiled header of states,
  tables and node kinds. It has no hooks and runs nothing of its own.
- **Fast first.** Performance is the primary design concern. A change on the hot
  path comes with a measurement, before and after.
- **Lossless.** The tree's leaves tile the source exactly. Writing a tree that was
  not edited gives back the source byte for byte.

## Inversion of control

The library takes what it works on through its arguments: a buffer, a workspace,
limits and a sink. It allocates nothing and names no file, clock, thread, process,
console or environment. The demos under `tools/` are the composition roots: they
read the file, own the memory and print. `parsetree/test/ioc_check_test.cpp`
enforces this over every library and plugin header.

The domain is not abstracted: values, tables and the engine are plain templates and
plain data, with no interface that would have one implementation for ever.

## Errors

- Bad input is never an exception. It yields error nodes, and the parse carries on.
- A bad configuration is a compile error.
- A caller's mistake (a limit of zero, a workspace too small to start) throws
  `std::invalid_argument`.
- Everything is bounded by limits the caller passes: depth, nodes, bytes.

## Style

`.clang-format` is Google style with a column limit of 160. Beyond it:

- C++20, no compiler extensions. Headers are `.h` and start with the header block,
  then `#pragma once`.
- `snake_case` for functions, variables, files and constants; `PascalCase` for
  types; `_member` for private members.
- Namespaces are `parsetree` and `parsetree::<subsystem>`, closed with
  `}  // namespace x`.
- Every source file opens with the header block; every `CMakeLists.txt` and script
  opens with the same block under `#`:

  ```
  //
  // Parsetree - Structured Text to Trees and Back
  //
  // Copyright (C) 2027 Tom Cully <mail@tomcully.com>
  // Licensed under the MIT License - see LICENSE
  //
  ```

- Comments say why, and what a reader could not see from the code. They name no
  dates, people, hosts or addresses. No emoji anywhere.
- Code for one vendor's processor sits behind a portable form that every build can
  use, and is chosen by measurement.

`tools/ci.sh check` verifies the header block and the format.

## Tests

- GoogleTest, one binary, `parsetree_tests`, run directly. No test in another
  language.
- A test comes from the design or from the format's standard, never from what the
  code happens to do today. It says which clause it tests.
- Every plugin has expected trees, a byte-exact round trip, the tiling audit, its
  conformance suite, edit tests and a fuzz target.
- A configuration that must not compile has a compile-fail test.
- Test data under `plugins/<name>/test/data/` is kept byte for byte, with its origin
  and licence recorded in `plugins/test-data.md`. It is neither formatted nor given the header block.
- Warnings are errors in CI: `-Wall -Wextra -Wpedantic -Wshadow -Wconversion`.

## Commits and branches

- Work lands on `develop`. `main` takes a release at a time.
- A commit subject is a short imperative sentence under 72 characters; the body
  says why. A commit builds and passes the tests.
- Nothing about tools or assistants is added to a commit message.

## Tags and releases

The tag, `project(parsetree VERSION ...)` in `CMakeLists.txt` and the generated
`parsetree/version.h` are one number, `x.y.z`; the tag has no prefix. A test fails
if the header and the project disagree. While the version is `0.y.z`, a minor
release may change anything, and the installed package is compatible within a minor
version only.

## Privacy

Files name no person, host, address, callsign or serial number. The copyright line
and the git author are the only places a name appears.
