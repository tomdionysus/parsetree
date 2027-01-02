# Writing a parser plugin

A plugin is a grammar: a set of states, written as C++ types, that the compiler
turns into constant tables. It has no code of its own. There are no callbacks, no
hooks and no hand-written scanners. Everything a plugin does is said with the
parts on this page. The checks run at compile time, so a grammar that compiles
is also one whose trees the writer can turn back into their source.

The worked example is [`examples/settings.h`](examples/settings.h), a grammar for
`name = value` files. `parsetree/test/docs_test.cpp` compiles it and runs it, so
what this page says about it is tested. The JSON plugin,
`plugins/json/include/parsetree/plugins/json.h`, is the full-sized example.

## The parts

The parser is always in one state. Each state does one kind of work at the
cursor and then reports an *outcome*. For each outcome the grammar gives one
*arm*:

```cpp
outcome >> action... >> move
```

An arm's *actions* send events to the tree. Its *move* says where the parse goes
next. Whitespace and comments go in a state's *skip*, and the parser reads them
before the state's own work.

### The seven kinds of state

| Kind | Reads | Outcomes, in this order |
| --- | --- | --- |
| `Match` | The longest of its keys, from a trie | `on(keys...)` once per key set, then `no_match`, `end` |
| `Until` | Everything up to the first of its terminators | `on(terminators...)` once per set, then `end` |
| `Span` | A run of bytes from one byte set | `matched`, `no_match`, `end` |
| `Pattern` | The longest match of a pattern | `matched`, `no_match`, `end` |
| `Take` | A fixed number of bytes, or the number in a register | `done`, `end` |
| `Compare` | Nothing: it compares a register with a number or a register | `less`, `equal`, `greater` |
| `Infix` | The longest of its operators, if its precedence is at least a register's value | `taken`, `no_match` |

What each outcome means:

- `Match`:
  - An `on(...)` outcome means one of its keys matched, and the cursor moves
    past that key.
  - `no_match` means none matched, and nothing is consumed.
  - `end` means the input ran out first.
  - `static constexpr ByteSet boundary` keeps a key from matching when its last
    byte and the byte after it are both in the set. With a word boundary, `if`
    does not match the start of `iffy`, and the state reports `no_match`; it
    does not fall back to a shorter key.
  - `static constexpr bool fold = true` matches ASCII letters in either case.
- `Until`:
  - An `on(...)` outcome means its terminator was found. The state's text is
    what lies before the terminator, and the cursor moves past the terminator.
  - `end` means the input ran out, and the text is the rest of the input.
  - `static constexpr int escape = '\\'` makes the byte after the escape
    content, so `\"` does not end a string.
- `Span`:
  - `matched` means at least `min` bytes of the set were read. `min` defaults
    to 1, and `static constexpr std::uint32_t min = 0` lets the run be empty.
  - `no_match` means fewer than `min` were found, and nothing is consumed.
  - `end` means fewer than `min` were found because the input ran out.
  - With `min = 0`, `matched` is the only outcome that can happen. The other two
    still need arms.
- `Pattern`:
  - `matched` is the longest match.
  - `no_match` consumes nothing.
  - `end` takes the rest of the input when the input runs out partway through a
    match.
  - A pattern that can match nothing always matches.
- `Take`:
  - `done` means the count was read.
  - `end` means the input ran out first.
- `Compare`:
  - `less`, `equal` or `greater` is the register's value against the other,
    as unsigned numbers. Nothing is consumed, and the state's text is empty.
  - It has no skip rule, since it reads nothing.
  - The writer decides it as the parse did, from the registers it replays, so
    its outcomes may lead to the same tree. The checks do not know the
    registers: a loop through compare states that consumes nothing is
    rejected even if the registers would end it.

Every outcome needs exactly one arm, including outcomes that cannot happen at
that point in the grammar. `stop()` is the usual arm for those.

A state is a struct:

```cpp
struct Value : Span {
  static constexpr auto skip = spaces;           // optional
  static constexpr std::uint32_t min = 0;        // an option of Span
  static constexpr auto rule = span(line_bytes,
      matched  >> leaf(Kind::value) >> close() >> go<Line>(),
      no_match >> stop(),
      end      >> stop());
};
```

