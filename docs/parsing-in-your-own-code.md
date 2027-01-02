# Parsing in your own code

parsetree is a set of headers, so there is nothing to link. A grammar is a
`constexpr` value. It can come from a shipped plugin, or it can live in your
own source, in the same translation unit as the code that uses it. Either way
the compiler builds the parser for that grammar alone. The code on this page
comes from `parsetree/test/docs_test.cpp`, which compiles and runs it.

## Getting the headers

Install parsetree with CMake, then:

```cmake
find_package(parsetree CONFIG REQUIRED COMPONENTS json)    # the plugins used, by name; none if none
target_link_libraries(app PRIVATE parsetree::parsetree)    # the library
target_link_libraries(app PRIVATE parsetree::json)         # a shipped plugin, if used
```

Each shipped plugin is a target and an install component of its own, so only
the ones named need be installed: `cmake --install build --component core`
installs the library alone, and `--component json` adds that plugin.
`find_package` fails when a component it was asked for is not installed.

From a source tree added with `add_subdirectory`, the same target names work.
`test/package/` checks this against an installed copy: it parses and writes back
with the installed JSON plugin. The library needs C++20.

## A grammar of your own

Write the states in your own code, as
[writing a plugin](writing-a-plugin.md) describes. A grammar does not have to
be in a plugin header. One that lives in your own code is written the same way,
and the compiler checks it the same way:

```cpp
#include "parsetree/parsetree.h"
#include "parsetree/plugin.h"

enum class Kind : std::uint16_t { setting, name, value, error };
template <>
struct parsetree::KindNames<Kind> { static constexpr std::array<std::string_view, 4> names{...}; };

struct Line : parsetree::Match { ... };
// ...
inline constexpr auto grammar = parsetree::grammar<Kind, Line, Name, Equals, Value, Junk>();
```

[`examples/settings.h`](examples/settings.h) is a complete one. A shipped
plugin is used the same way: `parsetree::plugins::json::grammar`, from
`parsetree/plugins/json.h`.

## Parsing into a tree

```cpp
parsetree::Workspace ws;                 // default limits
parsetree::Tree tree;
const parsetree::Result r = parsetree::parse_tree<grammar>(input, ws, tree);
```

- `input` is a `std::string_view`. The tree points into it and copies no text,
  so the input must outlive the tree.
- `r.completed()` is true when the parse finished. Bad input still completes: it
  gives error nodes, not a failure.
- Otherwise `r.status` is `Status::stopped_at_limit`, and `r.limit` says which
  limit stopped it. `r.position` is where the parse stopped.

### Reading the tree

| Call | Gives |
| --- | --- |
| `tree.root()` | The root's index. Its kind is `parsetree::root_kind` (0xFFFF) |
| `tree[i]` | A `Node`: `kind`, `flags`, `offset`, `length`, `parent`, `first_child`, `next_sibling` |
| `tree.text(i)` | The node's text, a view into the input |
| `tree.is_leaf(i)` | Whether it is a leaf |
| `tree.size()` | How many nodes there are |
| `tree.source()` | The input the tree was parsed from |

An index with no node is `parsetree::none`. Walking a node's children:

```cpp
for (std::uint32_t c = tree[node].first_child; c != parsetree::none; c = tree[c].next_sibling)
  use(tree[c].kind, tree.text(c));
```

`kind` is a `std::uint16_t`, so compare it with
`static_cast<std::uint16_t>(Kind::name)`. The names are in
`parsetree::KindNames<Kind>::names`.

Given `"# a comment\nname = parsetree\nverbose\nempty =\n!!! junk\n"`, the
example grammar gives this tree. The test checks it.

```
root
  setting: name "name", value "parsetree"
  setting: name "verbose"
  setting: name "empty", value ""
  setting: error "!!! junk"
```

## Parsing into a sink of your own

A tree is not always needed. `parse<G>` sends each event to a sink, and builds
nothing:

