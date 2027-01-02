# parsetree: the plan

## Resume here

2027-01-02. The design is `TODO/2027-01-01-design.md`; the decisions below number 55.

Done and pushed, with gates in `TODO/COMPLETED.md`: the engine, tree, writer,
grammar builder, the compile-time checks (decisions 36 to 39, 46), the pattern
state, the JSON plugin with JSONTestSuite conformance, `parsetree-bench`, the
guides, and the writer's timebox. JSON against RapidJSON (laptop, MB/s, parse /
tree / write): 254 / 230 / 78-89 against 346 / 262 / 307. The target (decision
42) is not met; speed work waits for the plugins (decision 44).

**Now (2027-01-02): C99 step 2**, struct, union and enum specifiers, designed
(step 6 below) and not yet built; steps 1a and 1b (declarations, declarators,
function definitions, blocks, braced initialisers and designations) are done,
pushed, and passed the hosted CI. Nobody waits on anything; the maintainer
has two discussions open (parsers on parsers, tree-sitter) and has not yet read
the design as decisions 51 to 55 changed it.

**In progress: the C99 plugin**, the hard slice first (the typedef ambiguity, declarators,
precedence). It needs the rest of the design's instruction set (sections 3, 4,
5, 6 and 9); steps 1 to 4 below are built. In order, each with its tests from the
design, the compile-time checks taught each new kind and action, and the writer
replaying it (section 7):
1. Done: frame registers (decision 48). `frame(i)` names one, `reg(i)` a
   global one; the engine and the writer save the frame before a call's
   actions and restore it on `ret`, in the workspace's frame store.
2. Done: `compare` (decision 49), `compare(r, with, less/equal/greater)`.
3. Done: `wrap(kind, count)` (decision 50) and `infix` (decision 51).
4. Done: symbol tables (decision 52): `declare`, `lookup`, `scope_push` and
   `scope_pop` over `table(i)`, the table in `symbols.h`, the limit
   `Limits::symbols`.
5. Not needed for C99: `retag` changes kinds and not depth, and the C
   ambiguities differ in depth. One seek question is open, below.