Each kind has its own rule function:

- `match(arms...)`
- `until(arms...)`
- `span(set, arms...)`
- `take(count, arms...)`, where `count` is a number, `reg(i)` or `frame(i)`
- `pattern(p, arms...)`
- `compare(r, with, arms...)`, where `r` is a register and `with` a number or
  a register
- `infix(min, operators(left("+", 4), right("=", 1), ...), arms...)`, where
  `min` is the register holding the minimum precedence

### Expressions: `Infix`

An `Infix` state reads a binary operator by precedence climbing. Each operator
has a precedence (a higher one binds tighter) and is `left` or `right`
associative.

- `taken` means the longest operator at the cursor has a precedence of at
  least the register's value. The cursor moves past it, and the state's text
  is the operator.
- `no_match` means there is no operator there, or the longest one binds more
  loosely than the minimum. Nothing is consumed, so a caller's `Infix` sees
  the same operator. The end of input is `no_match` too. The state does not
  fall back to a shorter operator: at `<<=`, a table holding `<<` and `<<=`
  tries `<<=` only.
- `static constexpr ByteSet boundary` works as it does for a `Match`, for
  operators spelled as words (`in`, `instanceof`).
- `precedence(r)`, allowed only in the `taken` arm, sets register `r` to the
  minimum for the operator's right operand: its own precedence if it is
  right-associative, one more if it is left-associative.

The usual shape keeps the minimum in a frame register, so each call has its
own and a return brings back the caller's:

```cpp
struct Operand : Span { /* reads an operand, then go<Op>() */ };
struct Op : Infix {
  static constexpr auto rule = infix(frame(0),
      operators(right("=", 1), left("+", 4), left("-", 4), left("*", 5)),
      taken >> leaf(K::op) >> precedence(frame(0)) >> call<Operand, Join>(),
      no_match >> ret());
};
struct Join : Take {
  static constexpr auto rule = take(0u, done >> wrap(K::binary, 3) >> go<Op>(), end >> stop());
};
```

`1+2*3` is then `binary(1 + binary(2 * 3))`, and `1-2-3` is
`binary(binary(1 - 2) - 3)`. The register starts at 0, which admits every
operator.

The writer accepts an operator leaf only if its text is one of the state's
operators and its precedence is at least the minimum at that point, so a tree
that no parse would yield (a left-associative `1+(2-3)` with no brackets) is
refused. It does not yet check the boundary or that a longer operator would
not have matched the written text; that belongs to tree editing.

### Actions

| Action | Event |
| --- | --- |
| `open(Kind::k)` | Opens a node of kind `k` |
| `leaf(Kind::k)` | A leaf of kind `k` holding the state's text (it may be empty) |
| `close()` | Closes the innermost open node |
| `wrap(Kind::k, n)` | The open node's last `n` children, or all it has if fewer, become the children of a new node of kind `k`, which takes their place |
| `wrap(Kind::k, r)` | The same, with the count the value of register `r` when the action runs |
| `set(r, v)` | Sets register `r`, a `reg(i)` or a `frame(i)`, to `v` |
| `add(r, v)` | Adds `v` to register `r` |
| `capture(r)` | Sets register `r` to the state's text read as a decimal number |
| `length(r)` | Sets register `r` to the length of the state's text |
| `precedence(r)` | In an `Infix` state's `taken` arm: sets register `r` to the minimum precedence for the operator's right operand |
| `declare(table(t), tag)` | Declares the state's text as a name in symbol table `t`, with `tag`: a number, or a register whose value is used |
| `lookup(table(t), r)` | Sets register `r` to the tag the state's text was last declared with in table `t`, or to 0 |
| `scope_push(table(t))` | Opens a scope in table `t` |
| `scope_pop(table(t))` | Leaves table `t`'s innermost scope, and forgets what was declared in it |

- The state's text depends on the kind of state:
  - a `Match`: the key;
  - an `Infix`: the operator;
  - an `Until`: the content before the terminator;
  - a `Span`, `Pattern` or `Take`: what it read.
