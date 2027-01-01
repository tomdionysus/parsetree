# parsetree: the plan

## Resume here

2027-01-01. The design is `TODO/2027-01-01-design.md`; the decisions below number 46.

**In progress: step 1**, the engine, the tree, the writer and JSON, on the
maintainer's go (decision 35). Each commit that passes is pushed to `develop`.

Committed and pushed (detail and gates in `TODO/COMPLETED.md`): the engine,
tree, grammar builder, plugin and consumer headers, the JSON plugin, the writer,
and the compile-time checks: totality, reachability, progress, balance, kinds
and reversibility (973e142, CI green). They share the "ahead" analysis in
`grammar.h` detail (`after_skip`, `step`, `flow`, `first_events`); a fault stops
the build with a note such as `writer_cannot_tell_apart(17, 0, 1)`. Each fault
has a source under `parsetree/test/compile_fail/`, run at configure. Handles
waits for node types. Plugins name their kinds with `KindNames` (decision 38).

Also committed: **the pattern state** (design section 5), in `pattern.h`:
- combinators, and a position-automaton DFA over byte classes, built in its
  own constant evaluation;
- a match cut off by the end of input is `end`, with the rest of the input
  as its token;
- JSON numbers are RFC 8259's pattern, and JSON's `Document` is a `take(0u)`;
- decision 39 (outcomes that are one choice).

Also committed: **JSON strings by RFC 8259** (decision 40), and **the
conformance test** (4553918, 2964d77, CI green, with the suite run in all six
test jobs). `tools/ci.sh fetch` clones JSONTestSuite at 1ef36fa into
`build/fetched/`, and the test steps fetch first. All 318 files give what the
suite requires, and each that completes round trips. The checks cost 294,912
steps on JSON.

Also committed: **`parsetree-bench`** (design section 13), 02d43c5, CI green.
Its logic is
`bench/measure.h`: documents as values and the clock as a function, tested with
a fake clock in `bench_test.cpp` and searched by the IoC check. `bench/main.cpp`
is the composition root. `tools/ci.sh` builds it in the test steps. On the
laptop, JSON test data (4.8 MB): parse 213 MB/s, tree 183 MB/s, write 16 MB/s.
The writer is the slow stage.

Measured on corvus-jupiter (Cortex-A76, g++ 14.2, Release, portable code, one
core at nice 19 beside other jobs, best of 20 rounds, three runs within 1%):
parse 102 MB/s, tree 99 MB/s, write 8.3 MB/s over the JSON test data. The
deeper, denser file (3.3 MB, 458k nodes) parses at 90 MB/s; the 1.5 MB one at
143. The target is to be set beside RapidJSON and simdjson (decision 41).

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

Found 2027-01-01, measuring decision 37 before C99 (Clang 17, laptop; scratch in
`build/check_cost`). The proxy is n copies of JSON's states, joined by a link
arm, each Value also holding C99's 37 keywords as one key set:

- Steps needed, by bisection to 1%: 1 copy (23 states) 358,581; 2 copies
  728,607; 3 copies 1,121,520; 4 copies (79 states) 1,541,137. Clang's default
  is 1,048,576, so the grammar fails at 3 to 4 copies. The growth is linear,
  about 380,000 steps a copy.
- At 2 copies, by taking the checks out one at a time: building the tables
  about 349,000 (48%; the keyword sets about 130,000 of it); check_reversible
  187,000; flow 99,000; check_balance 53,000; check_progress 38,000;
  check_reached and check_kinds about 0.
- A C99 grammar of about 200 states would need about 3.5 to 4 million steps in
  one evaluation. The proxy is not C99: it has more patterns per state than C
  will, and its copies are less intertwined than C's expression states.
- Clang's limit is per constant evaluation (checked in `budget.cpp`): two
  600,000-step evaluations compile apart and fail together. Splitting the
  table building and each check into evaluations of their own, per state where
  one grows with the grammar, would keep every consumer within the defaults.
- GCC is not measured: there is none on the laptop. Its limits differ (an
  operations limit per evaluation, and a limit on the iterations of one loop).