```cpp
std::uint16_t k(Kind kind) { return static_cast<std::uint16_t>(kind); }

struct Names {
  std::string_view source;
  std::vector<std::string_view> names;
  std::uint32_t settings = 0;

  void open(std::uint16_t kind, std::uint32_t at) { if (kind == k(Kind::setting)) ++settings; }
  void close(std::uint32_t at) {}
  void leaf(std::uint16_t kind, std::uint32_t from, std::uint32_t to) {
    if (kind == k(Kind::name)) names.push_back(source.substr(from, to - from));
  }
  void literal(std::uint32_t from, std::uint32_t to) {}   // text the grammar fixes, such as "="
  void trivia(std::uint32_t from, std::uint32_t to) {}    // what a skip read
  bool full() const { return false; }                     // optional: true stops the parse
  // void wrap(std::uint16_t kind, std::uint32_t count);  // needed only if the grammar wraps
};

parsetree::Workspace ws;
Names sink{input};
const parsetree::Result r = parsetree::parse<grammar>(input, ws, sink);
```

- Positions are byte offsets into the input.
- Events arrive in input order.
- The `leaf`, `literal` and `trivia` events tile the input: they cover every
  byte once, in order.
- When `full()` returns true, the parse stops with `Limit::nodes`.
- A grammar that uses `wrap` sends `wrap(kind, count)`: the open node's last
  `count` children, or all it has if fewer, become the children of a new node.
  A count of 0 is an empty node after the last child.
  A sink for such a grammar must have the method; the build says so if not.
- In the tree, follow the links (`first_child`, `next_sibling`), not the array:
  the records are in the order the events made them, so a wrapped node (flag
  `flag_wrapped`) comes after its children.
- The tree builder is itself a sink like this one (`TreeBuilder` in
  `parsetree/tree.h`).

## Writing back

```cpp
std::string out;
const bool ok = parsetree::write<grammar>(tree, ws, out);   // out has append(const char*, size_t)
```

- For a tree that `parse_tree` built, `out` is the input, byte for byte.
- Text the grammar fixes, such as `=` or a JSON bracket, comes from the grammar.
  A leaf's text and the trivia come from the tree's source.
- `write` returns false for a tree the grammar could not have given.

**What is not there yet.** The tree is the caller's, but the `Tree` type gives
read-only access: `tree[i]` is a `const Node&`. To change a tree, copy it into a
structure of your own, or build a new one with `TreeBuilder`, which has the
sink's `open`, `leaf` and `close`, then `finish`. A node's text is an offset
and a length into the tree's source, so text that was not in the input must be
put into a buffer that becomes the source. The writer finds trivia by running
the grammar's skips over the source, from the end of the previous leaf. For a
tree that `parse_tree` built, that gives the input back exactly, and the tests
check it. For a changed tree, what the writer produces is not designed or
tested yet.

## The workspace and its limits

```cpp
parsetree::Workspace ws{parsetree::Limits{.return_depth = 256, .nodes = 1'000'000}};
```

- `return_depth` (default 4096) is how deep `call` may nest. Input nested deeper
  stops the parse with `Limit::return_depth`, rather than overflowing the stack.
  The writer uses it too.
- `nodes` (default 0xFFFFFFFE) caps the tree's size. It is the `full()` of the
  tree builder.
- `symbols` (default 1048576) is how many declarations and open scopes,
  together, one of a plugin's symbol tables may hold. A parse that needs more
  stops with `Limit::symbols`. It matters only for a plugin that uses symbol
  tables.
- A limit of zero is a caller's mistake, and throws `std::invalid_argument`.
- The workspace holds the return stack and the symbol tables. Reuse one workspace across parses, to
  avoid allocating each time.

## Errors

| Cause | Result |
| --- | --- |
| Bad input | Error nodes in the tree. Never an exception |
| A bad grammar | A compile error, naming the reason (see [writing a plugin](writing-a-plugin.md)) |
| A caller's mistake: a zero limit, an input over 4 GiB | `std::invalid_argument` |

## What the library does not do

The library names nothing outside the process. It does no file reading, no
threads, no clock and no global state. Reading a file into a buffer is the
caller's work, and so is deciding what to do with a tree. No demo program ships
yet.
