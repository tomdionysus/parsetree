# parsetree: the plan

## Resume here

2027-01-01. The design is `TODO/2027-01-01-design.md`; the decisions below number 25.

Step 0, the scaffold, is done and committed on `develop` (not pushed): 7 tests
pass, `tools/ci.sh check` and `tools/ci.sh package` pass on the laptop. The other
CI steps (release, clang, asan, coverage) have not been run anywhere: they need
Debian's tools, and the hosted CI runs only after a push. See `COMPLETED.md`.

**Next, not yet started: copy the test data** (decision 22). Before a file is
copied it is searched for names, addresses, hostnames, callsigns and serials, and
its own licence and origin are noted in `parsetree/test/data/README.md`. Cautions:
`corvus-radioberry/driver/kernel/radioberry.c` may derive from the upstream
Radioberry driver and carry another person's name and callsign; the two
`blackraven_ftx` CSV files are radio logs and may hold callsigns; the OpenAPI YAML
may name hosts. Of the eight 44 MB miach reports one is enough. Whether to commit
the data is the maintainer's to say: it was not part of "Scaffold and commit".

After that: step 1 waits on the maintainer having read the design.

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

1. **Read the design**, `TODO/2027-01-01-design.md`.
2. **Whether to commit the copied test data**, once it is copied and searched.
3. **Fetched public data and "self-contained".** The INI files, three.js, test262
   and the other conformance suites are fetched into the build tree, not copied
   (decision 18 and the design, section 11). Should the small ones (the two INI
   files) be copied into the repository too, with their licences?
4. **The badges in `README.md`.** The house standard's four badges name the
   GitHub account in their addresses. They are left out until the maintainer says
   the account may be named in a tracked file.
5. **The truncated note.** One answer's note arrived as "Are you" and no more.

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

Found 2027-01-01 by a search of `~/devroot`. Nothing has been copied yet; all of
it is to be (decision 22).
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
| `corvus-lora/docs/gateway/openapi.yaml` | 57 KB | 458 flow mappings inside block style |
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
| `corvus-lora/src/ui/ui.c` | 30 KB | ESP-IDF firmware, macro-heavy |
| `corvus-lora/src/radio/sx1262.c` | 16 KB | A device driver |
| `anghammarad/anghammarad/test/plugin/test_identity_plugin.c` | 9 KB | Hosted C |
| `tenkai/tools/amiga/native/a500/main.c`, `trackdisk.c`, `custom.c` | 13 to 25 KB | Hosted C |

All of it needs preprocessing first, and the kernel and ESP-IDF files can only be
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
- `corvus-lora/sdkconfig.defaults` (`key=value` with no sections)

From outside, fetched 2027-01-01 into `build/fetched/ini/` (the build tree, never
the repository):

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