**In progress (decision 46): split `grammar<>()` into separate constant
evaluations.** Step 1 is done (`detail::Compiled` in `grammar.h`). The largest
evaluation is now the build: 174,522 steps at 1 proxy copy, 349,044 at 2 and
701,904 at 4, about 8,000 a state, so it would reach Clang's limit at about 125
states. Copying the machine out costs nothing measurable. Step 2 comes next:
build each state in an evaluation of its own. The slices of each state's
tables start at offsets fixed by prefix sums of the per-state counts
(`outcomes_of`, the actions, `chars_of`, `trie_of`, the keys, `patterns_of`),
so a piece can hold only its own slices and the join can copy them in linear
time. Read `add_state` and `build_trie` first. The approach:
1. The build (`add_state` for each state, into `Machine` `m`), the flow, and
   each check (`check_kinds`, `check_reached`, `check_progress`,
   `check_balance`, `check_reversible`) each become a `static constexpr`
   member of a class template on `<Kind, States...>`. Each member is then an
   evaluation of its own, and `grammar<>()` returns the built machine once the
   members exist. Measure whether copying the machine out costs many steps.
2. Where a part grows with the grammar (the build, about 8,300 steps a state;
   check_reversible, about 4,500; flow, about 2,400), split it further, per
   state: for example a check instantiated per state index, or per-state trie
   and DFA pieces built alone and then joined.
3. The gate: the proxy in `build/check_cost` (`gen.py n json.h`, then
   `bisect.sh g<n>.cpp`; `bisect2.sh inc g<n>.cpp` runs against a scratch
   header copy) compiles at Clang's default with margin at 300 or more states.
   Then measure GCC on the cluster. The compile-fail tests must still name each
   reason, and the output of the check must not change.
4. Then C99.

Next, in order:
0. After the plugins (decision 45): design tree editing.
1. The other plugins (decision 44): C99, JavaScript, YAML. Speed work waits.
2. Later, towards decision 42: the writer on the cluster, five runs a side; its
   cache into the workspace; then design section 10 (dispatch, trie layout,
   scanning), each general (decision 43) and kept only if measured to help.
3. Before C99, measure the checks on a grammar of C99's size (decision 37).
   `build/steps.sh` (scratch) finds the least step limit JSON builds at.

Nobody waits on this session. The maintainer has yet to read the design (step 1
goes on meanwhile) and has set the speed target (decision 42). Argus
0.2.0-rc.1 is connected; two faults were reported to its session (brief's
"tests: none" for indirect tests, a grep hit with no scope label).

The engine's settled semantics and decision 36 are in the design, sections 3, 6
and 7. Still here, as JSON detail:

- Reversibility: decision 36. The JSON plugin's recovery kinds: `error` (a leaf
  of a bad value or key, or an interior node for a member whose key is not a
  string), `junk` (between elements, or after the value), `missing` (an empty
  leaf for an absent key or value), `missing_colon`, `truncated` (an empty leaf
  for a value or member cut off by the end, or the text of a number cut off by
  it), `unclosed` (an empty leaf closing a container cut off by the end),
  `unterminated` (an empty leaf for the closing quote of a string or key cut
  off by the end), `invalid` (a string's bytes from the first that RFC 8259
  does not allow to the closing quote). A match that runs out of input partway through a key is a
  `no_match`: JSON sends it to the number and junk states, so `tru` is an error
  leaf.

Done and recorded in `COMPLETED.md`: the scaffold, the test data (22 files), the
public repository, the history rewrite (decisions 30, 34), the codecov-action bump
(decision 33), each with its CI pass.

## What it is

A header-only C++20 library: a fast, single-pass parser for structured text and
data, driven by a compiled configuration, yielding a lossless, editable tree that
can be written back to source. Generic: the engine knows no language, and a plugin
describes one.

## Principles

- Speed is the primary design concern.
- The engine knows no language. Everything a language needs is in its plugin's
  configuration, and a plugin has no code hooks.
- No mechanism ships without a plugin that uses it, because a mechanism nobody
  uses has no test.
- Work is ordered by risk: the hard part of each language first, breadth after.

## Decisions

All the maintainer's, 2027-01-01. Not reopened without asking.

