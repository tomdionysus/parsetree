# parsetree: the record

Newest first.

## 2027-01-02

- Symbol tables (decision 52): `symbols.h` (`SymbolTable`: a hash of the name
  chained through the declarations, a scope a marker entry), `table(i)`, the
  actions `declare` (the tag a constant or a register), `lookup`, `scope_push`
  and `scope_pop`, `Limit::symbols` and `Limits::symbols`,
  `Workspace::symbols`, the engine's and the writer's replay, the compile-fail
  case `table_over_255`, and both guides. Tests from the design's section 4: a
  declared name looks up as its tag and any other as 0; a declaration hides an
  earlier one; leaving a scope forgets its declarations and shows the hidden
  ones; a pop with no scope open does nothing; an empty text; a tag from a
  register; two tables apart; 300 names in a scope (the table grows); a
  workspace reused starts empty; round trips decided only by the lookup; the
  writer refusing a tree whose lookup would find otherwise; the limit stopping
  the parse with its position; a zero limit throwing.
  One test input of mine was wrong and was corrected, not the code: the test
  grammar stops at a byte it does not expect without reading it, so that byte
  is in no tree (the plugin guide, "Nothing enforces totality").
  Gates, on the laptop: `./build/parsetree_tests` 101 of 101; the compile-time
  checks reject each of 12 faults; `tools/ci.sh check` and `tools/ci.sh package` pass.
  On corvus-saturn, GCC 14.2, Release with warnings as errors: 100 passed, 1
  skipped (the fetched suite is absent there); the 12 faults rejected there too.
- Infix (decision 51): the `Infix` state, `infix()`, `operators()`, `left()`,
  `right()`, the outcome `taken`, the action `precedence(reg)`, `run_infix` in
  the engine, the writer's operator check and replay, the check
  `precedence_outside_taken` with its compile-fail case, and the guide and
  design section 5. Tests from the design's section 5: precedence, left and
  right associativity, the longest operator, the boundary, no_match consuming
  nothing, round trips, and the writer refusing an operator below the minimum
  or not in the table.
  Gates, on the laptop: `./build/parsetree_tests` 88 of 88; the compile-time
  checks reject each of 11 faults; `tools/ci.sh check` and `tools/ci.sh package` pass.
  On corvus-saturn, GCC 14.2, Release with warnings as errors: 87 passed, 1
  skipped (the fetched suite is absent there).
- Frames copied with a constant count (853d7a9): GCC 14 at -O3 reported an
  out-of-bounds copy, and the hosted release builds had failed on it since the
  frame registers commit. Reproduced and cured on corvus-mars with GCC 14.2
  (78 of 78 run, the fetched suite skipped there); the hosted CI then passed in
  all nine jobs.
- Wrap (decision 50): the `wrap(kind, count)` action, the event, the tree
  builder's stackless wrap with `flag_wrapped`, the writer's wrapped nodes and
  wrap events, the check `kind_opened_and_wrapped` with its compile-fail case,
  and the guides and design section 6 (the array is no longer in preorder).
  Gates, on the laptop: `./build/parsetree_tests` 79 of 79; the compile-time
  checks reject each of 10 faults; `tools/ci.sh check` and `tools/ci.sh package` pass.

## 2027-01-01

- codecov-action pinned at v7.2.0 (was v7.1.1), by hand in place of the Dependabot
  pull request, which the history rewrite closed; its branch is deleted. The
  hosted CI passed on it in all nine jobs, the coverage upload included.
- History rewritten and pushed again, on the maintainer's order: three files of
  one project taken out of every commit, with every mention of it. The commits
  have new numbers; the record below uses them.
- Pushed to GitHub on the maintainer's order: a public repository, `develop` at
  the test data commit d60839f. The first hosted CI run passed in all nine jobs:
  check (x86-64); release, asan and package on x86-64 and on arm64; clang
  (x86-64); coverage. That is the first run anywhere of the release, clang, asan
  and coverage steps.