- `wrap` builds a node after its children, which is how an operator joins the
  operand already read to the one after it: `1+2+3`, with a `wrap(K::sum, 2)`
  after each right operand, is `sum(sum(1 2) 3)`. It counts children, not
  tokens, and reaches only the children of the node open now. The writer
  replays it when the tree's node of that kind ends and it has `n` children,
  or fewer and is its parent's first child.
- A `wrap` counted by a register builds a node whose number of children the
  input decides: a list, a declaration, anything known for what it is only at
  its end. Count each child as it is made, with `add(r, 1)`, and wrap with
  `wrap(K::list, r)`. Use a frame register where the thing nests: set it to 0
  on the call, and count the returned node in the caller after the return. A
  count of 0 makes an empty node after the last child; a count over 0xFFFFFFFF
  takes all the children. The writer replays the register and checks the node
  has that many children. `engine_test.cpp` has both forms (`lists`, `groups`).
- A wrapped node has no event where it begins, only where it ends. The writer
  cannot use it to tell two outcomes apart at its first child: something
  before or in the first child must differ (a leaf for the opening bracket,
  say).
- Text the state consumed that no leaf holds is sent as a *literal*. An until's
  terminator is sent as a literal.
- Registers are unsigned 64-bit, 0 to 255 of each sort. A `Take` reads its
  count from one, which is how length-prefixed data is parsed.
- `reg(i)` is a global register: one value for the whole parse.
- `frame(i)` is a frame register: each call has its own. A `call`'s transition
  saves the caller's frame before its actions run, so a `set(frame(i), v)` on
  the call sets it for the state called; the state called otherwise starts
  with its caller's values. `ret` puts the caller's frame back. This is how a
  value, such as a block's indentation, is handed down a recursion. `engine_test.cpp` has a
  netstring grammar that does this.

### Symbol tables

Some grammars cannot tell what a name is from the text around it: in C,
`a * b;` declares a pointer if `a` was made a type by a `typedef`, and is a
product if not. A symbol table is how a plugin remembers. It maps a name to a
number, the tag, and it is written while the parse runs.

```cpp
struct TypeName : Span {   // the name a typedef declares
  static constexpr auto rule = span(Ident,
      matched >> leaf(K::name) >> declare(table(0), 1) >> go<AfterName>(), ...);
};
struct Name : Span {       // a name used later
  static constexpr auto rule = span(Ident,
      matched >> leaf(K::name) >> lookup(table(0), reg(0)) >> go<WhichName>(), ...);
};
struct WhichName : Compare {
  static constexpr auto rule = compare(reg(0), 1u,
      less >> go<Expression>(), equal >> go<Declaration>(), greater >> go<Expression>());
};
```

- The name is the text of the state the action is in. `lookup` only sets a
  register; a `Compare` state after it chooses the path.
- A tag of 0 means "not declared", so declare with tags from 1.
- A declaration hides any earlier one of the same name. `scope_pop` forgets the
  declarations made since the matching `scope_push`, and the hidden ones show
  again. A `scope_pop` with no scope open does nothing.
- An empty text declares nothing, and looks up as 0.
- A plugin may use up to 256 tables, `table(0)` to `table(255)`. They are
  separate: a name in one is not in another.
- The tables are empty at the start of each parse.
- The caller limits how many declarations and open scopes a table may hold
  (`Limits::symbols`). A parse that reaches the limit stops with
  `Limit::symbols`.
- `declare` and `lookup` read the state's text, as `capture` does, so the same
  rule of the writer applies: that text must be in the tree, as a leaf or a key.

### Moves

| Move | Goes |
| --- | --- |
| `go<S>()` | To state `S` |
| `call<S, R>()` | To `S`, and pushes `R`. The next `ret()` continues in `R` |
| `ret()` | To the state the last `call` pushed. With nothing pushed, the parse stops |
| `stop()` | Ends the parse |

Nested structure uses `call` and `ret`. A JSON array calls `Value` for each
element, and `Value`'s arms end in `ret()`. How deep the calls may go is a
limit the caller sets, not the grammar (see
[parsing in your own code](parsing-in-your-own-code.md)). Nodes still open when
the parse stops are closed at the end of the input.

### Skip: whitespace and comments

```cpp
inline constexpr SkipRule between = skip(bytes(" \t\r\n"), comment("#", "\n"));
```