6. **Next: the C99 hard slice itself**: preprocessed source, strict C99
   (decision 21), tests from the standard's Annex A grammar.
   Built and pushed: expressions (Annex A.2.1) as expression statements, in
   `plugins/c99/`, with 11 tests from 6.5 and A.2.1 (gates in `COMPLETED.md`).
   Also built and pushed: string literals and character constants (6.4.5,
   6.4.4.4) and universal character names in identifiers (6.4.3), 17 tests in
   all. Not in it yet, since they need declarations: casts, `sizeof` of a type
   name, compound literals. Stated deviation: the left of an assignment may
   be any expression. Next, in order: declarations with the symbol table
   (specifiers, declarators, typedef names), then casts and `sizeof (type)`;
   statements and function definitions; then the open question below.
   The shape of a string, `string(quote characters quote characters ...)`,
   was forced by the writer's one event of lookahead: two designs were refused
   first (a node per prefix, then a `wrap` joining adjacent literals; see
   `COMPLETED.md`). A `wrap` whose count is a register would also have given a
   flat string without the quote leaf: a second case for the open question.
   Where the work stands (2027-01-02): decision 55 is built and pushed (a
   `wrap` counted by a register, and `add`; gates in `COMPLETED.md`). Next:
   declarations, of which nothing is written. There is no wrapper node per
   block item: children are counted in a frame register and the declaration,
   statement or type name is wrapped at its end.
   Notes for whoever resumes:
   - Once the top level is a translation unit, `a = b;` at file scope is no
     longer C. The expression tests then wrap their input in a function body
     (`void f(void) { ... }`) and render the compound statement's children; one
     test checks the shell; the end-of-input tests use whole trees.
   - The writer (`writer.h`, `Events`): a wrapped node is entered with no
     event, and where its children end it is a wrap event carrying its kind.
     So a `wrap` does tell two outcomes apart, by kind, but only at the node's
     end, never at its start.
   - The register-counted `wrap` (decision 55) has three uses: the `(` of a
     declarator, a declaration whose first token is a typedef name, and
     perhaps a flat string without the quote leaf (not planned; the string's
     shape is pushed and tested).
   **The design for declarations** (worked out 2027-01-02, nothing built, so
   not decisions; it replaces every earlier finding on them).
   - What the check knows of the bytes ahead (`grammar.h`, `Ahead` and
     `step`, read 2027-01-02): after a key of a `Match`, anything; after its
     `no_match`, the same set less each byte that is a whole key, unless a
     key beginning with it ends in the boundary (`sure_bytes`, since step 1a;
     before, it narrowed only when every key was one byte); after a `Pattern` matches, its follow
     set; after its `no_match`, the set less its lone bytes; a `Take` of 0
     passes the set through; a `Span` leaves the complement of its set. So
     the `no_match` of a keyword `Match` is still weighed against every arm
     after it, letters included: two paths that differ only in which keyword
     did not match must differ by an event or a `Compare`.
   - Rules met, all from the engine as it is:
     - Every register action on a `call` arm sets the callee's frame. The
       caller's count is raised in the resume state, a `Take` of 0 (as
       `Prefixed` and `Joined` are).
     - Two arms of one state with the same leaf kind are refused, so
       `typedef` has a leaf kind of its own (its arm sets the declare tag).
     - A token the writer cannot recover in one event is a leaf: the `(` of
       a declarator (`open_paren`), the `,` between declarators and in an
       initialiser list (a trailing one is legal there), the `=` of an
       initialiser and a designation (`equals`).
     - Where a wrap would be the first event of two arms (`,` and `)` after
       a parameter), wrap in a `Take` of 0 before the delimiter is read.
     - `declare` reads the state's text, so it can only stand in the state
       that read the name, before any `Compare`. It is needed only where a
       name is a declarator's whatever the table says (a type specifier was
       seen; after a `*`; in a bracket of a declaration; after a comma). Where
       a lookup ran and the name is not a typedef name, declaring it an
       ordinary name changes nothing, so nothing is declared.
   - Registers. Frame: 0 minimum precedence; 1 under `sizeof` (with casts);
     2 N, a pointer's children; 3 C, 1 with no core yet and 2 with one, the
     count of a suffix's wrap; 4 K, the children of a declaration or of a
     parameter; 5 P, the children of `parameters`; 6 TS, a type specifier was
     seen; 7 D, the declare tag (1 under `typedef`, else 2); 8 A, 0 a name
     is required, 1 none allowed (type names), 2 either (parameters); 9 LP,
     this list pops its scope at `)`; 10 TOP, set 1 by the translation unit
     on the call, 0 on a body's call and at every list. Global: 0 the lookup;
     1 F, the declarator so far is a bare name (set at a name, cleared at a
     pointer's wrap and every suffix); 2 DEFER, a parameter scope is open.
   - Shapes (all wraps unless said): `declaration` (counted K) holds the
     specifier leaves (`storage_class`, `typedef_keyword`, `type_specifier`,
     `type_qualifier`, `function_specifier`, or `typedef_name` round an
     identifier), then declarators with `comma` leaves between, no
     `specifiers` node (the name is a leaf before it is known for a
     specifier, and a wrap takes only the last children). Declarators nest as
     expressions do: `pointer` (counted N: `star`, qualifiers, inner),
     `array_declarator` and `function_declarator` (counted C: core, then an
     opened `bounds` or a `parameters`), `group` (2: `open_paren`, inner),
     `parameters` (counted P: `open_paren`, each `parameter` counted K, or
     identifiers, `ellipsis`), `init_declarator` (3: declarator, `equals`,
     initialiser), opened `initializer_list` with `comma` leaves and
     `designation` (counted: opened `subscript`s, `accessor` and name pairs,
     `equals`), `function_definition` (counted K plus the opened
     `compound_statement`). No empty leaf for an absent abstract declarator.
   - The machine. A declaration is a call from the translation unit or a
     block item, whose arm emits the first leaf and sets K, TS, D; it returns
     at `;` or after a body. A declarator is always a call made after its
     first token is read (`*` to `PointerTail`, `(` to `GroupStart`, `[` to
     the array states, a name to `Suffix`), so it always leaves one node and
     the caller counts 1 in a `Take` of 0. `GroupStart` decides bracket or
     parameter list (6.7.5.3p11): `)`, a specifier keyword, or with A not 0 a
     typedef name, is a list; with A 0 a name is the declarator's whatever
     it is. A block item that begins with an identifier: leaf, lookup,
     `Compare`; a typedef name starts a declaration, any other name enters
     the expression at `Postfix` by `call<Postfix, StatementEnd>`.
   - Scopes. A list pushes at `(` and pops at `)`, except the list of a
     function being defined: F 1 and TOP 1 when its `(` is read. That one
     stays open, DEFER is set, and after the declarator returns a `Compare`
     on DEFER chooses a state where `{` keeps it for the body (whose `}`
     pops) and `;`, `,`, `=` pop it. A body's `{` elsewhere pushes.
   - Stated deviations to write in the header: a name is in scope from its
     identifier, not from the end of its declarator (6.2.1p7); a name
     declared with no type specifier (6.7.2p2) is not entered as a typedef
     name; a keyword is taken as a name where only a name can stand
     (6.4.1p2), a known laxness to close later with a keyword `Match` before
     each name; a non-typedef identifier at file scope is an `error` node
     (no implicit int); a body after any first declarator is taken.
   - Undecided: `[*]` against `[*p]`. The star's leaf is emitted before the
     `]` is seen, and it cannot be `prefix_operator` if `no_match` reaches
     `Operand`'s arm with the same leaf. Choices: a leaf kind `star` there
     (then `[*p]` is `unary(star p)`, unlike `*p` elsewhere), or leave `[*]`
     as `unary(pre miss)` and state it. Also undecided: struct members must
     not be declared (a tag of 0, a `Compare` on D before the name, or name
     states of their own).
   - Steps, each a passing commit: (1a) translation unit, specifier keywords
     and typedef names, declarators, parameters, an assignment-expression as
     initialiser, function definitions, compound statements of declarations
     and expression statements, with the expression tests moved into a
     function body; (1b) braced initialisers and designations; (2) struct,
     union and enum specifiers; (3) type names, casts, `sizeof (type)`,
     compound literals; (4) statements; K&R declaration lists after that.
   - **Steps 1a and 1b are done** (2027-01-02; gates in `COMPLETED.md`).
     Next, step 2: struct, union and enum specifiers.
   - **Step 2, the design (worked out 2027-01-02, nothing built yet).** No
     engine change: `declare` with tag 0 would hide an outer name, so members
     are kept out of the table by the plugin.
     - Members get tag 0. A `Compare` on `tag` before each of the three states
       that declare (`DeclaratorName`, `PointerName`, `GroupName`) picks a twin
       without `declare` for tag 0: `SpecifiersWhich` greater and
       `NextDeclarator` no_match/end go to `DeclaratorWhich`; `PointerTail`
       no_match/end to `PointerWhich`; `GroupWhich` less/equal to
       `GroupNameWhich`. `DeclaratorDone` less goes to `EndWhich`, a `Compare`
       on `tag`: 0 to `MemberEnd`, else `Deferred` (the tag first, since a
       struct may stand in a deferred parameter list).
     - Enumeration constants are ordinary identifiers (6.2.3): declared with
       the constant tag 2. Struct tags are not declared or looked up.
     - Keys `struct_keys = on("struct", "union")`, `enum_keys = on("enum")`, at
       every first-specifier place (External, Item, GroupStart,
       ParameterFirst, ParameterAfterComma, Members) with `declaring(...)`, and
       in `Specifiers` with `add(children, 1) >> set(typed, 1)`. The arm opens
       `struct_specifier` (or `enum_specifier`) and emits `struct_keyword` (or
       `enum_keyword`); the specifier states run in the declaration's frame
       (a call from External and the parameter states, a go from Item and
       Specifiers) and end with `close() >> go<Specifiers>()`.
     - Struct: `StructTag` (name pattern: identifier leaf, then `StructBody`;
       no_match `StructOpen`); `StructBody` (`{` opens `members`,
       `set(named, 0)`, `call<Members, StructDone>`; else close); `StructOpen`
       (the same, but else a `missing_name` leaf, then close); `StructDone`
       (Take 0: close, go Specifiers). `Members` (Match, boundary word): `}`
       closes and returns; the first-specifier arms with tag 0, each
       `call<Specifiers or StructTag or EnumTag, Members>`; no_match
       `MemberType` (name, lookup) then `MemberTypeIs` (typedef name: a
       declaration; else as External: `call<Unspecified, MemberBad>`, an error
       node); `MemberStray` (span up to `}` or space; stray leaf); end an
       unclosed leaf, close, return.
     - `MemberEnd` (Match): `;` wraps `declaration` and returns; `,` a comma
       leaf, `add(children, 1)`, `set(named, 0)`, go `NextDeclarator`; `:` a
       `colon` leaf, `call<Operand, BitFieldWhich>` at precedence 3; else
       `MemberEndStray` (as `DeclarationStray`, back to `MemberEnd`).
       `BitFieldWhich` (Compare on `named`, a new frame(12) set 1 in
       `AfterDeclarator`): 0 `wrap(bit_field, 2) >> add(children, 1)`, 1
       `wrap(bit_field, 3)`: the declarator, colon and width are one node.
     - Enum: `EnumTag`, `EnumBody`, `EnumOpen` as for struct, `{` opening
       `enumerators` then `EnumFirst` (`}` an empty list, an error node);
       `EnumeratorName` (identifier, `declare(symbols, 2)`; no_match
       `missing_name`); `EnumeratorValue` (`=` leaf `equals`,
       `call<Operand, Enumerated>` at precedence 3; `Enumerated` wraps
       `enumerator` of 3); `EnumNext` (`,` comma leaf to `EnumItem`, whose
       `}` is the trailing comma's close; `}` closes both nodes, go
       Specifiers); `EnumStray` (span up to `,;}` or space, joined in an
       error node of 2; before `;` or the end, unclosed and both closes).
     - New kinds: `struct_specifier`, `struct_keyword`, `members`,
       `bit_field`, `enum_specifier`, `enum_keyword`, `enumerators`,
       `enumerator` (66 in all). A member declaration is a `declaration`.
     - Stated deviations to add: a member declaration may hold any
       specifier (under typedef its names are declared).
     - Tests from 6.7.2.1, 6.7.2.2, 6.7.2.3 and their EXAMPLES, with
       typedef names beside members of the same name.
   - How the built machine differs from the design above (where they
     differ, this holds):
     - A statement or block item is a call that leaves one node: `Block`
       takes `}` or calls `Item`, resuming at `Block`. A declaration in a
       block runs in the item's frame and returns at its `;`. `StatementEnd`
       returns. Sub-statements (step 4) will call the same way.
     - `Item` reads the first token of an expression itself, so it carries
       the operand's four arms (bracket, prefix operator, the two quotes),
       with two resume states (`ItemParen`, `ItemPrefixed`) that call on
       into `Postfix` or `Question` with the comma's precedence and resume
       at `StatementEnd`. Reason: a name pattern would take `sizeof`, and a
       key in `Item` beside the same leaf reached through `no_match` is one
       event from two outcomes, which the check refuses.
     - A parameter is wrapped by a `Compare` on the abstract register when
       its declarator ends (0 a declaration, 2 a parameter), so it ends
       before the comma or bracket with no extra state.
     - `no_match` and `end` of one state go to one stray state with no
       actions, and the stray state's `no_match` and `end` carry the same
       actions: otherwise `unclosed` is the first event of two outcomes.
     - No `missing_name` for an absent declarator name: a declarator may be
       abstract anywhere (a stated deviation). A declaration in a frame with
       no name simply has no declarator child.
     - An external declaration that begins with a name that is no typedef
       name: a declaration without specifiers, inside an `error` node.
     - A junk byte at file scope is a `stray` leaf up to whitespace.
     - `[*]` is left as a unary operator without its operand, stated.
     - Test helpers planned: `whole(input)` renders the root's children;
       `parse(input)` puts the input in `void f(void) {` and `}` and renders
       the compound statement's children; a third leaves the brace off for
       the end-of-input cases, whose expected text gains the block's
       `unclosed''`.

**Done, from the maintainer (2027-01-02):** the languages and formats Argus
handles are on the roadmap: the design's section 12 ("After the seven") and
section 13 step 5, "Next" and "Ordered work" here, and the README. Added as
planned and not built: C beyond C99, C++, JSX, TypeScript, TSX, Markdown, CMake,
Rust, Python and Shell. JSON, YAML, C99 and JavaScript were there already.
They come after the seven, and the first release does not wait for them (the
maintainer's answer, 2027-01-02).

**Done (decisions 53 and 54):** nothing under `parsetree/` names a language, and
each plugin is `plugins/<name>/` with a target and install component of its own.
Gates in `COMPLETED.md`.

**Open with the maintainer (2027-01-02), a discussion and not a decision:**
whether parsers depend on parsers (multi-level), or grammars are decomposed
into shared, layered libraries. This session's view, given in reply: shared
fragments at compile time for families (C and C++; JavaScript, TypeScript and
TSX), one flat machine per language so the checks see all of it; nesting at run
time only for one language inside another (fenced code in Markdown), wired by
the caller and never by one plugin naming another. Design section 15 lists it.

Next, in order:
1. The other plugins (decision 44): JavaScript, then YAML. Speed work waits.
2. After the plugins (decision 45): design tree editing.
3. Later, towards decision 42: the writer on the cluster, five runs a side; its
   cache into the workspace; then design section 10 (dispatch, trie layout,
   scanning), each general (decision 43) and kept only if measured to help.
4. After the seven: the languages Argus reads that the seven do not cover (the
   design, section 12, "After the seven"): C beyond C99, C++, JSX, TypeScript,
   TSX, Markdown, CMake, Rust, Python, Shell. Planned, not designed; their
   order is not set, and how grammars share and nest is open (above).

Known gap: the writer writes a `take` leaf's text without checking its length
against the count (design section 7 says it writes the count from the text).
Nothing needs it until tree editing (decision 45), where it belongs.

Who waits on what. The maintainer has this session's replies to two
discussions (parsers on parsers against layered libraries; how the strategy
differs from tree-sitter) and has not yet answered them; nothing waits on the
answers until the first plugin after the seven. Raised in the second reply and
not decided: a consumer cannot load a language at run time, since a grammar is a
template argument; if Argus wants that, a type-erased language handle is to be
designed. The maintainer has yet to read the design, which decisions 51 and 52
have since changed (`lookup` is an action, not a state; the run-time table is a
hash), and has set the speed target (decision 42). The hosted CI passed on
symbol tables (0dd0706) and on the layout commit (d689199), all nine jobs each;
on the C99 expressions commit (9fb0f96) and the string literals commit
(5355774) likewise. Argus 0.2.0-rc.3 is connected; its
session owes nothing.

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
    250,000 steps of Clang's default 1,048,576. The maintainer chose to keep
    it (decision 46), by splitting the work into separate evaluations.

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

47. Compile time is not a concern unless it reaches hours. Seconds or minutes
    for a large plugin are accepted, and are not optimised at the cost of the
    checks or of anything else. Why: it is paid when building, never at run
    time, and a project can keep a plugin behind one source file of its own.
    The maintainer's ruling, 2027-01-02. The limits of decision 37 still hold:
    they are about whether a plugin builds at all, not how long it takes.

48. Frame registers: a `call`'s transition saves the caller's frame before its
    own actions run, so `set(frame(i), v)` on the call sets the frame of the
    state called, which otherwise starts with its caller's values; `ret`
    restores the caller's frame. Global registers (`reg(i)`) are never saved.
    The frames live in the workspace, grown on first use to return depth x the
    grammar's frame registers, so a grammar without them costs nothing. The
    writer replays every register action the same way, from the leaf's text or
    the match's key. Why: this is how an operand's minimum precedence, or a
    block's indentation, is handed to the state called (design sections 3 and
    5) without an action of its own; saving after the actions would make the
    call's sets vanish on return and need a second action to pass a value.

49. A `compare` state reads nothing and has no skip rule. The writer decides it
    from the registers it replays, not from the events ahead, and keeps no
    cached choice for it; so the reversibility check does not ask its outcomes
    to differ by events. Every other check treats each of its outcomes as
    possible, consuming nothing: a register-blind over-approximation, safe
    because a state before it still needs outcomes whose events differ along
    every path, compare outcomes included. The cost: a loop through compare
    states that consumes nothing is refused even when the registers would end
    it. Why: this is the design's section 7, and the YAML indentation it is for
    (section 12) needs outcomes that send the same events.
50. `wrap(kind, n)` makes a node after its children: the open node's last n
    children, or all it has if fewer, become its children (n at least 1). The
    tree builder keeps every subtree one contiguous range of the array, so it
    finds the sibling before a child with no stack (from the range's start, one
    record back, up the parents); grammars that do not wrap pay nothing. The
    array is therefore not in preorder, and consumers follow the links. A kind
    that is wrapped is never opened nor made a leaf (the check
    `kind_opened_and_wrapped`), so the writer knows a wrapped node by its kind:
    it enters it with no event, and gives a `wrap` event where its children
    end, which a wrap action fits when the node has n children, or fewer and is
    its parent's first child. Only a sink whose grammar wraps needs the method.
    Why: the design's section 6, and the left-associative operators of C99 and
    JavaScript, whose left operand is read before the operator is known.
51. `infix(min, operators(left(text, prec), right(text, prec), ...), taken,
    no_match)` is a state kind: it takes the longest operator of its table at
    the cursor if its precedence is at least register `min`, and is otherwise
    no_match with nothing consumed, at the end of input too. It does not fall
    back to a shorter operator. It has a boundary as a match has, and no fold.
    `precedence(reg)`, a configuration error outside the taken arm (the check
    `precedence_outside_taken`), sets a register to the right operand's
    minimum: the precedence for a right-associative operator, one more for a
    left. The writer chooses the outcome by events as for any state, finds the
    operator from its leaf or the table's single operator, and refuses one not
    in the table or below the replayed minimum. Known gap, for tree editing:
    the writer does not check the boundary or the longest match of an edited
    operator. Why a kind of its own: precedence climbing must see an
    operator's precedence before consuming it, which match then compare cannot
    do, and per-level match states cannot refuse a longer operator such as
    `<<=` at the `<<` level.
52. Symbol tables are four actions and no state kind: `declare(table, tag)`
    (the tag a constant or a register), `lookup(table, reg)`, `scope_push(table)`
    and `scope_pop(table)`, each taking its state's text as the name. `lookup`
    sets a register to the tag of the innermost declaration, or 0, and a
    `compare` state decides on it. An empty text declares nothing and looks up
    as 0; a pop with no scope open does nothing. The table is a hash of the
    name chained through the declarations, not a ternary search tree, and its
    declarations and open scopes together are bounded by one limit,
    `Limits::symbols`. Why an action: the design's first form, a lookup state
    reading "the last span", made a state depend on what an earlier state had
    read, which a compare in between erases and the writer would have had to
    track; as an action it uses the token the writer already replays for
    `capture`, and the checks need nothing new. Why a hash: the names are spans
    of the input, so it needs no node per byte, one limit bounds it, and
    leaving a scope is one unlink per declaration. The maintainer's ternary
    search tree (decision 3) is for the keys known at compile time, and stays.
53. No language-specific code in the root (the maintainer, 2027-01-02: "No
    language specific code can be in the root."; and, relayed by the Argus
    session, "it should be possible to write a plugin without recompiling the
    base"). Asked which root, the maintainer chose the core tree, tests too:
    nothing under `parsetree/` names a language or includes a plugin. The
    library's own tests use grammars written in the tests; each language's
    tests, conformance test, data and fuzz target live with its plugin. No list
    of languages is kept in the core: the test `Layout.TheCoreNamesNoLanguage`
    reads the languages from the directory names under `plugins/` and fails on
    any of them as a word, or a plugin's include, in any file under
    `parsetree/`. `bench/` and `tools/` are composition roots and may name
    plugins.
54. Each language is a directory and a target of its own (the maintainer,
    2027-01-02, choosing it when asked; his words in the Argus session, relayed:
    "It should be possible to install parsetree for a single language or a small
    subset of languages, with no plugins to support unnecessary ones."). A
    plugin is `plugins/<name>/` with `include/parsetree/plugins/<name>.h`,
    `test/`, `test/data/` and `fuzz/`, the CMake target `parsetree::<name>`, an
    install component `<name>` and an export file of its own; the library is the
    component `core`. `parsetree::plugins`, the one target for all, is gone. The
    package configuration includes whichever plugins' export files are
    installed, so `find_package(parsetree COMPONENTS json)` fails where json is
    not. Pieces a family of languages shares get a directory and target of
    their own that the members depend on (none exists yet).
55. A `wrap` may take its count from a register (the maintainer, 2027-01-02,
    by dialog: "Count from a register"), with an action `add(register, n)` to
    keep the count. General, not C's: it builds any node bottom-up round
    children whose number the input decides. Chosen over a wrapper node opened
    before every block item and external declaration (one more node per
    statement and declaration, and the declarator `(` of 6.7.5.3p11 left as a
    stated deviation). The writer replays the register, as it does for
    `compare`. Built: the count is in the wrap action's value with a bit that
    marks a register, so a counted and a constant wrap of a kind are one event
    to the checks and the writer. A count of 0 makes an empty node after the
    last child; over 0xFFFFFFFF it takes all.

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
7. After the seven: the languages Argus reads that the seven do not cover (the
   design, section 12). Planned, not designed.

Heavy builds and test runs go on the build cluster, claimed on the board.

## Test data

Found 2027-01-01 by a search of `~/devroot`. What is copied is listed, with origin
and licence, in `plugins/test-data.md`; what is held back and why is under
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

From outside, copied into `plugins/ini/test/data/` at pinned tags (decision 31;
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
