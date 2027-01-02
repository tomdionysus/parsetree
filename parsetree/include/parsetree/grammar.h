//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

#pragma once

// The design, sections 3, 4 and 8. A plugin writes its states as types, each derived from the base for
// its kind and carrying its rule as a constexpr member; parsetree::grammar<Kind, States...>() turns them
// into one constexpr value, the machine: every state, transition, action, key and trie node in flat
// tables, linked by index. The engine and the writer run on that value, and the checks read it.
//
// A plugin names a state in a transition by its type, so a misspelt state does not build, and a state
// that is not listed in the grammar does not build either.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "parsetree/core.h"
#include "parsetree/pattern.h"

namespace parsetree {

// Never defined, and not constexpr: a configuration fault found while the machine is built calls it,
// which stops the compiler at the call with the reason in view.
void configuration_error(const char* reason);
// A precedence action reads the operator an infix state has just taken, so it belongs only in that arm.
constexpr void precedence_outside_taken(bool outside) {
  if (outside) configuration_error("a precedence action outside an infix state's taken arm");
}

// A plugin's node kinds by name, one per enumerator in order: the plugin specialises this for its
// enumeration, giving static constexpr std::array<std::string_view, N> names. The Kinds check reads it,
// and so does anything that prints a tree.
template <class Kind>
struct KindNames;

enum class StateKind : std::uint8_t { match, until, span, pattern, take, compare, infix };
enum class MoveKind : std::uint8_t { go, call, ret, stop };
enum class ActionKind : std::uint8_t { open, close, leaf, set, capture, length, wrap, precedence, declare, declare_from, lookup, scope_push, scope_pop, add };

// What a transition does before it moves.
struct Action {
  ActionKind kind = ActionKind::close;
  std::uint32_t arg = 0;
  std::uint64_t value = 0;
};

namespace detail {
// A frame register's number carries this bit; a global register's does not.
inline constexpr std::uint32_t frame_bit = 0x100u;

// A wrap whose count is a register's value carries this bit in its value, over the register's number.
inline constexpr std::uint64_t count_in_register = std::uint64_t{1} << 32;

// What capture stores: the decimal digits of the text, other bytes ignored, saturating at the maximum.
constexpr std::uint64_t decimal(const unsigned char* p, std::uint32_t n) {
  std::uint64_t v = 0;
  for (std::uint32_t i = 0; i < n; ++i) {
    const unsigned d = static_cast<unsigned>(p[i]) - '0';
    if (d > 9) continue;
    v = v > (0xFFFFFFFFFFFFFFFFull - d) / 10 ? 0xFFFFFFFFFFFFFFFFull : v * 10 + d;
  }
  return v;
}
}  // namespace detail

// A register, by number from 0 to 255. Registers are unsigned 64-bit integers, zero when a parse starts.
// A global register, reg(i), keeps its value across calls and returns. A frame register, frame(i), is
// saved when a call is made, before the call's actions run, and restored when the call returns: so the
// actions of a call set the values the state called starts with, and the caller's are back when it
// resumes. The two are numbered apart: reg(0) and frame(0) are different registers.
struct Reg {
  std::uint32_t index;
};
constexpr Reg reg(std::uint32_t index) {
  if (index >= 256) configuration_error("a register number over 255");
  return Reg{index};
}
constexpr Reg frame(std::uint32_t index) {
  if (index >= 256) configuration_error("a register number over 255");
  return Reg{index | detail::frame_bit};
}

// The tree actions. A kind is the plugin's enumeration; its values must fit 16 bits, and 0xFFFF is the root's.
template <class K>
  requires std::is_enum_v<K>
constexpr Action open(K kind) {
  return Action{ActionKind::open, static_cast<std::uint32_t>(kind), 0};
}
template <class K>
  requires std::is_enum_v<K>
constexpr Action leaf(K kind) {
  return Action{ActionKind::leaf, static_cast<std::uint32_t>(kind), 0};
}
constexpr Action close() { return Action{ActionKind::close, 0, 0}; }
// The last count children of the open node, or all it has if fewer, become the children of a new node of
// the kind, which takes their place. A kind that is wrapped is never opened nor made a leaf.
template <class K>
  requires std::is_enum_v<K>
constexpr Action wrap(K kind, std::uint32_t count) {
  if (count == 0) configuration_error("a wrap of no children");
  return Action{ActionKind::wrap, static_cast<std::uint32_t>(kind), count};
}
// The count is the register's value when the action runs: 0 makes an empty node after the open node's last
// child, and a value over 0xFFFFFFFF counts as that.
template <class K>
  requires std::is_enum_v<K>
constexpr Action wrap(K kind, Reg count) {
  return Action{ActionKind::wrap, static_cast<std::uint32_t>(kind), detail::count_in_register | count.index};
}

// The register actions: set a constant; add one; capture the state's text as a decimal number; store its
// length.
constexpr Action set(Reg r, std::uint64_t value) { return Action{ActionKind::set, r.index, value}; }
constexpr Action add(Reg r, std::uint64_t value) { return Action{ActionKind::add, r.index, value}; }
constexpr Action capture(Reg r) { return Action{ActionKind::capture, r.index, 0}; }
constexpr Action length(Reg r) { return Action{ActionKind::length, r.index, 0}; }
// In an infix state's taken arm: sets the register to the minimum precedence of the operator's right
// operand, its precedence if it is right-associative and one more if it is left-associative.
constexpr Action precedence(Reg r) { return Action{ActionKind::precedence, r.index, 0}; }

// A symbol table: a map written during the parse from a name to a tag, with scopes. The name is the text
// of the state the action is in; an empty text declares nothing and looks up as 0.
struct Table {
  std::uint32_t index;
};
constexpr Table table(std::uint32_t index) {
  if (index >= 256) configuration_error("a symbol table number over 255");
  return Table{index};
}
// Declares the name in the innermost scope with a tag, a constant or a register's value. It hides any
// earlier declaration of the name until its scope is left.
constexpr Action declare(Table t, std::uint64_t tag) { return Action{ActionKind::declare, t.index, tag}; }
constexpr Action declare(Table t, Reg tag) { return Action{ActionKind::declare_from, t.index, tag.index}; }
// Sets the register to the tag of the name's innermost declaration, or to 0 if it has none.
constexpr Action lookup(Table t, Reg into) { return Action{ActionKind::lookup, t.index, into.index}; }
// Opens a scope; leaves the innermost one with its declarations, or does nothing if none is open.
constexpr Action scope_push(Table t) { return Action{ActionKind::scope_push, t.index, 0}; }
constexpr Action scope_pop(Table t) { return Action{ActionKind::scope_pop, t.index, 0}; }

// The moves.
template <class S>
struct Go {};
template <class S, class R>
struct Call {};
struct Ret {};
struct Stop {};

template <class S>
constexpr Go<S> go() {
  return {};
}
// Push R on the return stack and continue in S; a ret in S's path continues in R.
template <class S, class R>
constexpr Call<S, R> call() {
  return {};
}
constexpr Ret ret() { return {}; }
constexpr Stop stop() { return {}; }

template <class M>
struct IsMove : std::false_type {};
template <class S>
struct IsMove<Go<S>> : std::true_type {};
template <class S, class R>
struct IsMove<Call<S, R>> : std::true_type {};
template <>
struct IsMove<Ret> : std::true_type {};
template <>
struct IsMove<Stop> : std::true_type {};

// The outcome a transition is for.
enum class Tag : std::uint8_t { key, no_match, end, matched, done, less, equal, greater, taken };

template <std::size_t NK>
struct Outcome {
  Tag tag;
  std::array<std::string_view, NK> keys;
};

// One outcome per key set: the keys of a match state, or the terminators of an until state.
template <class... T>
constexpr Outcome<sizeof...(T)> on(const T&... keys) {
  static_assert(sizeof...(T) > 0, "on() needs at least one key");
  return Outcome<sizeof...(T)>{Tag::key, {std::string_view(keys)...}};
}
inline constexpr Outcome<0> no_match{Tag::no_match, {}};
inline constexpr Outcome<0> end{Tag::end, {}};
inline constexpr Outcome<0> matched{Tag::matched, {}};
inline constexpr Outcome<0> done{Tag::done, {}};
// A compare state's outcomes: its register less than, equal to, or greater than what it is compared with.
inline constexpr Outcome<0> less{Tag::less, {}};
inline constexpr Outcome<0> equal{Tag::equal, {}};
inline constexpr Outcome<0> greater{Tag::greater, {}};
// An infix state's outcome when it takes an operator.
inline constexpr Outcome<0> taken{Tag::taken, {}};

// An outcome with its actions and, once complete, its move.
template <std::size_t NK, std::size_t NA, class M>
struct Arm {
  Outcome<NK> outcome;
  std::array<Action, NA> actions;
};

template <std::size_t NK>
constexpr Arm<NK, 1, void> operator>>(const Outcome<NK>& o, const Action& a) {
  return Arm<NK, 1, void>{o, {a}};
}
template <std::size_t NK, std::size_t NA>
constexpr Arm<NK, NA + 1, void> operator>>(const Arm<NK, NA, void>& arm, const Action& a) {
  Arm<NK, NA + 1, void> next{arm.outcome, {}};
  for (std::size_t i = 0; i < NA; ++i) next.actions[i] = arm.actions[i];
  next.actions[NA] = a;
  return next;
}
template <std::size_t NK, class M>
  requires IsMove<M>::value
constexpr Arm<NK, 0, M> operator>>(const Outcome<NK>& o, M) {
  return Arm<NK, 0, M>{o, {}};
}
template <std::size_t NK, std::size_t NA, class M>
  requires IsMove<M>::value
constexpr Arm<NK, NA, M> operator>>(const Arm<NK, NA, void>& arm, M) {
  return Arm<NK, NA, M>{arm.outcome, arm.actions};
}

// How many bytes a take state consumes, or what a compare state compares with: a constant, or a register's
// value.
struct Count {
  std::uint32_t value = 0;
  std::uint32_t reg = none;
  constexpr Count(std::uint32_t n) : value(n) {}  // NOLINT: a plain number is a count
  constexpr Count(Reg r) : reg(r.index) {}        // NOLINT: so is a register
};

template <StateKind K, class... Arms>
struct Rule {
  ByteSet set{};
  Count count{0u};
  std::tuple<Arms...> arms;
  std::uint32_t reg = none;  // a compare state's register
};

template <class... Arms>
constexpr Rule<StateKind::match, Arms...> match(const Arms&... arms) {
  return {{}, {0u}, {arms...}};
}
template <class... Arms>
constexpr Rule<StateKind::until, Arms...> until(const Arms&... arms) {
  return {{}, {0u}, {arms...}};
}
template <class... Arms>
constexpr Rule<StateKind::span, Arms...> span(const ByteSet& bytes, const Arms&... arms) {
  return {bytes, {0u}, {arms...}};
}
template <class... Arms>
constexpr Rule<StateKind::take, Arms...> take(Count count, const Arms&... arms) {
  return {{}, count, {arms...}};
}

// Compares register r with a constant or a register, as unsigned numbers; consumes nothing.
template <class... Arms>
constexpr Rule<StateKind::compare, Arms...> compare(Reg r, Count with, const Arms&... arms) {
  return {{}, with, {arms...}, r.index};
}

// An operator of an infix state: its text, its precedence (higher binds tighter) and its associativity.
struct Op {
  std::string_view text;
  std::uint32_t prec = 0;
  bool right = false;
};
constexpr Op left(std::string_view text, std::uint32_t prec) { return Op{text, prec, false}; }
constexpr Op right(std::string_view text, std::uint32_t prec) { return Op{text, prec, true}; }

template <std::size_t NO>
struct Operators {
  std::array<Op, NO> ops;
};
template <class... T>
constexpr Operators<sizeof...(T)> operators(const T&... ops) {
  static_assert(sizeof...(T) > 0, "operators() needs at least one operator");
  return Operators<sizeof...(T)>{{ops...}};
}

template <std::size_t NO, class... Arms>
struct InfixRule {
  std::uint32_t reg;  // the register holding the minimum precedence
  std::array<Op, NO> ops;
  std::tuple<Arms...> arms;
};
// Takes the longest operator at the cursor if its precedence is at least register min's value: taken.
// Otherwise, or with no operator there, no_match, and nothing is consumed.
template <std::size_t NO, class... Arms>
constexpr InfixRule<NO, Arms...> infix(Reg min, const Operators<NO>& ops, const Arms&... arms) {
  return {min.index, ops.ops, {arms...}};
}

template <std::size_t NP, class... Arms>
struct PatternRule {
  Regular<NP> regular;
  std::tuple<Arms...> arms;
};
// The pattern is a Regular from the combinators, a byte set or a string literal.
template <class P, class... Arms>
constexpr auto pattern(const P& p, const Arms&... arms) {
  const auto r = detail::as_pattern(p);
  return PatternRule<std::tuple_size_v<decltype(r.nodes)>, Arms...>{r, {arms...}};
}

// A skip rule: runs of bytes from a set, and comments from an opening to a closing literal, tried until
// none applies. A comment with no close before the end of input runs to the end.
struct Comment {
  std::string_view open;
  std::string_view close;
};
constexpr Comment comment(std::string_view open, std::string_view close) { return Comment{open, close}; }

inline constexpr std::size_t max_comments = 4;

struct SkipRule {
  ByteSet space{};
  std::size_t comments = 0;
  std::array<Comment, max_comments> comment{};
  constexpr bool empty() const { return space.empty() && comments == 0; }
};

template <class... C>
constexpr SkipRule skip(const ByteSet& space, const C&... comments) {
  static_assert(sizeof...(C) <= max_comments, "a skip rule has at most four comment forms");
  return SkipRule{space, sizeof...(C), {comments...}};
}

// The bases a plugin's states derive from. Each gives the options of its kind their defaults.
struct State {
  // The skip rule applied before the state reads its token; what it consumes is trivia.
  static constexpr SkipRule skip{};
};
struct Match : State {
  static constexpr StateKind kind = StateKind::match;
  // A key whose last byte is in this set counts only if the byte after it is not: "int" is then not the
  // start of "integer".
  static constexpr ByteSet boundary{};
  // Keys and input compared without regard to ASCII case.
  static constexpr bool fold = false;
};
struct Until : State {
  static constexpr StateKind kind = StateKind::until;
  // A byte that makes the byte after it ordinary; -1 for none.
  static constexpr int escape = -1;
};
struct Span : State {
  static constexpr StateKind kind = StateKind::span;
  // The fewest bytes that make a match.
  static constexpr std::uint32_t min = 1;
};
// The longest match of a regular pattern. A pattern that may match nothing always matches.
struct Pattern : State {
  static constexpr StateKind kind = StateKind::pattern;
};
struct Take : State {
  static constexpr StateKind kind = StateKind::take;
};
// Reads nothing, so it has no skip rule.
struct Compare : State {
  static constexpr StateKind kind = StateKind::compare;
};
struct Infix : State {
  static constexpr StateKind kind = StateKind::infix;
  // As for a match: an operator whose last byte is in this set counts only if the byte after it is not.
  static constexpr ByteSet boundary{};
};

// ---------------------------------------------------------------------------------------------------
// The machine: what grammar<>() derives from a plugin's states.

struct Key {
  std::uint32_t offset = 0;
  std::uint32_t length = 0;
  std::uint32_t outcome = none;
  // An infix state's operator: its precedence, and the minimum it sets for its right operand.
  std::uint32_t prec = 0;
  std::uint32_t rhs = 0;
};

struct Transition {
  std::uint32_t actions = 0;
  std::uint32_t action_count = 0;
  MoveKind move = MoveKind::stop;
  std::uint32_t target = none;
  std::uint32_t resume = none;
  // The transition makes the state's text a leaf, so it is not a literal token.
  bool leaf = false;
  // Whether a register action reads the state's token, which the writer then works out before it acts.
  bool reads_token = false;
};

// A ternary search tree node: one byte, the trees of lower and higher bytes, the tree of the bytes that
// follow, and the outcome of a key that ends here.
struct TrieNode {
  unsigned char byte = 0;
  std::uint32_t lo = none;
  std::uint32_t eq = none;
  std::uint32_t hi = none;
  std::uint32_t outcome = none;
};

struct SkipEntry {
  ByteSet space{};
  std::uint32_t comments = 0;
  std::array<std::uint32_t, max_comments> open{};
  std::array<std::uint32_t, max_comments> open_length{};
  std::array<std::uint32_t, max_comments> close{};
  std::array<std::uint32_t, max_comments> close_length{};
  bool any = false;
};

struct StateEntry {
  StateKind kind = StateKind::match;
  // The state's transitions, one per outcome, from transitions[outcomes].
  std::uint32_t outcomes = 0;
  std::uint32_t outcome_count = 0;
  // Keys or terminators, from keys[keys].
  std::uint32_t keys = 0;
  std::uint32_t key_count = 0;
  // Match: the trie's root.
  std::uint32_t trie = none;
  // Match: the boundary; until: the bytes a terminator or the escape starts with; span: the class;
  // pattern: the bytes a match may begin with.
  ByteSet set{};
  bool fold = false;
  int escape = -1;
  std::uint32_t min = 0;
  std::uint32_t count = 0;
  std::uint32_t count_reg = none;
  std::uint32_t compare_reg = none;  // compare: the register compared with count or count_reg
  // Pattern: its tables from patterns[pattern], its byte classes and DFA states; the bytes that match by
  // themselves; and the bytes that may follow a match.
  std::uint32_t pattern = none;
  std::uint32_t classes = 0;
  std::uint32_t pattern_states = 0;
  ByteSet lone{};
  ByteSet follow{};
  SkipEntry skip{};
};

template <std::size_t NS, std::size_t NO, std::size_t NA, std::size_t NC, std::size_t NT, std::size_t NK, std::size_t NP>
struct Machine {
  static constexpr std::uint32_t state_count = NS;
  static constexpr std::size_t transition_count = NO;
  static constexpr std::size_t action_count = NA;
  std::uint32_t registers = 0;
  std::uint32_t frame_registers = 0;
  std::array<StateEntry, NS> states{};
  std::array<Transition, NO> transitions{};
  std::array<Action, NA> actions{};
  std::array<char, NC> chars{};
  std::array<TrieNode, NT> trie{};
  std::array<Key, NK> keys{};
  // Each pattern's DFA: the class of each byte, then the next state by state and class, then whether each
  // state accepts.
  std::array<std::uint16_t, NP> patterns{};