1. Header-only C++20, a library, shipped with demos and plugins.
2. The parser is a state machine of named states. Each state is one of a fixed set
   of kinds (match exact from a trie, copy until terminator, match pattern, copy
   for length, and so on) and has defined transitions to other named states.
   States yield nodes into an output tree.
3. Matching expected keywords is done by a trie, in the manner of a ternary search
   tree. Only the concept is taken from `stringtree-java`, none of its code.
4. Every matching state has a "no match" state to go to.
5. Single pass with seek.
6. Performance is the primary design concern.
7. A plugin is compiled, and is configuration only: no code hooks.
8. A plugin has a header of its types, node types and state types both, each
   descended from types parsetree declares in one of its own dev headers.
9. Testing is both ways: a plugin parses, and takes parsetree's output and writes
   back the original source.
10. Writing back is a feature, not only a test: a tree can be edited and written.
11. The first release ships JSON, INI, CSV, C99, JavaScript and YAML, and bencode
    (decision 19). JavaScript
    and YAML are in from the start, because leaving them out risks an engine that
    cannot take them later.
12. House standard, stack dialect, with these relaxed: header-only layout; bad
    input yields error nodes and does not throw; vendor-specific code (intrinsics)
    behind a portable form.
13. The licence is MIT.
14. The speed target is decided after the first plugin works and is measured.
15. The grammar learner is the further intent and is not part of this project's
    first release.
16. Privacy. The maintainer is called "the maintainer" in every file. Their name
    appears only in copyright notices and as the git commit user. Build cluster
    machines may be named, but never their addresses or anything else that
    identifies them. Reason: the project is permissively licensed and meant for
    others to use. Paths into sibling projects are written from `~/devroot`.
17. Nothing under `tenkai/local` or `tenkai/examples` is used, as test data or
    otherwise. The rest of the tenkai tree is left off the list as well, since
    part of it repeats files under `tenkai/local`; that part is the session's
    caution, not the maintainer's ruling. Where the maintainer's projects have no
    suitable file, one is found online and fetched into the build tree.
18. The JavaScript test corpus is the three.js source (MIT), fetched into the
    build tree and never the repository, beside test262.
19. A seventh plugin, bencode, so that "copy for length" has a plugin and a test.
20. The JavaScript plugin parses ECMAScript 2022, scripts and modules. No JSX, no
    TypeScript.
21. The C99 grammar is strict C99, plus one named table of extension keywords
    (`__attribute__`, `__asm`, `__extension__`, `_Nullable` and the like) whose
    contents are kept as opaque balanced nodes. Reason: all of the maintainer's own
    C is kernel or ESP-IDF code, and preprocessed source is full of them.