- Test data copied into `parsetree/test/data/` and committed: 20 files from the
  maintainer's projects, each compared equal to its source, and two public INI
  files at pinned tags with their licence texts; a README with origin and licence
  per file; `.gitattributes` for byte-exact storage. Every file was searched for
  names, addresses, hosts and callsigns first; two radio logs and every file of one
  further project were left out on the maintainer's ruling. `README.md` gains its badges.
  Gates, on the laptop: `./build/parsetree_tests` 7 of 7; `tools/ci.sh check`
  passes (the data is outside the header and format check by design).
- Step 0, the scaffold, committed on `develop`, not pushed. MIT `LICENSE`,
  `.clang-format`, `.gitignore`, `README.md`, `CONTRIBUTING.md`, the CMake build
  (an INTERFACE target `parsetree::parsetree`, install and export, a generated
  `parsetree/version.h`), `parsetree_tests`, `test/package/`, `tools/ci.sh` and the
  hosted CI set adapted from Dannan's (no tsan step: the library has no threads).
  The 2024 stub `src/parsetree.cpp` removed.
  Gates, on the laptop (AppleClang 17, GoogleTest 1.18, warnings as errors):
  `./build/parsetree_tests` 7 of 7 (IocCheck 4, Layout 1, Version 2);
  `tools/ci.sh check` passes (header block on 4 files, 3 formatted);
  `tools/ci.sh package` passes (the consumer builds against the installed 0.1.0).
  The IoC and layout tests were each seen to fail on a planted violation (a header
  calling `getenv`, a `.cpp` in the library), then the plants removed.
  Not run: `tools/ci.sh release`, `clang`, `asan`, `coverage`, and the hosted CI.
- The design written, as proposed and not yet read by the maintainer:
  `TODO/2027-01-01-design.md`.
- The plan written, with the maintainer's decisions (21 by the end of the day): `TODO/ACTIVE.md`.
- Test data found by a search of the maintainer's own projects and listed in the
  plan under "Test data". Nothing copied.