  constexpr std::string_view text(std::uint32_t offset, std::uint32_t length) const { return std::string_view(chars.data() + offset, length); }
  constexpr std::string_view key(std::uint32_t k) const { return text(keys[k].offset, keys[k].length); }
};

namespace detail {

template <class T, class... List>
constexpr std::uint32_t index_of() {
  constexpr bool found[] = {std::is_same_v<T, List>..., false};
  std::uint32_t i = 0;
  while (i < sizeof...(List) && !found[i]) ++i;
  return i;
}

template <class T, class... List>
inline constexpr bool listed = index_of<T, List...>() < sizeof...(List);

constexpr unsigned char fold_byte(unsigned char b) { return (b >= 'A' && b <= 'Z') ? static_cast<unsigned char>(b + ('a' - 'A')) : b; }

template <class A>
struct ArmTraits;
template <std::size_t NK, std::size_t NA, class M>
struct ArmTraits<Arm<NK, NA, M>> {
  static constexpr std::size_t keys = NK;
  static constexpr std::size_t actions = NA;
  using Move = M;
};

template <class R>
struct RuleTraits;
template <StateKind K, class... Arms>
struct RuleTraits<Rule<K, Arms...>> {
  static constexpr StateKind kind = K;
  static constexpr std::size_t arms = sizeof...(Arms);
  static constexpr std::size_t key_arms = ((ArmTraits<Arms>::keys > 0 ? 1 : 0) + ... + 0);
  static constexpr std::size_t keys = (ArmTraits<Arms>::keys + ... + 0);
  static constexpr std::size_t actions = (ArmTraits<Arms>::actions + ... + 0);
};
template <std::size_t NP, class... Arms>
struct RuleTraits<PatternRule<NP, Arms...>> : RuleTraits<Rule<StateKind::pattern, Arms...>> {};
template <std::size_t NO, class... Arms>
struct RuleTraits<InfixRule<NO, Arms...>> : RuleTraits<Rule<StateKind::infix, Arms...>> {
  static constexpr std::size_t keys = NO + RuleTraits<Rule<StateKind::infix, Arms...>>::keys;
};

// The outcomes a state of each kind has besides one per key set.
constexpr std::uint32_t fixed_outcomes(StateKind k) {
  switch (k) {
    case StateKind::match:
      return 2;  // no_match, end
    case StateKind::until:
      return 1;  // end
    case StateKind::span:
    case StateKind::pattern:
      return 3;  // matched, no_match, end
    case StateKind::take:
      return 2;  // done, end
    case StateKind::compare:
      return 3;  // less, equal, greater
    case StateKind::infix:
      return 2;  // taken, no_match
  }
  return 0;
}

template <class S>
using RuleOf = std::remove_cvref_t<decltype(S::rule)>;

template <class S>
constexpr std::uint32_t outcomes_of() {
  using T = RuleTraits<RuleOf<S>>;
  return static_cast<std::uint32_t>(T::key_arms) + fixed_outcomes(T::kind);
}

template <class S>
constexpr std::size_t chars_of() {
  std::size_t n = 0;
  std::apply(
      [&](const auto&... arm) {
        ((n +=
          [&] {
            std::size_t m = 0;
            for (const auto k : arm.outcome.keys) m += k.size();
            return m;
          }()),
         ...);
      },
      S::rule.arms);
  for (std::size_t i = 0; i < S::skip.comments; ++i) n += S::skip.comment[i].open.size() + S::skip.comment[i].close.size();
  if constexpr (RuleTraits<RuleOf<S>>::kind == StateKind::infix) {
    for (const Op& op : S::rule.ops) n += op.text.size();
  }
  return n;
}

template <class S>
constexpr std::size_t trie_of() {
  if constexpr (RuleTraits<RuleOf<S>>::kind == StateKind::match) {
    std::size_t n = 0;
    std::apply(
        [&](const auto&... arm) {
          ((n +=
            [&] {
              std::size_t m = 0;
              for (const auto k : arm.outcome.keys) m += k.size();
              return m;
            }()),
           ...);
        },
        S::rule.arms);
    return n;
  } else if constexpr (RuleTraits<RuleOf<S>>::kind == StateKind::infix) {
    std::size_t n = 0;
    for (const Op& op : S::rule.ops) n += op.text.size();
    return n;
  } else {
    return 0;
  }
}

// A pattern state's DFA, each in its own constant evaluation.
template <class S>
struct PatternTables {
  static constexpr DfaSize size = dfa_size(S::rule.regular);
  static constexpr auto dfa = detail::dfa<size.states, size.classes>(S::rule.regular);
};

template <class S>
constexpr std::size_t patterns_of() {
  if constexpr (RuleTraits<RuleOf<S>>::kind == StateKind::pattern) {
    constexpr DfaSize d = PatternTables<S>::size;
    return 256 + std::size_t{d.states} * d.classes + d.states;
  } else {
    return 0;
  }
}

// The outcome an arm is for, in its state's numbering: key sets first in the order written, then the
// kind's fixed outcomes in the order listed in fixed_outcomes().
constexpr std::uint32_t outcome_index(StateKind kind, Tag tag, std::uint32_t key_arms, std::uint32_t key_arm) {
  switch (kind) {
    case StateKind::match:
      if (tag == Tag::key) return key_arm;
      if (tag == Tag::no_match) return key_arms;
      if (tag == Tag::end) return key_arms + 1;
      break;
    case StateKind::until:
      if (tag == Tag::key) return key_arm;
      if (tag == Tag::end) return key_arms;
      break;
    case StateKind::span:
    case StateKind::pattern:
      if (tag == Tag::matched) return 0;
      if (tag == Tag::no_match) return 1;
      if (tag == Tag::end) return 2;
      break;
    case StateKind::take:
      if (tag == Tag::done) return 0;
      if (tag == Tag::end) return 1;
      break;
    case StateKind::compare:
      if (tag == Tag::less) return 0;
      if (tag == Tag::equal) return 1;
      if (tag == Tag::greater) return 2;
      break;
    case StateKind::infix:
      if (tag == Tag::taken) return 0;
      if (tag == Tag::no_match) return 1;
      break;
  }
  configuration_error("an outcome this kind of state does not have");
  return none;
}

struct Cursor {
  std::uint32_t transition = 0;
  std::uint32_t action = 0;
  std::uint32_t chars = 0;
  std::uint32_t trie = 0;
  std::uint32_t key = 0;
  std::uint32_t registers = 0;
  std::uint32_t pattern = 0;
};

template <class M>
constexpr std::uint32_t add_chars(M& m, Cursor& at, std::string_view text) {
  const std::uint32_t offset = at.chars;
  for (const char c : text) m.chars[at.chars++] = c;
  return offset;
}

// How many symbol tables the machine's actions name.
template <class M>
constexpr std::uint32_t table_count(const M& m) {
  std::uint32_t n = 0;
  for (const Action& a : m.actions) {
    const bool symbol = a.kind == ActionKind::declare || a.kind == ActionKind::declare_from || a.kind == ActionKind::lookup ||
                        a.kind == ActionKind::scope_push || a.kind == ActionKind::scope_pop;
    if (symbol && a.arg + 1 > n) n = a.arg + 1;
  }
  return n;
}

template <class M>
constexpr void note_register(M& m, std::uint32_t index) {
  if (index == none) return;
  std::uint32_t& count = (index & frame_bit) != 0 ? m.frame_registers : m.registers;
  if ((index & 0xFFu) + 1 > count) count = (index & 0xFFu) + 1;
}

// Inserts the keys keys[first, first + count) into the state's trie, medians first, so that each run of
// siblings is balanced.
template <class M>
constexpr std::uint32_t build_trie(M& m, Cursor& at, std::uint32_t first, std::uint32_t count, bool fold, bool by_key = false) {
  std::array<std::uint32_t, M{}.keys.size() + 1> order{};
  for (std::uint32_t i = 0; i < count; ++i) order[i] = first + i;
  auto folded = [&](std::uint32_t k, std::uint32_t i) {
    const auto b = static_cast<unsigned char>(m.chars[m.keys[k].offset + i]);
    return fold ? fold_byte(b) : b;
  };
  auto less = [&](std::uint32_t a, std::uint32_t b) {
    const std::uint32_t n = std::min(m.keys[a].length, m.keys[b].length);
    for (std::uint32_t i = 0; i < n; ++i) {
      if (folded(a, i) != folded(b, i)) return folded(a, i) < folded(b, i);
    }
    return m.keys[a].length < m.keys[b].length;
  };
  std::sort(order.begin(), order.begin() + count, less);

  std::uint32_t root = none;
  auto insert = [&](std::uint32_t k) {
    if (m.keys[k].length == 0) configuration_error("an empty key");
    std::uint32_t parent = none;
    int side = 0;  // 0 the root, 1 lo, 2 eq, 3 hi
    std::uint32_t n = root;
    std::uint32_t i = 0;
    for (;;) {
      const unsigned char b = folded(k, i);
      if (n == none) {
        n = at.trie++;
        m.trie[n] = TrieNode{b, none, none, none, none};
        if (side == 0) root = n;
        if (side == 1) m.trie[parent].lo = n;
        if (side == 2) m.trie[parent].eq = n;
        if (side == 3) m.trie[parent].hi = n;
      }
      parent = n;
      if (b < m.trie[n].byte) {
        side = 1;
        n = m.trie[n].lo;
      } else if (b > m.trie[n].byte) {
        side = 3;
        n = m.trie[n].hi;
      } else if (i + 1 == m.keys[k].length) {
        if (m.trie[n].outcome != none) configuration_error("a key given twice in one state");
        m.trie[n].outcome = by_key ? k - first : m.keys[k].outcome;
        return;
      } else {
        side = 2;
        n = m.trie[n].eq;
        ++i;
      }
    }
  };
  // Medians first: an explicit stack of ranges stands in for recursion.
  std::array<std::uint32_t, 2 * (M{}.keys.size() + 1)> stack{};
  std::uint32_t top = 0;
  if (count > 0) {
    stack[top++] = 0;
    stack[top++] = count;
  }
  while (top > 0) {
    const std::uint32_t hi = stack[--top];
    const std::uint32_t lo = stack[--top];
    if (lo >= hi) continue;
    const std::uint32_t mid = lo + (hi - lo) / 2;
    insert(order[mid]);
    stack[top++] = mid + 1;
    stack[top++] = hi;
    stack[top++] = lo;
    stack[top++] = mid;
  }
  return root;
}

template <class S, class... States, class M>
constexpr void add_state(M& m, Cursor& at, std::uint32_t index) {
  using R = RuleOf<S>;
  using T = RuleTraits<R>;
  static_assert(T::kind == S::kind, "a state's rule is not of its base's kind: match() for Match, until() for Until, and so on");
  StateEntry& st = m.states[index];
  st.kind = T::kind;
  st.outcomes = at.transition;
  st.outcome_count = outcomes_of<S>();
  st.keys = at.key;

  constexpr std::uint32_t count = outcomes_of<S>();
  std::array<bool, count> given{};
  std::uint32_t key_arm = 0;

  auto add_arm = [&]<std::size_t NK, std::size_t NA, class Mv>(const Arm<NK, NA, Mv>& arm) {
    static_assert(!std::is_void_v<Mv>, "a transition ends with a move: go, call, ret or stop");
    const std::uint32_t o = outcome_index(T::kind, arm.outcome.tag, static_cast<std::uint32_t>(T::key_arms), key_arm);
    if (arm.outcome.tag == Tag::key) ++key_arm;
    if (given[o]) configuration_error("an outcome given two transitions");
    given[o] = true;
    Transition& t = m.transitions[st.outcomes + o];
    t.actions = at.action;
    t.action_count = static_cast<std::uint32_t>(NA);
    for (const Action& a : arm.actions) {
      m.actions[at.action++] = a;
      if (a.kind == ActionKind::leaf) t.leaf = true;
      if (a.kind == ActionKind::set || a.kind == ActionKind::add || a.kind == ActionKind::capture || a.kind == ActionKind::length ||
          a.kind == ActionKind::precedence)
        note_register(m, a.arg);
      if (a.kind == ActionKind::wrap && (a.value & count_in_register) != 0) note_register(m, static_cast<std::uint32_t>(a.value & 0x1FFu));
      precedence_outside_taken(a.kind == ActionKind::precedence && (T::kind != StateKind::infix || arm.outcome.tag != Tag::taken));
      if (a.kind == ActionKind::declare_from || a.kind == ActionKind::lookup) note_register(m, static_cast<std::uint32_t>(a.value));
      if (a.kind == ActionKind::capture || a.kind == ActionKind::length || a.kind == ActionKind::declare || a.kind == ActionKind::declare_from ||
          a.kind == ActionKind::lookup)
        t.reads_token = true;
      if ((a.kind == ActionKind::open || a.kind == ActionKind::leaf || a.kind == ActionKind::wrap) && a.arg >= 0xFFFFu)
        configuration_error("a node kind outside 0 to 0xFFFE");
    }
    if constexpr (std::is_same_v<Mv, Ret>) {
      t.move = MoveKind::ret;
    } else if constexpr (std::is_same_v<Mv, Stop>) {
      t.move = MoveKind::stop;
    } else {
      [&]<template <class...> class Tm, class... Args>(Tm<Args...>*) {
        using Target = std::tuple_element_t<0, std::tuple<Args...>>;
        static_assert(listed<Target, States...>, "a transition names a state the grammar does not list");
        t.target = index_of<Target, States...>();
        if constexpr (sizeof...(Args) == 2) {
          using Resume = std::tuple_element_t<1, std::tuple<Args...>>;
          static_assert(listed<Resume, States...>, "a call returns to a state the grammar does not list");
          t.move = MoveKind::call;
          t.resume = index_of<Resume, States...>();
        } else {
          t.move = MoveKind::go;
        }
      }(static_cast<Mv*>(nullptr));
    }
    for (const std::string_view k : arm.outcome.keys) {
      m.keys[at.key] = Key{add_chars(m, at, k), static_cast<std::uint32_t>(k.size()), o};
      ++at.key;
    }
  };
  std::apply([&](const auto&... arm) { (add_arm(arm), ...); }, S::rule.arms);
  for (std::uint32_t o = 0; o < count; ++o) {
    if (!given[o]) configuration_error("a state leaves an outcome without a transition");
  }
  at.transition += count;
  st.key_count = at.key - st.keys;

  if constexpr (T::kind == StateKind::match) {
    st.set = S::boundary;
    st.fold = S::fold;
    st.trie = build_trie(m, at, st.keys, st.key_count, S::fold);
  } else if constexpr (T::kind == StateKind::until) {
    static_assert(S::escape >= -1 && S::escape <= 255, "an escape is a byte, or -1 for none");
    st.escape = S::escape;
    for (std::uint32_t k = st.keys; k < st.keys + st.key_count; ++k) {
      if (m.keys[k].length == 0) configuration_error("an empty terminator");
      st.set.add(static_cast<unsigned char>(m.chars[m.keys[k].offset]));
    }
    if (S::escape >= 0) st.set.add(static_cast<unsigned char>(S::escape));
  } else if constexpr (T::kind == StateKind::span) {
    st.set = S::rule.set;
    st.min = S::min;
  } else if constexpr (T::kind == StateKind::pattern) {
    constexpr auto& d = PatternTables<S>::dfa;
    constexpr std::uint32_t C = PatternTables<S>::size.classes;
    constexpr std::uint32_t Q = PatternTables<S>::size.states;
    st.pattern = at.pattern;
    st.classes = C;
    st.pattern_states = Q;
    for (const std::uint16_t c : d.byte_class) m.patterns[at.pattern++] = c;
    for (const std::uint16_t q : d.next) m.patterns[at.pattern++] = q;
    for (const bool a : d.accept) m.patterns[at.pattern++] = a ? 1 : 0;
    st.min = d.accept[1] ? 0 : 1;
    // What the analysis needs: the bytes a match may begin with and those that match alone; and the bytes
    // that may follow a match, those some accepting state does not go on to accept with.
    ByteSet extends = ~ByteSet{};
    for (std::uint32_t q = 1; q < Q; ++q) {
      if (!d.accept[q]) continue;
      ByteSet e;
      for (std::uint32_t b = 0; b < 256; ++b) {
        if (d.accept[d.next[q * C + d.byte_class[b]]]) e.add(static_cast<unsigned char>(b));
      }
      extends = extends - ~e;
    }
    for (std::uint32_t b = 0; b < 256; ++b) {
      const std::uint16_t q = d.next[C + d.byte_class[b]];
      if (q != 0) st.set.add(static_cast<unsigned char>(b));
      if (d.accept[q]) st.lone.add(static_cast<unsigned char>(b));
    }
    st.follow = ~extends;
  } else if constexpr (T::kind == StateKind::take) {
    st.count = S::rule.count.value;
    st.count_reg = S::rule.count.reg;
    note_register(m, st.count_reg);
  } else if constexpr (T::kind == StateKind::infix) {
    st.set = S::boundary;
    st.compare_reg = S::rule.reg;
    note_register(m, st.compare_reg);
    for (const Op& op : S::rule.ops) {
      if (op.prec == 0xFFFFFFFFu) configuration_error("an operator's precedence over 0xFFFFFFFE");
      m.keys[at.key] = Key{add_chars(m, at, op.text), static_cast<std::uint32_t>(op.text.size()), 0, op.prec, op.right ? op.prec : op.prec + 1};
      ++at.key;
    }
    st.key_count = at.key - st.keys;
    st.trie = build_trie(m, at, st.keys, st.key_count, false, true);
  } else {
    static_assert(S::skip.empty(), "a compare state reads nothing, so it has no skip rule");
    st.count = S::rule.count.value;
    st.count_reg = S::rule.count.reg;
    st.compare_reg = S::rule.reg;
    note_register(m, st.count_reg);
    note_register(m, st.compare_reg);
  }

  st.skip.space = S::skip.space;
  st.skip.comments = static_cast<std::uint32_t>(S::skip.comments);
  for (std::size_t i = 0; i < S::skip.comments; ++i) {
    if (S::skip.comment[i].open.empty() || S::skip.comment[i].close.empty()) configuration_error("a comment with an empty opening or close");
    st.skip.open[i] = add_chars(m, at, S::skip.comment[i].open);
    st.skip.open_length[i] = static_cast<std::uint32_t>(S::skip.comment[i].open.size());
    st.skip.close[i] = add_chars(m, at, S::skip.comment[i].close);
    st.skip.close_length[i] = static_cast<std::uint32_t>(S::skip.comment[i].close.size());
  }
  st.skip.any = !S::skip.empty();
}

// Decision 46: each state is built in a constant evaluation of its own, into a piece that holds only its
// own slices of the machine's tables. A slice keeps its place in the whole table, so add_state writes
// through the same indices it would in the machine, and the join copies each slice into place.
template <class T, std::size_t N>
struct Slice {
  std::uint32_t base = 0;
  std::array<T, N> items{};
  static constexpr std::size_t size() { return N; }
  constexpr T& operator[](std::uint32_t i) { return items[i - base]; }
  constexpr const T& operator[](std::uint32_t i) const { return items[i - base]; }
};

template <class S>
inline constexpr Cursor sizes_of{outcomes_of<S>(),
                                 static_cast<std::uint32_t>(RuleTraits<RuleOf<S>>::actions),
                                 static_cast<std::uint32_t>(chars_of<S>()),
                                 static_cast<std::uint32_t>(trie_of<S>()),
                                 static_cast<std::uint32_t>(RuleTraits<RuleOf<S>>::keys),
                                 0,
                                 static_cast<std::uint32_t>(patterns_of<S>())};

// Packs over the states are expanded into arrays, never folded: a fold nests once per state, and compilers
// limit the nesting (Clang to 256 by default).
template <class... States>
inline constexpr std::array<Cursor, sizeof...(States)> all_sizes{sizes_of<States>...};

// Where the state at index I begins in each table, or with I the state count, each table's size: the sums
// of the sizes of the states before it.
template <std::uint32_t I, class... States>
constexpr Cursor base_of() {
  Cursor c{};
  for (std::uint32_t i = 0; i < I; ++i) {
    const Cursor& n = all_sizes<States...>[i];
    c.transition += n.transition;
    c.action += n.action;
    c.chars += n.chars;
    c.trie += n.trie;
    c.key += n.key;
    c.pattern += n.pattern;
  }
  return c;
}

template <class S>
struct Piece {
  static constexpr Cursor n = sizes_of<S>;
  std::uint32_t registers = 0;
  std::uint32_t frame_registers = 0;
  std::uint32_t trie_used = 0;  // of the n.trie nodes the keys may need, those they do
  Slice<StateEntry, 1> states{};
  Slice<Transition, n.transition> transitions{};
  Slice<Action, n.action> actions{};
  Slice<char, n.chars> chars{};
  Slice<TrieNode, n.trie> trie{};
  Slice<Key, n.key> keys{};
  Slice<std::uint16_t, n.pattern> patterns{};
};

template <class S, std::uint32_t I, class... States>
struct Built {
  static constexpr Cursor base = base_of<I, States...>();
  static constexpr Piece<S> build() {
    Piece<S> p{};
    p.states.base = I;
    p.transitions.base = base.transition;
    p.actions.base = base.action;
    p.chars.base = base.chars;
    p.trie.base = base.trie;
    p.keys.base = base.key;
    p.patterns.base = base.pattern;
    Cursor at = base;
    add_state<S, States...>(p, at, I);
    p.trie_used = at.trie - base.trie;
    return p;
  }
  static constexpr Piece<S> piece = build();
};

template <class A, class T, std::size_t N>
constexpr void place(A& to, const Slice<T, N>& from) {
  for (std::uint32_t j = 0; j < N; ++j) to[from.base + j] = from.items[j];
}

// ---------------------------------------------------------------------------------------------------
// What may lie ahead of the cursor, as the grammar alone tells it: the next byte is one of a set, or the
// input is at its end. The checks and the writer read the same rules, so the writer only ever weighs
// outcomes the parse could have taken where it stands.

constexpr ByteSet meet(ByteSet a, const ByteSet& b) { return a - ~b; }

struct Ahead {
  ByteSet next{};
  bool end = false;
  constexpr bool impossible() const { return next.empty() && !end; }
  friend constexpr bool operator==(const Ahead&, const Ahead&) = default;
  constexpr bool within(const Ahead& o) const { return (next - o.next).empty() && (!end || o.end); }
  friend constexpr Ahead operator|(Ahead a, const Ahead& b) {
    a.next = a.next | b.next;
    a.end = a.end || b.end;
    return a;
  }
};

inline constexpr Ahead anything{~ByteSet{}, true};
inline constexpr Ahead at_end{ByteSet{}, true};

// After the state's skip rule: unchanged if the next byte cannot start trivia, else anything not a space.
template <class M>
constexpr Ahead after_skip(const M& m, const SkipEntry& k, const Ahead& a) {
  if (!k.any) return a;
  ByteSet starts = k.space;
  for (std::uint32_t i = 0; i < k.comments; ++i) starts.add(static_cast<unsigned char>(m.chars[k.open[i]]));
  if (meet(a.next, starts).empty()) return a;
  return Ahead{~k.space, true};
}

// The bytes a match state's keys for outcome o start with, in either case when the state folds case; all
// its keys' first bytes when o is none.
template <class M>
constexpr ByteSet first_bytes(const M& m, const StateEntry& st, std::uint32_t o) {
  ByteSet f;
  for (std::uint32_t k = st.keys; k < st.keys + st.key_count; ++k) {
    if (o != none && m.keys[k].outcome != o) continue;
    const auto b = static_cast<unsigned char>(m.chars[m.keys[k].offset]);
    f.add(b);
    if (st.fold && b >= 'A' && b <= 'Z') f.add(static_cast<unsigned char>(b + ('a' - 'A')));
    if (st.fold && b >= 'a' && b <= 'z') f.add(static_cast<unsigned char>(b - ('a' - 'A')));
  }
  return f;
}

// The bytes a match state's no_match says the next byte is not: each byte that is a whole key, unless a key
// that begins with it ends in the boundary. The walk takes the longest key and refuses only that one at the
// boundary, so at such a byte it always takes a key.
template <class M>
constexpr ByteSet sure_bytes(const M& m, const StateEntry& st) {
  auto cased = [&](unsigned char b) {
    ByteSet c;
    c.add(b);
    if (st.fold && b >= 'A' && b <= 'Z') c.add(static_cast<unsigned char>(b + ('a' - 'A')));
    if (st.fold && b >= 'a' && b <= 'z') c.add(static_cast<unsigned char>(b - ('a' - 'A')));
    return c;
  };
  ByteSet sure;
  for (std::uint32_t k = st.keys; k < st.keys + st.key_count; ++k) {
    if (m.keys[k].length == 1) sure = sure | cased(static_cast<unsigned char>(m.chars[m.keys[k].offset]));
  }
  for (std::uint32_t k = st.keys; k < st.keys + st.key_count; ++k) {
    const auto last = static_cast<unsigned char>(m.chars[m.keys[k].offset + m.keys[k].length - 1]);
    if (!meet(cased(last), st.set).empty()) sure = sure - cased(static_cast<unsigned char>(m.chars[m.keys[k].offset]));
  }
  return sure;
}

// Whether outcome o of st can happen with a ahead of the cursor, a taken after the state's skip, and if so
// what lies ahead after it. It follows the engine's routines: walk, scan, run_span, run_pattern and run_take.
template <class M>
constexpr bool step(const M& m, const StateEntry& st, std::uint32_t o, const Ahead& a, Ahead& after) {
  if (a.impossible()) return false;
  switch (st.kind) {
    case StateKind::match: {
      const std::uint32_t keys = st.outcome_count - 2;
      if (o < keys) {
        if (meet(a.next, first_bytes(m, st, o)).empty()) return false;
        after = anything;
        return true;
      }
      if (o == keys) {
        const ByteSet rest = a.next - sure_bytes(m, st);
        if (rest.empty()) return false;
        after = Ahead{rest, false};
        return true;
      }
      if (!a.end) return false;
      after = at_end;
      return true;
    }
    case StateKind::until:
      if (o < st.outcome_count - 1) {
        if (a.next.empty()) return false;
        after = anything;
        return true;
      }
      after = at_end;
      return true;
    case StateKind::span:
      if (o == 0) {
        if (st.min > 0 && meet(a.next, st.set).empty()) return false;
        after = Ahead{~st.set, true};
        return true;
      }
      if (st.min == 0) return false;
      if (o == 1) {
        const ByteSet rest = st.min == 1 ? a.next - st.set : a.next;
        if (rest.empty()) return false;
        after = Ahead{rest, false};
        return true;
      }
      if (st.min == 1) {
        if (!a.end) return false;
        after = at_end;
        return true;
      }
      after = Ahead{meet(a.next, st.set), a.end};
      return !after.impossible();
    case StateKind::pattern:
      // matched, the longest; no_match, nothing consumed; end, the rest of the input, a match cut off.
      if (o == 0) {
        if (st.min > 0 && meet(a.next, st.set).empty()) return false;
        after = Ahead{st.follow, true};
        return true;
      }
      if (st.min == 0) return false;
      if (o == 1) {
        const ByteSet rest = a.next - st.lone;
        if (rest.empty()) return false;
        after = Ahead{rest, false};
        return true;
      }
      if (!a.end && meet(a.next, st.set - st.lone).empty()) return false;
      after = at_end;
      return true;
    case StateKind::take: {
      const bool zero = st.count_reg == none && st.count == 0;
      if (o == 0) {
        if (zero) {
          after = a;
          return true;
        }
        if (st.count_reg == none && a.next.empty()) return false;
        after = anything;
        return true;
      }
      if (zero) return false;
      after = at_end;
      return true;
    }
    case StateKind::compare:
      // The analysis does not know the registers, so each outcome may happen; none consumes anything.
      after = a;
      return true;
    case StateKind::infix:
      // Nor the minimum: taken wherever an operator may start; no_match anywhere, consuming nothing.
      if (o == 0) {
        if (meet(a.next, first_bytes(m, st, 0)).empty()) return false;
        after = anything;
        return true;
      }
      after = a;
      return true;
  }
  return false;
}

// ---------------------------------------------------------------------------------------------------
// The reversibility check (decision 36). The writer, at each state, takes the first outcome whose path
// begins with the tree's next event, and no_match only when none does. So the outcomes a state can take
// where it stands must begin with events no two of them share, and whatever an outcome consumes must be
// in a leaf, or be a literal the grammar fixes.

// These stop the compiler with the state and outcomes in the note that names the call.
constexpr void writer_cannot_tell_apart(std::uint32_t state, std::uint32_t outcome, std::uint32_t other) {
  if (state != none || outcome != other)
    configuration_error("two outcomes of a state may begin with the same tree event, so the writer cannot tell which was taken");
}
constexpr void text_not_in_the_tree(std::uint32_t state, std::uint32_t outcome) {
  if (state != none || outcome != none)
    configuration_error(
        "an outcome consumes text no leaf holds and the grammar does not fix: a key set of several keys, a folded key, or an until, span, pattern or take with "
        "no leaf");
}
constexpr void check_out_of_room(std::uint32_t state) {
  if (state != none) configuration_error("the reversibility check ran out of room: a grammar this tangled is not checked");
}

template <class M>
struct Flow {
  static constexpr std::uint32_t N = M::state_count;
  static constexpr std::uint32_t W = (N + 1 + 63) / 64;
  // What may lie ahead as each state is entered; impossible for a state no path reaches.
  std::array<Ahead, N> in{};
  // The states a ret in each state may continue in; bit N is the empty return stack.
  std::array<std::array<std::uint64_t, W>, N> rets{};