22. Test data from the maintainer's own projects is copied into the repository,
    all of it, so the project is self-contained ("Copy all, it needs to be self
    contained"). The maintainer owns the sources and says so as their owner.
23. The banner tagline is "Parsetree - Structured Text to Trees and Back".
24. `tenkai/tools` is usable as test data. `tenkai/local` and `tenkai/examples`
    stay out (decision 17).
25. Scaffold now and commit locally on `develop`; no push.
26. Copied test data keeps its own licence (GPL-3.0, GPL-2.0-or-later or
    Apache-2.0, by project) and is not under the repository's MIT licence; the
    data directory's README says so file by file. It is data for tests, never
    compiled into or shipped with the library. (This session's reading of
    decision 22; the maintainer owns every source.)
27. Of the miach timing reports, one of 3 MB is copied and the 44 MB ones are not,
    unless the maintainer says otherwise: eight are 355 MB of one shape, and a
    large file stays in the history for ever. (This session's choice.)
28. The GitHub account and the maintainer's project names may appear in tracked
    files; the first name may not, outside the copyright line. So `README.md`
    carries the badges. (The maintainer, answering how far decision 16 reaches.)
29. The two `blackraven_ftx` CSV files are left out: they hold other operators'
    callsigns. CSV data is miach's `pll-loop.csv` and hand-written RFC 4180 cases.
30. One further project of the maintainer's is not used as test data and is not
    named in any tracked file, by the maintainer's ruling. The session's own
    `CLAUDE.md`, which is not in git, names it.
31. The two public INI files are copied into the repository with their licence
    texts (PHP License 3.01, Apache-2.0), at pinned tags, as the only real INI
    data of any size. The 44 MB miach reports stay out (decision 27 stands).

32. The GitHub repository is public from the start. (The maintainer, asked
    whether to create it private or public.)

33. The codecov-action bump to 7.2.0 is applied by hand, not by merging the
    Dependabot pull request: its branch was built on the history that was erased,
    and merging it would have brought that history back. The pinned commit was
    checked against the action's v7.2.0 tag. (The maintainer said to merge it;
    this is that change by the only safe route.)

34. The old commits stay readable through the closed pull request. Deleting and
    recreating the repository, or asking the hosting service's support, were
    offered; the maintainer chose to leave it. Not to be reopened.

35. Step 1 starts before the maintainer has read the design, and each passing
    commit is pushed to `develop` so the hosted CI checks it. What the maintainer
    later changes in the design is reworked. (The maintainer, 2027-01-01.)

36. The reversibility rule (design, section 7, left to be fixed on JSON): a
    grammar is LL(1) over tree events (open of a kind, leaf of a kind, close,
    end of stream). The writer takes, at each state, the first outcome whose
    path begins with the tree's next event, following calls and, for ret, the
    return stack; `no_match` only when no other outcome's path fits. A consuming
    state that is not a fixed key must yield a leaf. Why: it is the least the
    writer needs to choose from the tree alone, it is checkable at compile time,
    and checking JSON against it found four real ambiguities (below). LL(k) was
    not taken: it makes the writer search, and the check harder.

37. The compile-time checks stay within the compilers' default constant
    evaluation limits; a check that grows past them is made cheaper, and no
    plugin or consumer is asked for `-fconstexpr-steps` or the like. Why: every
    consumer of a plugin would have to pass the flag, and a build that fails in
    someone else's project is the worst place to learn it. Taken by the session,
    not the maintainer: open to reversal. The JSON check measures 100,000 to
    250,000 steps of Clang's default 1,048,576.

38. A plugin gives its kinds' names by specialising `parsetree::KindNames<Kind>`
    with `static constexpr std::array<std::string_view, N> names`. The Kinds
    check and anything that prints a tree read it; a grammar with no table does
    not build. Why: C++ cannot see an enumeration's size, the design already
    asked for a name table, and the dump demo needs one. The maintainer's choice,
    over a sentinel enumerator or no check.

39. Two outcomes of a state that both consume nothing and have the same
    transition (the same actions and move) are one choice for the writer. The
    reversibility check does not hold them apart, and the writer, having taken
    one, allows for what may lie ahead after either. Why: the writer writes the
    same whichever it takes. A cut-off number, a truncated leaf with text, made
    JSON's `no_match >> go<Number>` and `end >> go<Number>` begin alike, and no
    plugin change short of a new kind avoided it. Taken by the session, open to
    reversal.

40. A JSON string holds its content up to the first byte RFC 8259 does not
    allow there. From that byte to the closing quote is an `invalid` leaf. A
    closing quote that the end of input cut off is an empty `unterminated` leaf,
    so `"abc` gives `str'abc' unterm''`. Why: it is the plugin's rule for every
    other missing token, and it needs no engine change. `invalid` is a kind of
    its own because an `error` leaf after a string is also what `["a",\x]`
    gives, and the writer could not tell the two apart. The maintainer's choice,
    over a string leaf that holds its closing quote, or a new engine option.

41. The speed target (decision 14) is set beside reference parsers: RapidJSON,
    and simdjson as the ceiling, measured on the same cluster machine and data,
    fetched into `build/fetched` as scratch and never linked. The target is then
    a share of them. Why: a bare rate means nothing without a comparison. The
    maintainer's choice, over a fixed rate now or a target set after tuning.

42. The speed target (decision 14): parse, tree and writer each at least as fast
    as RapidJSON's reader, document and writer, on the laptop and on
    corvus-jupiter, with portable code first. Measured at 73 / 88 / 6% of it on
    the laptop and about 50 / 62 / 5% on jupiter. Whether it can be reached is
    not known. The work goes on until it wins, until returns diminish, or until
    it is shown that it cannot get there, and each result is reported as
    measured, the bad ones included. The maintainer's choice, over half of
    simdjson or setting it after the writer is fixed.

43. No optimisation may break the purpose of parsetree, a generic parser. Every
    speed-up is a general mechanism that any plugin gets from its configuration
    alone: a state kind, a table, a layout chosen at compile time. No fast path
    for JSON or any other plugin in the engine or the writer, no special case
    keyed on a grammar's contents, no hand-written scanner supplied by a plugin.
    If a gap to a language-specific parser is the cost of being generic, it is
    reported as that. The maintainer's ruling.

44. Speed work is timeboxed: half an hour on the writer now, then on to the
    other plugins (C99, JavaScript, YAML); the rest of the tuning towards
    decision 42 comes later. The maintainer's ruling, 2027-01-01.

45. Tree editing is designed after the C99, JavaScript and YAML plugins, so that
    their trees inform it. What it must settle: nodes changed in place, not only
    read through `const Node&`; text from outside the input buffer; and what the
    writer writes, trivia included, for a changed tree. Today it is defined only
    for an unchanged tree. (The maintainer, 2027-01-01, on the gap between the
    stated aim of an editable tree and the read-only Tree.)

46. The compile-time work is split into separate constant evaluations, so that
    large grammars stay within the compilers' default limits (decision 37 holds,
    and no consumer is given a flag). Why: measured, a grammar of C99's size
    would need about 3.5 to 4 million steps in one evaluation against Clang's
    1,048,576, and Clang's limit applies to each evaluation separately. Chosen
    by the maintainer on 2027-01-01, over optimising the one evaluation (which
    might not be enough), reversing decision 37, or starting C99 with a flag.