- Before a state does its own work, the parser reads bytes from the set, and
  any comments, in any order.
- Everything it reads is *trivia*.
- A state can have up to four comment forms.
- A comment whose close is never found runs to the end of the input.
- Different states can skip different things. The example's `Line` skips line
  ends, while `Value` skips only spaces, so a value cannot run onto the next
  line.

### Byte sets and patterns

- Byte sets:
  - `bytes("abc")` and `range('a', 'z')` build sets;
  - `|` joins two sets, `-` takes one from another, and `~` gives every byte
    not in a set;
  - `~ByteSet{}` is every byte.
- Patterns:
  - a string literal, a byte set, `sequence(...)`, `either(...)`,
    `optional(p)`, `zero_or_more(p)` and `one_or_more(p)`;
  - they compile to a DFA, and a DFA may have at most 65534 states.

This is JSON's number, from RFC 8259:

```cpp
inline constexpr auto number =
    sequence(optional("-"), either("0", sequence(range('1', '9'), zero_or_more(digit))),
             optional(sequence(".", one_or_more(digit))),
             optional(sequence(bytes("eE"), optional(bytes("+-")), one_or_more(digit))));
```

## Kinds and their names

A plugin's node kinds are an enum, with a name for each kind:

```cpp
enum class Kind : std::uint16_t { setting, name, value, error };

template <>
struct parsetree::KindNames<example::settings::Kind> {
  static constexpr std::array<std::string_view, 4> names{"setting", "name", "value", "error"};
};
```

There can be from 1 to 0xFFFE kinds. 0xFFFF is the root.

## The grammar

```cpp
inline constexpr auto grammar = parsetree::grammar<Kind, Line, Name, Equals, Value, Junk>();
```

The first state is where the parse starts. A state can name a state declared
after it. `struct Name;` declares it first, and the grammar then defines them
in any order. Include `parsetree/plugin.h`.

## Bad input: a total grammar

Bad input never makes the parser throw. A plugin should make every input give a
tree: text the grammar cannot place goes into an error leaf, and the parse goes
on. The example does this in three places:

- A line that starts with a byte that cannot start a name goes to `Junk`. `Junk`
  holds the rest of the line in an `error` leaf.
- A name with no `=` after it is a setting with no value.
- A `=` with nothing after it gives an empty `value` leaf, because `Value` has
  `min = 0`.

JSON goes further: it has kinds for a missing part (`missing`), an unclosed
bracket (`unclosed`) and input that ends partway through (`truncated`).

Nothing enforces totality. A grammar can `stop()` at the first thing it does not
expect, and the parse then ends early. The test for it is below.

## What the compiler checks

`grammar<>()` runs these checks while it compiles. Each failure is a compile
error that names the reason in a `configuration_error` call; read the note "in
call to" for the state and outcome numbers. States are numbered from 0, in the
order given to `grammar<>()`. Outcomes are numbered in the order of the table
above.

| Reason | What it means and the usual fix |
| --- | --- |
| an outcome this kind of state does not have | For example, `matched` in a `Match`. Use that kind's outcomes |
| a state leaves an outcome without a transition | Give every outcome an arm, even one that cannot happen |
| an outcome given two transitions | One arm per outcome |
| an empty key / a key given twice in one state / an empty terminator | What it says |
| a comment with an empty opening or close | Both must be non-empty |
| a register number over 255 | Registers are 0 to 255, of each sort |
| a symbol table number over 255 | Tables are 0 to 255 |
| a compare state reads nothing, so it has no skip rule | Put the skip on the state before it |
| a node kind outside 0 to 0xFFFE / an open, leaf or wrap names a kind the plugin's name table does not have | The enum and `KindNames` must agree |
| a wrap of no children | A constant `n` is at least 1 (a register may hold 0) |
| `precedence_outside_taken` | A `precedence` action reads the operator an `Infix` state took: put it in that state's `taken` arm |
| an operator's precedence over 0xFFFFFFFE | Use smaller precedences |
| a kind that is wrapped is also opened or made a leaf | The writer knows a wrapped node by its kind: give it a kind of its own |
| a pattern with an empty byte set / a pattern whose DFA has more than 65534 states | Simplify the pattern |
| a state the parse can never enter | Remove it, or reach it |
| a cycle of transitions none of which need consume a byte | A loop that could spin forever without reading. Often a `min = 0` span, or a `no_match` arm, that leads back to where it started. The check knows what a state's outcome says of the next byte: after a `Match`'s `no_match`, that it is no byte that is a whole key (unless a longer key from that byte ends in the boundary); after a `Pattern`'s, that it cannot match alone. A loop that always reads in practice may need its states arranged so that the check can see it |
| a close on a path where no node of the plugin's is open | Some path reaches a `close()` with nothing open |
| an outcome consumes text no leaf holds and the grammar does not fix | See the writer's rules below |
| two outcomes of a state may begin with the same tree event, so the writer cannot tell which was taken | See the writer's rules below |
| the reversibility check ran out of room | The grammar is too large for the check's tables. Report it |