  constexpr bool ret_to(std::uint32_t s, std::uint32_t r) const { return ((rets[s][r >> 6] >> (r & 63u)) & 1u) != 0; }
  constexpr bool add_ret(std::uint32_t s, std::uint32_t r) {
    if (ret_to(s, r)) return false;
    rets[s][r >> 6] |= std::uint64_t{1} << (r & 63u);
    return true;
  }
  constexpr bool add_rets(std::uint32_t s, std::uint32_t from) {
    bool changed = false;
    for (std::uint32_t w = 0; w < W; ++w) {
      const std::uint64_t v = rets[s][w] | rets[from][w];
      changed = changed || v != rets[s][w];
      rets[s][w] = v;
    }
    return changed;
  }
  constexpr bool enter(std::uint32_t s, const Ahead& a) {
    if (a.within(in[s])) return false;
    in[s] = in[s] | a;
    return true;
  }
};

// Every state's entry and return targets, to a fixpoint from the entry state. A state is looked at again
// only when what may lie ahead of it, or where it may return to, has grown. The work is done in sweeps,
// each its own constant evaluation (decision 46) and each looking at no more than a set number of states,
// resuming the round of the states where the last left off. The least fixpoint does not depend on the order
// the states are looked at in.
template <class M>
struct FlowRun {
  Flow<M> f{};
  std::array<bool, M::state_count> dirty{};
  std::uint32_t next = 0;  // where the next sweep resumes
  bool done = false;
};

template <class M>
constexpr FlowRun<M> flow_start() {
  FlowRun<M> r{};
  r.f.in[0] = anything;
  r.f.add_ret(0, M::state_count);
  r.dirty[0] = true;
  return r;
}

// Looks at up to visits dirty states, from r.next on, round the states.
template <class M>
constexpr FlowRun<M> flow_sweep(const M& m, FlowRun<M> r, std::uint32_t visits) {
  Flow<M>& f = r.f;
  for (std::uint32_t seen = 0, s = r.next; visits > 0 && seen < M::state_count; ++seen, s = s + 1 == M::state_count ? 0 : s + 1) {
    r.next = s + 1 == M::state_count ? 0 : s + 1;
    if (!r.dirty[s]) continue;
    seen = 0;
    --visits;
    r.dirty[s] = false;
    const StateEntry& st = m.states[s];
    const Ahead a = after_skip(m, st.skip, f.in[s]);
    auto grew = [&](std::uint32_t to, bool g) {
      if (g) r.dirty[to] = true;
    };
    for (std::uint32_t o = 0; o < st.outcome_count; ++o) {
      Ahead c{};
      if (!step(m, st, o, a, c)) continue;
      const Transition& t = m.transitions[st.outcomes + o];
      if (t.move == MoveKind::go) {
        grew(t.target, f.enter(t.target, c));
        grew(t.target, f.add_rets(t.target, s));
      } else if (t.move == MoveKind::call) {
        grew(t.target, f.enter(t.target, c));
        grew(t.target, f.add_ret(t.target, t.resume));
        grew(t.resume, f.add_rets(t.resume, s));
      } else if (t.move == MoveKind::ret) {
        for (std::uint32_t q = 0; q < M::state_count; ++q) {
          if (f.ret_to(s, q)) grew(q, f.enter(q, c));
        }
      }
    }
  }
  r.done = true;
  for (const bool d : r.dirty) r.done = r.done && !d;
  return r;
}

// The tree events a path can begin with: each open or leaf by the first action of its kind and argument,
// then close, then the end of the events.
template <class M>
struct Events {
  static constexpr std::size_t close = M::action_count;
  static constexpr std::size_t finished = M::action_count + 1;
  std::array<std::uint64_t, (M::action_count + 2 + 63) / 64> bits{};
  constexpr void add(std::size_t e) { bits[e >> 6] |= std::uint64_t{1} << (e & 63u); }
  constexpr bool meets(const Events& o) const {
    for (std::size_t w = 0; w < bits.size(); ++w) {
      if ((bits[w] & o.bits[w]) != 0) return true;
    }
    return false;
  }
};

template <class M>
constexpr std::size_t event_of(const M& m, const Action& a) {
  if (a.kind == ActionKind::close) return Events<M>::close;
  for (std::size_t i = 0; i < M::action_count; ++i) {
    if (m.actions[i].kind == a.kind && m.actions[i].arg == a.arg) return i;
  }
  return Events<M>::close;
}

constexpr bool is_tree_action(const Action& a) {
  return a.kind == ActionKind::open || a.kind == ActionKind::leaf || a.kind == ActionKind::close || a.kind == ActionKind::wrap;
}

// The events the path through outcome o of state s can begin with, where c lies ahead after the outcome.
// It follows the writer's search: calls push, a ret pops or continues where the state may return to, and a
// state is searched again only when more may lie ahead of it than before. With again false, a path back
// to s itself is not followed: that is a no_match retried, and s's other outcomes are weighed directly.
template <class M>
constexpr Events<M> first_events(const M& m, const Flow<M>& f, std::uint32_t s, std::uint32_t o, const Ahead& c, bool again) {
  constexpr std::uint32_t N = M::state_count;
  // The search holds only what it has reached, so a small grammar pays for little; a search that grows past
  // room is a grammar too tangled to check.
  constexpr std::size_t room = 64 * std::size_t{N} + 1024;
  struct Frame {
    std::uint32_t state = 0;
    std::uint32_t below = none;
  };
  struct Item {
    std::uint32_t state = 0;
    std::uint32_t frame = none;
    std::uint32_t base = 0;
    Ahead ahead{};
  };
  struct Path {
    std::uint32_t transition = 0;
    std::uint32_t frame = none;
    std::uint32_t base = 0;
    Ahead ahead{};
  };
  Events<M> out{};
  std::array<Ahead, N> seen{};
  std::vector<Frame> frames;
  std::vector<Item> items;
  if (!again) seen[s] = anything;

  auto visit = [&](std::uint32_t x, std::uint32_t frame, std::uint32_t base, const Ahead& a) {
    if (a.impossible() || a.within(seen[x])) return;
    seen[x] = seen[x] | a;
    if (items.size() == room) check_out_of_room(s);
    items.push_back(Item{x, frame, base, seen[x]});
  };
  auto follow = [&](const Path& p) {
    const Transition& t = m.transitions[p.transition];
    for (std::uint32_t a = t.actions; a < t.actions + t.action_count; ++a) {
      if (is_tree_action(m.actions[a])) {
        out.add(event_of(m, m.actions[a]));
        return;
      }
    }
    if (t.move == MoveKind::go) {
      visit(t.target, p.frame, p.base, p.ahead);
    } else if (t.move == MoveKind::call) {
      if (frames.size() == room) check_out_of_room(s);
      frames.push_back(Frame{t.resume, p.frame});
      visit(t.target, static_cast<std::uint32_t>(frames.size() - 1), p.base, p.ahead);
    } else if (t.move == MoveKind::ret) {
      if (p.frame != none) {
        visit(frames[p.frame].state, frames[p.frame].below, p.base, p.ahead);
      } else {
        for (std::uint32_t r = 0; r < N; ++r) {
          if (f.ret_to(p.base, r)) visit(r, none, r, p.ahead);
        }
        if (f.ret_to(p.base, N)) out.add(Events<M>::finished);
      }
    } else {
      out.add(Events<M>::finished);
    }
  };

  follow(Path{m.states[s].outcomes + o, none, s, c});
  while (!items.empty()) {
    const Item it = items.back();
    items.pop_back();
    const StateEntry& st = m.states[it.state];
    const Ahead a = after_skip(m, st.skip, it.ahead);
    for (std::uint32_t i = 0; i < st.outcome_count; ++i) {
      Ahead after{};
      if (step(m, st, i, a, after)) follow(Path{st.outcomes + i, it.frame, it.base, after});
    }
  }
  return out;
}

template <class M>
constexpr std::uint32_t no_match_outcome(const StateEntry& st) {
  if (st.kind == StateKind::infix) return 1;
  return st.kind == StateKind::match || st.kind == StateKind::span || st.kind == StateKind::pattern ? st.outcome_count - 2 : none;
}

// Whether what outcome o consumes is in a leaf or fixed by the grammar.
template <class M>
constexpr bool text_kept(const M& m, const StateEntry& st, std::uint32_t o) {
  const Transition& t = m.transitions[st.outcomes + o];
  std::uint32_t keys = 0;
  bool letters = false;
  for (std::uint32_t k = st.keys; k < st.keys + st.key_count; ++k) {
    if (m.keys[k].outcome != o) continue;
    ++keys;
    for (const char ch : m.key(k)) letters = letters || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
  }
  switch (st.kind) {
    case StateKind::match:
      return o >= st.outcome_count - 2 || t.leaf || (keys == 1 && !(st.fold && letters));
    case StateKind::until:
      // The terminator is written from the grammar, so a key set has one.
      return t.leaf && (o == st.outcome_count - 1 || keys == 1);
    case StateKind::span:
      return o != 0 || t.leaf;
    case StateKind::pattern:
      return o == 1 || t.leaf;
    case StateKind::take:
      return t.leaf || (o == 0 && st.count_reg == none && st.count == 0);
    case StateKind::compare:
      return true;
    case StateKind::infix:
      return o == 1 || t.leaf || keys == 1;
  }
  return false;
}

// Whether outcome o of st consumes nothing whatever the input.
constexpr bool consumes_nothing(const StateEntry& st, std::uint32_t o) {
  switch (st.kind) {
    case StateKind::match:
      return o >= st.outcome_count - 2;
    case StateKind::until:
      return false;
    case StateKind::span:
      return o != 0;
    case StateKind::pattern:
      return o == 1;
    case StateKind::take:
      return o == 0 && st.count_reg == none && st.count == 0;
    case StateKind::compare:
      return true;
    case StateKind::infix:
      return o == 1;
  }
  return false;
}

// Whether outcomes o and p of st are one choice for the writer: both consume nothing and their transitions
// do the same, so whichever the writer takes it writes the same (decision 39).
template <class M>
constexpr bool one_choice(const M& m, const StateEntry& st, std::uint32_t o, std::uint32_t p) {
  if (!consumes_nothing(st, o) || !consumes_nothing(st, p)) return false;
  const Transition& a = m.transitions[st.outcomes + o];
  const Transition& b = m.transitions[st.outcomes + p];
  if (a.move != b.move || a.target != b.target || a.resume != b.resume || a.action_count != b.action_count) return false;
  for (std::uint32_t i = 0; i < a.action_count; ++i) {
    const Action& x = m.actions[a.actions + i];
    const Action& y = m.actions[b.actions + i];
    if (x.kind != y.kind || x.arg != y.arg || x.value != y.value) return false;
  }
  return true;
}

// One state's part; each state's is its own constant evaluation (decision 46).
template <class M>
constexpr void check_reversible(const M& m, const Flow<M>& f, std::uint32_t s) {
  {
    if (f.in[s].impossible()) return;
    const StateEntry& st = m.states[s];
    const Ahead a = after_skip(m, st.skip, f.in[s]);
    const std::uint32_t fallback = no_match_outcome<M>(st);
    // Each possible outcome's first events, once; then every pair of them.
    std::vector<Events<M>> events(st.outcome_count);
    std::vector<bool> possible(st.outcome_count);
    for (std::uint32_t o = 0; o < st.outcome_count; ++o) {
      Ahead ao{};
      possible[o] = step(m, st, o, a, ao);
      if (!possible[o]) continue;
      if (!text_kept(m, st, o)) text_not_in_the_tree(s, o);
      events[o] = first_events(m, f, s, o, ao, o != fallback);
    }
    // The writer decides a compare state from the registers it replays, not from the events ahead.
    if (st.kind == StateKind::compare) return;
    for (std::uint32_t o = 0; o < st.outcome_count; ++o) {
      for (std::uint32_t p = o + 1; p < st.outcome_count && possible[o]; ++p) {
        if (possible[p] && events[o].meets(events[p]) && !one_choice(m, st, o, p)) writer_cannot_tell_apart(s, o, p);
      }
    }
  }
}

// ---------------------------------------------------------------------------------------------------
// Reachability, progress and balance (the design, section 8). Each weighs only the outcomes a state can
// take where it stands, as the reversibility check does.

constexpr void state_not_reached(std::uint32_t state) {
  if (state != none) configuration_error("a state the parse can never enter");
}
constexpr void no_progress(std::uint32_t state, std::uint32_t outcome) {
  if (state != none || outcome != none) configuration_error("a cycle of transitions none of which need consume a byte");
}
constexpr void close_with_nothing_open(std::uint32_t state, std::uint32_t outcome) {
  if (state != none || outcome != none) configuration_error("a close on a path where no node of the plugin's is open");
}
constexpr void kind_opened_and_wrapped(std::uint32_t state, std::uint32_t outcome) {
  if (state != none || outcome != none) configuration_error("a kind that is wrapped is also opened or made a leaf, so the writer cannot tell its nodes apart");
}
constexpr void kind_without_a_name(std::uint32_t state, std::uint32_t outcome) {
  if (state != none || outcome != none) configuration_error("an open or leaf names a kind the plugin's name table does not have");
}

// Whether outcome o, possible with a ahead, may leave the cursor where the state found it.
constexpr bool may_stay(const StateEntry& st, std::uint32_t o, const Ahead& a) {
  switch (st.kind) {
    case StateKind::match:
      return o >= st.outcome_count - 2;
    case StateKind::until:
      return o == st.outcome_count - 1 && a.end;
    case StateKind::span:
      return o != 0 || st.min == 0;
    case StateKind::pattern:
      return o == 0 ? st.min == 0 : o == 1 || a.end;
    case StateKind::take:
      return o == 0 ? st.count_reg != none || st.count == 0 : a.end;
    case StateKind::compare:
      return true;
    case StateKind::infix:
      return o == 1;
  }
  return true;
}

template <class M>
constexpr void check_reached(const Flow<M>& f) {
  for (std::uint32_t s = 0; s < M::state_count; ++s) {
    if (f.in[s].impossible()) state_not_reached(s);
  }
}

// No cycle of transitions that may consume nothing. A call's resume is on such a path only when the callee
// may return without consuming; that is worked out first, so a cycle is never made of a call from one place
// and a return to another.
template <class M>
constexpr void check_progress(const M& m, const Flow<M>& f) {
  constexpr std::uint32_t N = M::state_count;
  std::array<bool, N> idle{};  // the state may return, without consuming
  std::array<std::uint64_t, (M::transition_count + 63) / 64> stays{};
  for (std::uint32_t s = 0; s < N; ++s) {
    const StateEntry& st = m.states[s];
    const Ahead a = after_skip(m, st.skip, f.in[s]);
    for (std::uint32_t o = 0; o < st.outcome_count; ++o) {
      Ahead c{};
      if (step(m, st, o, a, c) && may_stay(st, o, a)) stays[(st.outcomes + o) / 64] |= std::uint64_t{1} << ((st.outcomes + o) % 64);
    }
  }
  auto stay = [&](std::uint32_t t) { return (stays[t / 64] >> (t % 64) & 1u) != 0; };
  for (bool changed = true; changed;) {
    changed = false;
    for (std::uint32_t s = 0; s < N; ++s) {
      if (idle[s]) continue;
      const StateEntry& st = m.states[s];
      for (std::uint32_t o = 0; o < st.outcome_count && !idle[s]; ++o) {
        const Transition& t = m.transitions[st.outcomes + o];
        if (!stay(st.outcomes + o)) continue;
        idle[s] = t.move == MoveKind::ret || (t.move == MoveKind::go && idle[t.target]) || (t.move == MoveKind::call && idle[t.target] && idle[t.resume]);
        changed = changed || idle[s];
      }
    }
  }
  // A depth-first search over the edges that may stay; an edge back to a state on the search's path is a
  // cycle. Edge 2o is an outcome's target, edge 2o+1 a call's resume.
  struct Frame {
    std::uint32_t state = 0;
    std::uint32_t edge = 0;
  };
  std::array<std::uint8_t, N> colour{};  // 0 unseen, 1 on the path, 2 done
  std::array<Frame, N> path{};
  for (std::uint32_t root = 0; root < N; ++root) {
    if (colour[root] != 0) continue;
    std::uint32_t depth = 0;
    path[depth++] = Frame{root, 0};
    colour[root] = 1;
    while (depth > 0) {
      Frame& fr = path[depth - 1];
      const StateEntry& st = m.states[fr.state];
      if (fr.edge >= 2 * st.outcome_count) {
        colour[fr.state] = 2;
        --depth;
        continue;
      }
      const std::uint32_t o = fr.edge / 2;
      const bool resume = fr.edge % 2 == 1;
      ++fr.edge;
      const Transition& t = m.transitions[st.outcomes + o];
      if (!stay(st.outcomes + o)) continue;
      std::uint32_t next = none;
      if (!resume && (t.move == MoveKind::go || t.move == MoveKind::call)) next = t.target;
      if (resume && t.move == MoveKind::call && idle[t.target]) next = t.resume;
      if (next == none) continue;
      if (colour[next] == 1) no_progress(fr.state, o);
      if (colour[next] != 0) continue;
      colour[next] = 1;
      path[depth++] = Frame{next, 0};
    }
  }
}

// No close where nothing the plugin opened is open. For each state, the lowest depth, against the depth it
// was entered at, that a path from it reaches before its frame returns (low), and the lowest depth it returns
// at (back); then the lowest depth each state is entered at from the start (at). A close that may take the
// depth below zero is a fault; a cycle that closes more than it opens never settles, and is one too.
template <class M>
constexpr void check_balance(const M& m, const Flow<M>& f) {
  constexpr std::uint32_t N = M::state_count;
  constexpr std::int64_t never = std::int64_t{1} << 40;
  constexpr std::uint32_t rounds = 4 * N + 16;
  // Each transition's effect on the depth, once: its lowest point and where it ends; and whether its outcome
  // is possible.
  struct Effect {
    std::int64_t lowest = 0;
    std::int64_t net = 0;
    bool possible = false;
  };
  std::vector<Effect> effects(M::transition_count);
  for (std::uint32_t s = 0; s < N; ++s) {
    const StateEntry& st = m.states[s];
    const Ahead a = after_skip(m, st.skip, f.in[s]);
    for (std::uint32_t o = 0; o < st.outcome_count; ++o) {
      const Transition& t = m.transitions[st.outcomes + o];
      Effect& e = effects[st.outcomes + o];
      Ahead c{};
      e.possible = step(m, st, o, a, c);
      for (std::uint32_t i = t.actions; i < t.actions + t.action_count; ++i) {
        if (m.actions[i].kind == ActionKind::open) ++e.net;
        if (m.actions[i].kind == ActionKind::close) e.lowest = std::min(e.lowest, --e.net);
      }
    }
  }
  std::array<std::int64_t, N> low{};
  std::array<std::int64_t, N> back{};
  back.fill(never);
  std::uint32_t unsettled = none;
  // A state's low and back come from its targets', which a grammar mostly lists after it: the states are
  // swept last first, so that most of them settle in few rounds. The fixpoint does not depend on the order.
  for (std::uint32_t r = 0; r <= rounds; ++r) {
    unsettled = none;
    for (std::uint32_t s = N; s-- > 0;) {
      const StateEntry& st = m.states[s];
      for (std::uint32_t o = 0; o < st.outcome_count; ++o) {
        const Effect& e = effects[st.outcomes + o];
        if (!e.possible) continue;
        const Transition& t = m.transitions[st.outcomes + o];
        std::int64_t l = e.lowest;
        std::int64_t b = never;
        if (t.move == MoveKind::ret) b = e.net;
        if (t.move == MoveKind::go) {
          l = std::min(l, e.net + low[t.target]);
          if (back[t.target] != never) b = e.net + back[t.target];
        }
        if (t.move == MoveKind::call) {
          l = std::min(l, e.net + low[t.target]);
          if (back[t.target] != never) {
            l = std::min(l, e.net + back[t.target] + low[t.resume]);
            if (back[t.resume] != never) b = e.net + back[t.target] + back[t.resume];
          }
        }
        if (l < low[s]) low[s] = l, unsettled = s;
        if (b < back[s]) back[s] = b, unsettled = s;
      }
    }
    if (unsettled == none) break;
  }
  if (unsettled != none) close_with_nothing_open(unsettled, none);
  // The depth each state is entered at; a state is looked at again only when its depth has fallen. A
  // depth only falls, so a close checked at each fall is checked at the lowest depth too.
  std::array<std::int64_t, N> at{};
  std::array<bool, N> fell{};
  at.fill(never);
  at[0] = 0;
  fell[0] = true;
  for (std::uint32_t r = 0; r <= rounds; ++r) {
    unsettled = none;
    for (std::uint32_t s = 0; s < N; ++s) {
      if (!fell[s]) continue;
      fell[s] = false;
      const StateEntry& st = m.states[s];
      for (std::uint32_t o = 0; o < st.outcome_count; ++o) {
        const Effect& e = effects[st.outcomes + o];
        if (!e.possible) continue;
        const Transition& t = m.transitions[st.outcomes + o];
        if (at[s] + e.lowest < 0) close_with_nothing_open(s, o);
        auto lower = [&](std::uint32_t to, std::int64_t d) {
          if (d < at[to]) at[to] = d, fell[to] = true, unsettled = to;
        };
        if (t.move == MoveKind::go || t.move == MoveKind::call) lower(t.target, at[s] + e.net);
        if (t.move == MoveKind::call && back[t.target] != never) lower(t.resume, at[s] + e.net + back[t.target]);
      }
    }
    if (unsettled == none) break;
  }
  if (unsettled != none) close_with_nothing_open(unsettled, none);
}

// Every open, leaf and wrap names a kind in the plugin's name table; and a kind that is wrapped is never
// opened nor made a leaf, since the writer knows a wrapped node by its kind.
template <std::size_t K, class M>
constexpr void check_kinds(const M& m) {
  std::array<bool, K> wrapped{};
  for (const Action& a : m.actions) {
    if (a.kind == ActionKind::wrap && a.arg < K) wrapped[a.arg] = true;
  }
  for (std::uint32_t s = 0; s < M::state_count; ++s) {
    const StateEntry& st = m.states[s];
    for (std::uint32_t o = 0; o < st.outcome_count; ++o) {
      const Transition& t = m.transitions[st.outcomes + o];
      for (std::uint32_t i = t.actions; i < t.actions + t.action_count; ++i) {
        const Action& a = m.actions[i];
        if ((a.kind == ActionKind::open || a.kind == ActionKind::leaf || a.kind == ActionKind::wrap) && a.arg >= K) kind_without_a_name(s, o);
        if ((a.kind == ActionKind::open || a.kind == ActionKind::leaf) && a.arg < K && wrapped[a.arg]) kind_opened_and_wrapped(s, o);
      }
    }
  }
}

// Decision 46: the build, the flow and each check are static members, each its own constant evaluation,
// so that a compiler's limit on one evaluation applies to each part and not to their sum.
template <class Kind, class... States>
struct Compiled {
  static constexpr std::size_t kind_count = KindNames<Kind>::names.size();
  static constexpr Cursor total = base_of<sizeof...(States), States...>();
  using M = Machine<sizeof...(States), total.transition, total.action, total.chars, total.trie, total.key, total.pattern>;