The header block, on every source file:

```
//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//
```

## Waits on the maintainer

1. **Read the design**, `TODO/2027-01-01-design.md`; step 1 is built from it meanwhile.

## Ordered work

1. The engine, the tree, the writer and round trip, with JSON. The compile-time
   checks and their compile-fail tests. Measure on the cluster. Set the speed
   target with the maintainer.
2. The hard slice of each language, before any breadth:
   - C99: the typedef ambiguity, declarators, expression precedence.
   - JavaScript: arrow functions and destructuring, semicolon insertion, regular
     expression against division, template literals.
   - YAML: indentation as structure, implicit keys, block scalars, flow style
     inside block style.
3. Breadth: the remaining syntax and node types of C99, JavaScript and YAML, each
   against its conformance suite.
4. INI, CSV and bencode. At any point after step 1.
5. The demos: `parsetree-dump`, `parsetree-roundtrip`, `parsetree-edit`,
   `parsetree-bench`.
6. `docs/`: how it works, how to write a plugin, what was measured. Release 0.1.0.

Heavy builds and test runs go on the build cluster, claimed on the board.

## Test data

Found 2027-01-01 by a search of `~/devroot`. What is copied is listed, with origin
and licence, in `parsetree/test/data/README.md`; what is held back and why is under
"Resume here".
Paths are from `~/devroot`. Third-party material inside the maintainer's trees is
left out (Monocypher, ft8_lib, Font Awesome, LVGL, the Linux tree, Boost).

### JSON

| File | Size | Why |
|---|---|---|
| `dagda/dagda/test/data/tree-vectors-0.93.4/library_tiny_fanout.json` | 1.5 MB | 2,544 lines, nested, long hex strings |
| `miach/workshop/cyclone10lp/10cl025/evidence/sta-timing/json2/*/paths_8_slow_1200mv_85c_setup.json` | 52 files, 7 KB to 45 MB; eight of about 44 MB | Large-file throughput; shape not yet inspected. One of the large ones and one of about 3 MB are enough |

### YAML

| File | Size | Why |
|---|---|---|
| `athenasip/docs/api/openapi.yaml` | 108 KB | 3,225 lines, deep nesting, 86 block scalars, 149 flow sequences, 373 quoted scalars |
| `LLMS.yaml/schema/v1.yaml` | 41 KB | 66 block scalars |
| `dannan/.github/workflows/ci.yml` | 7 KB | A workflow file with `run: |` blocks |