- Step 1, first parts (the plan's "Resume here" keeps the detail):
  - 0a759d2 the engine, the tree and the grammar builder, building under GCC 14:
    `./build/parsetree_tests` 28 of 28; CI green, nine jobs.
  - fe1e2b2 the JSON plugin, and the plugin and consumer headers: 41 of 41;
    `tools/ci.sh check` and `package` clean; CI green, nine jobs.
  - 05a19ad and a18cd5b the writer (decision 36) and JSON made reversible:
    43 of 43, round trips over the edge inputs and both JSON data files;
    `tools/ci.sh check` and `package` clean; CI green on a18cd5b, nine jobs
    (05a19ad failed under GCC 14 on a shadowing enumerator, fixed in a18cd5b).
  - b863552 the compile-time reversibility check, the writer weighing only the
    outcomes the parse could have taken, and a match cut off partway through a
    key made `no_match`; the check found JSON `MemberEnd` and the engine test
    grammar irreversible, both fixed: 44 of 44; `tools/ci.sh check` and
    `package` clean; CI green, nine jobs.
  - 71c0a9b the engine's settled semantics and decision 36 folded into the
    design, sections 3, 6, 7 and 8; decision 37.
  - 973e142 the reachability, progress, balance and kinds checks, the
    `KindNames` trait (decision 38), and nine compile-fail sources (eight
    faults and a control) run at configure, each planted fix seen to fail the
    configure: 44 of 44; `tools/ci.sh check` (25 files) and `package` clean;
    CI green, nine jobs.
  - The checks made cheaper: the least step limit at which JSON builds fell
    from 225,280 to about 127,000; 44 of 44, compile-fail checks pass;
    `tools/ci.sh check` and `package` clean.
  - The pattern state: combinators and a compile-time DFA (`pattern.h`), the
    kind through the grammar, the engine and the writer; JSON numbers by RFC
    8259; decision 39. 50 of 50; the configure rejects each of 8 faults;
    `tools/ci.sh check` (26 files) and `package` clean; JSON builds at
    151,552 constant-evaluation steps. JSONTestSuite: no `y_` file with an
    error node, 20 `n_` files without one (18 strings, 2 past the default
    return-depth limit).
  - JSON strings by RFC 8259 (decision 40): a content pattern, a closing-quote
    state, and an `invalid` leaf for what the content cannot hold. The
    conformance test, `Conformance.JsonTestSuite`, over JSONTestSuite's
    `test_parsing` at 1ef36fa, fetched by `tools/ci.sh fetch`: all 318 files as
    the suite requires, and each that completes round trips. 54 of 54; the
    configure rejects each of 8 faults; `check` (27 files) and `package` clean;
    JSON builds at 294,912 constant-evaluation steps.
  - `parsetree-bench` (02d43c5): `bench/measure.h` with a fake-clock test,
    `bench/main.cpp` as the root, built by the CI test steps. 58 of 58;
    `check` (30 files) and `package` clean; CI green. Laptop, JSON test data:
    parse 213 MB/s, tree 183 MB/s, write 16 MB/s.
  - The first cluster measurement, corvus-jupiter (Cortex-A76, g++ 14.2, one
    core, nice 19): JSON test data 4.8 MB, parse 102 MB/s, tree 99 MB/s,
    write 8.3 MB/s, every file round trips.
  - The writer's choice cache (2c8900e): 58 of 58 tests, the conformance test
    run, CI green on nine jobs. Laptop writer 18.5 -> 78-89 MB/s (five runs).

## The guides: writing a plugin, and parsing in your own code

- `docs/writing-a-plugin.md`: the state kinds and their outcomes, actions,
  moves, skip, byte sets and patterns, kinds and names, total grammars, every
  configuration error with its fix, the writer's two rules, how to test a
  plugin, and what a plugin cannot do.
- `docs/parsing-in-your-own-code.md`: CMake, a grammar in one's own code,
  parse_tree and reading the tree, a sink of one's own, write, Limits and the
  Workspace, errors. It says plainly that the tree cannot be edited yet.
- `docs/examples/settings.h`, the worked example, is compiled and run by
  `parsetree/test/docs_test.cpp`: its tree, tiling and round trip over twelve
  inputs, a sink of one's own, and the node limit.
- Writing the example showed how strict the reversibility check is in
  practice: three drafts were refused, each rightly (a line end both consumed
  and not, with the same events). The guide records the fixes.
- A fault found and fixed: the plugins target was installed as
  `parsetree::parsetree_plugins`, while the build tree's alias was
  `parsetree::plugins`. It now sets `EXPORT_NAME plugins`, and the package test
  parses and writes back with the installed JSON plugin.
- Gates: 62/62 tests; `tools/ci.sh check` 32 files with the header block, 31
  formatted; `tools/ci.sh package` passes.


## Decision 46, step 1: the compile-time work in separate evaluations

`detail::Compiled<Kind, States...>` holds the build, the flow and each check as
static members, each its own constant evaluation; `grammar<>()` asserts the
checks and returns the machine. On the `build/check_cost` proxy, the largest
evaluation (the build) takes 174,522 Clang steps at 1 copy, 349,044 at 2 and
701,904 at 4, where the single evaluation took 358,581, 728,607 and 1,541,137.
Gates: 62/62 tests; the compile-time checks reject each of 8 faults.

## Decision 46, step 2: each part that grows with the grammar split further

In `grammar.h` detail, all general (decision 43):
- The build: each state is built into a `Piece`, its own evaluation
  (`Built<S, I, States...>`), holding only its slices of the tables; a `Slice`
  keeps its place in the whole table, so `add_state` and `build_trie` are
  unchanged. The join copies the slices in and packs the tries end to end,
  moving their node indices, as the single build did.
- The flow: worked in sweeps (`FlowRun`, `flow_sweep`), each its own
  evaluation, each looking at up to 48 dirty states from where the last left
  off; the least fixpoint does not depend on the order. 4 sweeps at 79 states,
  13 at 307, far from the template depth limits.
- check_reversible: one evaluation per state (`reversible_at<S>`).
- check_balance: the low and back fixpoint sweeps the states last first (2
  rounds on the proxy); the depth fixpoint looks again only at the states whose
  depth fell, where it swept every transition once a round, one round per
  proxy copy (the cost grew with the square of the grammar).
- Packs over the states are expanded into arrays, never folded: Clang limits a
  fold's nesting to 256, so the single-evaluation header could not build 269
  states at any step limit.

Measured on the `build/check_cost` proxy (Clang 17, laptop), the largest
evaluation: 112,533 steps at 23 and at 79 states (one state's piece); at 269
states 475,137 to 491,520 before the balance change; at 307 states 573,441 to
589,824 before it and 385,025 to 393,216 after, check_balance's. The machines
of JSON and of the 79-state proxy are byte for byte those of the single
evaluation. Compile time, `-fsyntax-only`: the 79-state proxy 9.8 and 10.1 s
against 11.4 and 12.0 s; JSON 3.74 to 4.10 s against 3.56 to 3.60 s (three
runs, about 5% slower); 307 states 42.5 s (one run).
Gates: 62/62 tests; the compile-time checks reject each of 8 faults; format
check; package check.

GCC 14.2 on corvus-mars (one core, nice 19, `-fsyntax-only`, the defaults):
JSON 4 s, the 79-state proxy 12 s, the 307-state proxy 61 s, all compile. The
307-state proxy also compiles with each limit halved, one at a time:
`-fconstexpr-ops-limit=16777216`, `-fconstexpr-loop-limit=131072`,
`-ftemplate-depth=450`. Decision 46 is done.

## The JSON plugin beside the reference parsers (decisions 41, 42, 44)

Beside the references, same data, best of 20 rounds, MB/s (parse / tree /
write against RapidJSON SAX / DOM / writer; simdjson DOM as the ceiling):
- laptop (i9-8950HK, Apple clang 17, -O3): parsetree 254 / 230 / 18.5;
  RapidJSON 346 / 262 / 307; simdjson 980.
- corvus-jupiter (Cortex-A76, g++ 14.2, -O3, nice 19): parsetree 103 / 100 / 9;
  RapidJSON 187-218 / 161 / 195; simdjson 391.
The references are scratch in `build/fetched` (simdjson v5.6.1 at 2572d541,
RapidJSON at 297637bc), timed by `build/reference_bench.cpp`. Not the same
work: RapidJSON's DOM converts numbers and unescapes strings but drops layout;
parsetree's tree keeps every byte. Its writer prints minified JSON, ours the
exact source. The laptop's `build/` has no build type (unoptimised); Release
is in `build/rel`. The earlier laptop figures (213 / 183 / 16) were from it.
The target is to match RapidJSON (decision 42). Known weaknesses of these
figures: RapidJSON's writer prints minified JSON, fewer bytes than ours, while
both rates count input bytes, so the writer row flatters it; jupiter is one
shared core and RapidJSON's SAX moved 187 to 218 across two runs, so its
ratios are good to about 15%; the two harnesses differ and that is unmeasured.
A claim against the target needs at least five runs a side and the spread.

The writer's timebox (decision 44), 2c8900e, CI green: a write keeps each chosen
outcome by state, what lies ahead, the event and, when its search read it, the
return stack's top frame. Laptop, Release, five runs: 18.5 -> 78-89 MB/s, still
a quarter to a third of RapidJSON's writer (307). Not measured on the cluster
(every core taken at the end of the timebox). The profile after it has no one
cost on top (the loop, the output appends, the cache lookup, the skip), so the
next gains are smaller. Known weakness: the cache is on the stack at about
320 bytes a state (7 KB for JSON); a grammar of C99's size wants it in the
workspace instead.

## C99 engine step 1: frame registers (decision 48)

`frame(i)` and `reg(i)` in `grammar.h`; `Workspace::frames` in `limits.h`; the
engine saves the frame before a call's actions and restores it on `ret`; the
writer replays `set`, `capture` and `length` with the same frames, the token
from the leaf's text or the match's key. Tests from the design, section 3: a
call's set reaches the callee, a return restores the caller's frame, a global
register keeps its value, a callee starts with its caller's frame, and the
writer round trips each.
Gates: 67/67 tests; format check; package check.

## C99 engine step 2: compare (decision 49)

`Compare` and `compare(r, with, arms...)` in `grammar.h`, with the outcomes
`less`, `equal` and `greater`; `run_compare` in the engine; the writer decides
it from the replayed registers. Tests from the design, sections 3 and 7: a
register against a constant and against a register, and a round trip where
only the register says which separator to write. A new compile-fail case,
`no_progress_compare.cpp`, a compare loop that consumes nothing.
Gates: 70/70 tests; the compile-time checks reject each of 9 faults; format
check; package check.

## The Argus languages on the roadmap (2027-01-02)

The maintainer: "Talk to Argus and get a list of all languages and formats it
handles. Put them all in the roadmap where they don't exist." The Argus session
gave the list: parsed now, C, C++, JavaScript with JSX, TypeScript, TSX, Markdown
(headings) and CMake; known and text only, with plugins planned, Rust, Python,
Shell, YAML and JSON. Added where absent, as planned and not built, after the
seven: the design's section 12 ("After the seven") and section 13 step 5, the
plan's "Next" and "Ordered work", and the README. The README's status line, which
still said nothing parsed, was corrected. No code changed, so no gate but
`tools/ci.sh check`.

## Languages out of the core; a directory and target per plugin (decisions 53, 54; 2027-01-02)

- Moved: the JSON plugin to `plugins/json/include/`, its tests and the
  JSONTestSuite conformance test to `plugins/json/test/`, the benchmark's test to
  `bench/`, and the test data to `plugins/<name>/test/data/` (json, c99, csv, ini,
  javascript, yaml), with its table now `plugins/test-data.md`.
- CMake: `parsetree_add_plugin(<name>)` gives a plugin its target, install
  component, export file and place in the one test binary; the core's test
  directory lists only its own tests; the package configuration finds installed
  plugins by their export files.
- New tests: `Layout.TheCoreNamesNoLanguage` (and the word matcher's own test).
  Shown to fail on a probe file under `parsetree/` holding a plugin's name and a
  plugin's include, then the probe removed.
- `tools/ci.sh package` now installs by component, and checks that the library
  alone installs no plugin and that a consumer naming a plugin is refused against
  it, for that reason.
- Gates, on the laptop: `./build/parsetree_tests` 103 of 103; the compile-time
  checks reject each of 12 faults; `tools/ci.sh check` (37 files with the header
  block, 36 formatted); `tools/ci.sh package`. No engine, writer or plugin code
  changed, so no cluster build was run; the hosted CI is the GCC and sanitizer
  gate for this commit.
- The hosted CI passed on d689199, all nine jobs.

## C99: expressions (2027-01-02)

`plugins/c99/include/parsetree/plugins/c99.h`: Annex A.2.1 as expression
statements and the null statement, 18 states: prefix and postfix operators,
calls, subscripts, members, the conditional, and every binary operator with
assignment and the comma through `infix`, nodes named after the fact with `wrap`.
Without casts, `sizeof` of a type name, compound literals and string literals.

- The first compile was refused by the reversibility checks in three states (a
  pattern's `end` with no leaf; `no_match` and `end` beginning with the same leaf
  kind, twice). Mended by giving each `end` a kind of its own (`truncated`,
  `partial`). Before any test ran, reading the grammar against the planned error
  cases showed a missing colon gave a conditional of six children under a `wrap`
  of five; the colon is now always a leaf (`colon` or `missing_colon`).
- Tests: 11 in `plugins/c99/test/c99_test.cpp`, the expected trees written from
  6.5 and A.2.1 before the first run, each input also written back and compared.
  All passed on the first run.
- Gates, on the laptop: `./build/parsetree_tests` 114 of 114; `tools/ci.sh check`
  (39 files with the header block, 38 formatted); `tools/ci.sh package`. GCC and
  the sanitizers: the hosted CI only, after the push.
- The hosted CI passed on 9fb0f96, all nine jobs.

## C99: string literals and character constants (2027-01-02)

Seven more states in `plugins/c99/include/parsetree/plugins/c99.h` (25 in all):
strings (6.4.5) with adjacent literals as one node, character constants
(6.4.4.4), the escape sequences, and universal character names in identifiers
(6.4.3). A literal's opening quote, with its prefix, is a `quote` leaf.

- Two designs were refused by the reversibility checks before this one, both for
  the writer's one event of lookahead. First: `"` and `L"` each opening a
  `string` node, telling them apart by the leaf after. Second: a node per
  literal, adjacent ones joined by `wrap(string, 2)`; after `"a"` the writer
  could not tell a joined literal from the next argument, the comma being in no
  leaf. The third puts both quotes in one arm with a leaf holding which it was.
- `docs/writing-a-plugin.md` said outcomes may differ "somewhere" in the events
  that follow. That was wrong: only the first event is compared. Corrected.
- Tests: 6 added (17 for the plugin), expected trees written from the standard
  before the first run of this design; all passed on the first run.
- Gates, on the laptop: `./build/parsetree_tests` 120 of 120; `tools/ci.sh check`
  (39 files, 38 formatted); `tools/ci.sh package`. GCC and the sanitizers: the
  hosted CI only, after the push.
- The hosted CI passed on 5355774, all nine jobs.

## A wrap counted by a register (decision 55, 2027-01-02)

`wrap(kind, reg)` and `add(reg, value)` in the grammar, the engine and the
writer; a count of 0 in the tree builder. Eight tests from the decision
(`CountedWrap.*` in `engine_test.cpp`): a global count, a frame count over
nested groups, a count of 0, a count over 32 bits, the event, the write back of
every case, and the writer's refusal of a wrong count.

- Laptop, Clang: `./build/parsetree_tests` 128 of 128; `tools/ci.sh check` and
  `tools/ci.sh package` pass.
- GCC and the sanitizers: not run before the push; the hosted CI is their gate.
- The hosted CI passed on e59ebe2, all nine jobs.

## C99 step 1a: declarations and function definitions (2027-01-02)

The translation unit as external declarations; declaration specifiers
(storage class, typedef, type specifiers, qualifiers, inline) and typedef names
from symbol table 0; declarators (pointers with qualifiers, names, groups,
arrays with `static` and qualifiers, function declarators with parameter type
lists, identifier lists or nothing, abstract declarators); an
assignment-expression as initialiser; function definitions; compound statements
of declarations, expression statements and null statements, with a scope each.
Scopes: a block's ends with it; a parameter list's ends with the function
declarator unless the declarator is a function definition's, then with the
body; 6.7.5.3p11 for a bracket and a typedef name in a parameter. The stated
deviations are in the header comment of `c99.h`. 73 states, 56 kinds.

- One change to the engine, in the check only: after a `Match`'s `no_match`
  the next byte is none that is a whole key, unless a key beginning with it ends
  in the boundary (`sure_bytes` in `grammar.h`, replacing `single_bytes`). The
  check could not otherwise see that a block item always consumes a byte, and
  refused `Block` as a cycle. Tested by `Match.ANoMatchSaysTheNextByteIsNoWholeKey`
  (a grammar that builds only with it) and `compile_fail/no_progress_boundary.cpp`
  (the boundary case, a real loop, still refused).
- Tests: the 17 expression tests now read block items in a function body
  (truncated literals moved to a body the input ends in); 16 new `C99.*` tests
  from A.2.2, A.2.3, A.2.4, 6.2.1, 6.7 and 6.9.1, with the expected trees written
  before the first run. First run: 142 of 144; the 2 failures were 3 expected
  strings with one closing bracket too many, counted by hand against the shape.
- Gates, on the laptop, Clang: `./build/parsetree_tests` 145 of 145; the
  configure rejects each of 13 compile-fail faults; `tools/ci.sh check` (39
  files, 38 formatted); `tools/ci.sh package`. GCC and the sanitizers: the hosted
  CI, after the push.
- The hosted CI passed on 83cff75, all nine jobs.

## C99 step 1b: braced initialisers and designations (2027-01-02)

6.7.8: an initialiser is an assignment-expression or a braced `initializer_list`
of elements with `comma` leaves between, a trailing one included; an empty list
is an `error` node round it. A `designation` (subscripts holding a
conditional-expression, accessor and name pairs, the equals sign) stands before
the element it designates, as the standard's grammar has it. A point before a
digit begins a constant, not a designator (a boundary on the list states).
Errors: a stray after an element joins it in an `error` node; a list cut off at
a semicolon or the end of input ends with `unclosed`; a missing equals sign is
`missing`. Nine states, two kinds (82 states, 58 kinds); no engine change.

- Tests: 3 added (`BracedInitialisers`, `Designations`, `InitialiserErrors`),
  from EXAMPLES 2, 3, 4, 10, 11 and 12 of 6.7.8 (struct types replaced by
  names, structs being step 2), expected trees written before the first run;
  all passed on the first run.
- Gates, on the laptop, Clang: `./build/parsetree_tests` 148 of 148;
  `tools/ci.sh check` (40 files, 39 formatted); `tools/ci.sh package`.
- The hosted CI passed on 55c8f24, all nine jobs.

## C99 step 2: struct, union and enum specifiers (2027-01-02)

6.7.2.1 to 6.7.2.3: a `struct_specifier` holds its `struct_keyword` (`struct`
or `union`), its tag and its `members`, a node of member declarations, each a
`declaration`; a `bit_field` is the declarator if any, the `colon` and a
conditional-expression. An `enum_specifier` holds its `enum_keyword`, its tag
and its `enumerators`, with `comma` leaves between and after the last; a
constant given a value is an `enumerator`. The specifiers stand wherever a type
specifier does: at file scope, in a block, among specifiers, in a parameter and
after the bracket that may open a parameter list.

Name spaces (6.2.3) with no engine change: a member's names get tag 0, and a
`Compare` on the tag before each of the three states that declare picks a twin
without `declare`; enumeration constants are declared with tag 2 and so hide a
typedef name; tags are neither declared nor looked up. Errors: an empty member
or enumerator list is an `error` node round it; a specifier with neither tag
nor body has a `missing_name` leaf; strays join as in declarations. Stated
deviation: a member declaration may hold any specifier, and under typedef its
names are declared.

Built as designed in the plan, except one state added: `MembersFirst`, since
A.2.2 asks for at least one member declaration, as it asks for one enumerator.
30 states and 8 kinds (112 states, 66 kinds); no engine change.

- Tests: 6 added (`StructsAndUnions`, `TagSpecifiersAreTypeSpecifiers`,
  `BitFields`, `Enumerations`, `NameSpacesOfMembersAndTags`,
  `TagSpecifierErrors`), from 6.7.2.1 to 6.7.2.3, 6.7.2.1 EXAMPLE p17, 6.7.2.2
  EXAMPLE p5 and 6.7.2.3 EXAMPLES 1 and 2, expected trees written before the
  first run. On that run two failed, each on a closing bracket too many in the
  expected string; the trees were as designed, and the strings were fixed.
- Gates, on the laptop, Clang: `./build/parsetree_tests` 154 of 154;
  `tools/ci.sh check` (40 files, 39 formatted); `tools/ci.sh package`.
- The hosted CI passed on b5c2613, all nine jobs.