  // Joins the piece of state I. The tries are packed end to end, at trie_at, as the nodes are used; the
  // nodes the keys share leave the rest of the table free at its end.
  template <std::uint32_t I, class S>
  static constexpr void join(M& m, std::uint32_t& trie_at) {
    constexpr const Piece<S>& p = Built<S, I, States...>::piece;
    const std::uint32_t shift = p.trie.base - trie_at;
    auto moved = [&](std::uint32_t n) { return n == none ? none : n - shift; };
    m.states[I] = p.states.items[0];
    m.states[I].trie = moved(m.states[I].trie);
    for (std::uint32_t j = 0; j < p.trie_used; ++j) {
      TrieNode t = p.trie.items[j];
      t.lo = moved(t.lo);
      t.eq = moved(t.eq);
      t.hi = moved(t.hi);
      m.trie[trie_at + j] = t;
    }
    trie_at += p.trie_used;
    place(m.transitions, p.transitions);
    place(m.actions, p.actions);
    place(m.chars, p.chars);
    place(m.keys, p.keys);
    place(m.patterns, p.patterns);
    if (p.registers > m.registers) m.registers = p.registers;
    if (p.frame_registers > m.frame_registers) m.frame_registers = p.frame_registers;
  }
  static constexpr M build() {
    M m{};
    std::uint32_t trie_at = 0;
    [&]<std::size_t... I>(std::index_sequence<I...>) {
      // A braced list is evaluated in order, so the tries are packed in the order of the states.
      [[maybe_unused]] const std::array<bool, sizeof...(I)> joined{(join<static_cast<std::uint32_t>(I), States>(m, trie_at), true)...};
    }(std::index_sequence_for<States...>{});
    return m;
  }
  static constexpr M machine = build();
  // The flow, in sweeps of up to visits states each; the last sweep leaves no state dirty.
  static constexpr std::uint32_t visits = 48;
  template <std::uint32_t K>
  static constexpr FlowRun<M> sweep() {
    if constexpr (K == 0) {
      return flow_sweep(machine, flow_start<M>(), visits);
    } else {
      return flow_sweep(machine, sweeps<K - 1>, visits);
    }
  }
  template <std::uint32_t K>
  static constexpr FlowRun<M> sweeps = sweep<K>();
  template <std::uint32_t K>
  static constexpr const Flow<M>& settle() {
    if constexpr (sweeps<K>.done) {
      return sweeps<K>.f;
    } else {
      return settle<K + 1>();
    }
  }
  static constexpr Flow<M> flowed = settle<0>();
  static constexpr bool kinds = (check_kinds<kind_count>(machine), true);
  static constexpr bool reached = (check_reached(flowed), true);
  static constexpr bool progress = (check_progress(machine, flowed), true);
  static constexpr bool balance = (check_balance(machine, flowed), true);
  template <std::uint32_t S>
  static constexpr bool reversible_at = (check_reversible(machine, flowed, S), true);
  static constexpr bool reversible = []<std::size_t... I>(std::index_sequence<I...>) {
    constexpr std::array<bool, sizeof...(I)> each{reversible_at<static_cast<std::uint32_t>(I)>...};
    for (const bool b : each) {
      if (!b) return false;
    }
    return true;
  }(std::index_sequence_for<States...>{});
};

}  // namespace detail

// The machine of a grammar. Kind is the plugin's node-kind enumeration; the first state is the entry.
template <class Kind, class... States>
consteval auto grammar() {
  static_assert(std::is_enum_v<Kind>, "a grammar's first argument is its node-kind enumeration");
  static_assert(sizeof...(States) > 0, "a grammar has at least one state");
  static_assert(requires { KindNames<Kind>::names.size(); }, "a grammar's kinds have a name table: specialise parsetree::KindNames");
  constexpr std::size_t kind_count = KindNames<Kind>::names.size();
  static_assert(kind_count > 0 && kind_count < 0xFFFFu, "a name table holds 1 to 0xFFFE kinds");
  using C = detail::Compiled<Kind, States...>;
  static_assert(C::kinds && C::reached && C::progress && C::balance && C::reversible);
  return C::machine;
}

}  // namespace parsetree