### The writer's rules

The writer turns a tree back into text. It runs the grammar again, reading the
tree's events instead of bytes. That works only when two things are true:

1. **All consumed text can be rebuilt.** Each byte a state consumes must be in a
   leaf, or be fixed by the grammar: a key set, or an until's terminator set,
   of exactly one entry, not folded when it holds letters. The text of a `Span`, `Pattern`,
   `Take` or `Until` is not fixed, so it needs a leaf. A key set of several keys
   needs one too. `on("true", "false") >> leaf(Kind::boolean)` is fine, but the
   same arm without the leaf is refused.
2. **Outcomes can be told apart by their events.** Say two outcomes of one state
   send the same events, and one consumes text the other does not. The writer
   then cannot know whether to write that text. The example met this while it
   was being written:
   - `Equals` once had `on("\n") >> close()` beside `end >> close()`. Both send
     only a close, so the writer could not tell whether a line end belonged
     there.
   - `Value` once closed a setting with no leaf at the end of the input, and a
     setting with no `=` at all looked the same.

   The writer looks one event ahead. An outcome that sends no event of its own
   is judged by the first event that follows it, however many states later;
   only that first event is compared. Two outcomes that open the same kind and
   differ in the leaf after it are refused. So are an outcome that sends a
   node and one that sends nothing where the same node may come next: after
   `"a"`, a second string that joins the first and a second string that is the
   next argument, past a comma held in no leaf, look the same.

   The fixes used here:
   - Let the byte be trivia, as `Line`'s skip takes the line end.
   - Send a different event, such as a leaf of another kind.
   - Make the outcome impossible, as `min = 0` does.

   A `Compare` state is the exception: the writer decides it from the
   registers, as the parse did, so its outcomes need not differ by events.

## Testing a plugin

Tests should come from the format's standard, not from what the plugin does
today. Three properties hold for every input, and `docs_test.cpp` tests them for
the example:

- **It tiles.**
  - The sink's `leaf`, `literal` and `trivia` events cover the input in order,
    with no gap and no overlap.
  - `Result::position` is the input's length.
  - A sink that checks this takes about a dozen lines (`Tiling` in the test).
- **It round-trips.** `write<G>` gives back the input byte for byte.
- **It gives the expected tree.** Check the kinds and texts of the nodes for
  inputs taken from the standard, good and bad.

Bad input and input cut short matter most. JSON's tests run the
JSONTestSuite's files; see `plugins/json/test/`.

A shipped plugin is a directory, `plugins/<name>/`, holding
`include/parsetree/plugins/<name>.h`, `test/<subject>_test.cpp` and
`test/data/`, and one line in `plugins/CMakeLists.txt`,
`parsetree_add_plugin(<name>)`, which gives it its target, its install component
and its place in the test binary. Nothing under `parsetree/` changes or is
rebuilt for a new plugin, and nothing there may name it.

## What a plugin cannot do

- **Run code.** If a format needs something the state kinds cannot say, the
  answer is a new general state kind or table in the engine, available to every
  plugin, or nothing.
- **Look back, or run a second pass.** The parse is one pass, forward.
- **Keep context beyond the call stack and the registers.** For example,
  matching a closing tag's name against its opening tag is not possible yet.
  Indentation-sensitive formats such as YAML will need more general machinery
  than exists today. What that is will be worked out with the YAML plugin.