`toms/config/config.yaml` (33 KB) is a live configuration and may hold secrets; it
is not to be copied or used without the maintainer checking it.

Gap: none of these uses anchors, aliases, tags or more than one document. Those
come from the YAML test suite only.

### C

| File | Size | Why |
|---|---|---|
| `corvus-radioberry/driver/kernel/radioberry.c` | 83 KB | A kernel driver: structs, function pointers, macros. GPL-2.0-or-later |
| `corvus-radioberry/gateware/host/kmod/rbpcm_dma.c` | 12 KB | Kernel module |
| `anghammarad/anghammarad/test/plugin/test_identity_plugin.c` | 9 KB | Hosted C |
| `tenkai/tools/amiga/native/a500/main.c`, `trackdisk.c`, `custom.c` | 13 to 25 KB | Hosted C |

All of it needs preprocessing first, and the kernel files can only be
preprocessed where their headers are: a Pi or a cluster node, not the laptop. The
preprocessed output will carry GNU extensions, which the extension table takes
(decision 21).

### JavaScript

| File | Size | Why |
|---|---|---|
| The three.js source, `src/`, at a pinned release | several hundred files | Hand-written ES modules: classes, arrows, template literals. MIT. Fetched into the build tree |
| The three.js built module file, same release | over 1 MB | Large-file throughput. MIT. Fetched |
| `tenkai/tools/frames/page.js`, `runner.js` | 11 to 14 KB | Hand-written |
| `athenasip/console/scripts/test-athenasip.mjs` | 5 KB | A Node script |
| `athenasip/admin/static/js/main.75f58458.js` | 289 KB | Minified onto two lines, mostly third-party: read in place only |

The maintainer's own projects hold almost no hand-written JavaScript once tenkai
is left out, so the corpus is three.js (decision 18). It is not fetched yet: it is
fetched at a pinned release when the JavaScript work starts.

### CSV

| File | Size | Why |
|---|---|---|
| `blackraven_ftx-0.1.0/snr-calibration/20m-pairs.csv` | 254 KB | Numeric rows |
| `blackraven_ftx-0.1.0/snr-calibration/wsjtx-20m.csv` | 168 KB | Numeric rows |
| `miach/workshop/cyclone10lp/notes/pll-loop.csv` | 45 KB | Numeric rows |

Gap: not checked for quoted fields holding commas, quotes or line breaks; assume
none, and write those cases by hand from RFC 4180.

### INI

The maintainer's projects hold no INI file of any size. The nearest are systemd units, which
the dialect in the design covers, all under 2.5 KB:

- `mimir/packaging/mimir.service`, `macha/systemd/macha.service`,
  `toms/deploy/toms-api.service`, `kvasir/debian/kvasir.service`
- `rpiledconfig/.editorconfig`

From outside, copied into `parsetree/test/data/ini/` at pinned tags (decision 31;
the sizes below are of an earlier, unpinned fetch, and the data README has the
true ones):

| File | Size | Why | Licence |
|---|---|---|---|
| `php.ini-development`, from the php-src repository | 70 KB | 1,877 lines, 33 sections, 1,426 `;` comment lines, quoted values. Comment-heavy, so a hard round trip | PHP License |
| `apps/openssl.cnf`, from the openssl repository | 13 KB | 400 lines, 26 sections, `#` comments, 121 keys | Apache-2.0 |

Between them they cover both comment styles. Neither is large: INI data for
throughput is made by repeating them, or generated.

### Bencode

Nothing in the maintainer's projects. Torrent files are bencode and hold binary
piece hashes, so a published torrent of an openly licensed distribution image
serves. Not fetched yet: fetched into the build tree when the bencode work starts.

### Noted for the learner, later

`miach/workshop/cyclone10lp/10cl025/evidence/sta-timing/cfg/*.cfg`: up to 16 MB
each, in miach's own line-oriented format (`miach-configuration 1`). Not INI, and
not for any of the seven plugins, but a real document in a format no plugin knows,
which is what a grammar learner is for.
