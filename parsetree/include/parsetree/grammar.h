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

#include "parsetree/core.h"

namespace parsetree {

// Never defined, and not constexpr: a configuration fault found while the machine is built calls it,
// which stops the compiler at the call with the reason in view.
void configuration_error(const char* reason);

enum class StateKind : std::uint8_t { match, until, span, take };
enum class MoveKind : std::uint8_t { go, call, ret, stop };
enum class ActionKind : std::uint8_t { open, close, leaf, set, capture, length };

// What a transition does before it moves.
struct Action {
  ActionKind kind = ActionKind::close;
  std::uint32_t arg = 0;
  std::uint64_t value = 0;
};

// A register, by number. Registers are unsigned 64-bit integers, zero when a parse starts.
struct Reg {
  std::uint32_t index;
};
constexpr Reg reg(std::uint32_t index) { return Reg{index}; }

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

// The register actions: set a constant; capture the state's text as a decimal number; store its length.
constexpr Action set(Reg r, std::uint64_t value) { return Action{ActionKind::set, r.index, value}; }
constexpr Action capture(Reg r) { return Action{ActionKind::capture, r.index, 0}; }
constexpr Action length(Reg r) { return Action{ActionKind::length, r.index, 0}; }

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
enum class Tag : std::uint8_t { key, no_match, end, matched, done };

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

// How many bytes a take state consumes: a constant, or a register's value.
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
struct Take : State {
  static constexpr StateKind kind = StateKind::take;
};

// ---------------------------------------------------------------------------------------------------
// The machine: what grammar<>() derives from a plugin's states.

struct Key {
  std::uint32_t offset = 0;
  std::uint32_t length = 0;
  std::uint32_t outcome = none;
};

struct Transition {
  std::uint32_t actions = 0;
  std::uint32_t action_count = 0;
  MoveKind move = MoveKind::stop;
  std::uint32_t target = none;
  std::uint32_t resume = none;
  // The transition makes the state's text a leaf, so it is not a literal token.
  bool leaf = false;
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
  // Match: the boundary; until: the bytes a terminator or the escape starts with; span: the class.
  ByteSet set{};
  bool fold = false;
  int escape = -1;
  std::uint32_t min = 0;
  std::uint32_t count = 0;
  std::uint32_t count_reg = none;
  SkipEntry skip{};
};

template <std::size_t NS, std::size_t NO, std::size_t NA, std::size_t NC, std::size_t NT, std::size_t NK>
struct Machine {
  static constexpr std::uint32_t state_count = NS;
  static constexpr std::size_t transition_count = NO;
  static constexpr std::size_t action_count = NA;
  std::uint32_t registers = 0;
  std::array<StateEntry, NS> states{};
  std::array<Transition, NO> transitions{};
  std::array<Action, NA> actions{};
  std::array<char, NC> chars{};
  std::array<TrieNode, NT> trie{};
  std::array<Key, NK> keys{};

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

// The outcomes a state of each kind has besides one per key set.
constexpr std::uint32_t fixed_outcomes(StateKind k) {
  switch (k) {
    case StateKind::match:
      return 2;  // no_match, end
    case StateKind::until:
      return 1;  // end
    case StateKind::span:
      return 3;  // matched, no_match, end
    case StateKind::take:
      return 2;  // done, end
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
      if (tag == Tag::matched) return 0;
      if (tag == Tag::no_match) return 1;
      if (tag == Tag::end) return 2;
      break;
    case StateKind::take:
      if (tag == Tag::done) return 0;
      if (tag == Tag::end) return 1;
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
};

template <class M>
constexpr std::uint32_t add_chars(M& m, Cursor& at, std::string_view text) {
  const std::uint32_t offset = at.chars;
  for (const char c : text) m.chars[at.chars++] = c;
  return offset;
}

template <class M>
constexpr void note_register(M& m, std::uint32_t index) {
  if (index == none) return;
  if (index >= 256) configuration_error("a register number over 255");
  if (index + 1 > m.registers) m.registers = index + 1;
}

// Inserts the keys keys[first, first + count) into the state's trie, medians first, so that each run of
// siblings is balanced.
template <class M>
constexpr std::uint32_t build_trie(M& m, Cursor& at, std::uint32_t first, std::uint32_t count, bool fold) {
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
        m.trie[n].outcome = m.keys[k].outcome;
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
      if (a.kind == ActionKind::set || a.kind == ActionKind::capture || a.kind == ActionKind::length) note_register(m, a.arg);
      if ((a.kind == ActionKind::open || a.kind == ActionKind::leaf) && a.arg >= 0xFFFFu) configuration_error("a node kind outside 0 to 0xFFFE");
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
  } else {
    st.count = S::rule.count.value;
    st.count_reg = S::rule.count.reg;
    note_register(m, st.count_reg);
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

// ---------------------------------------------------------------------------------------------------
// What may lie ahead of the cursor, as the grammar alone tells it: the next byte is one of a set, or the
// input is at its end. The checks and the writer read the same rules, so the writer only ever weighs
// outcomes the parse could have taken where it stands.

constexpr ByteSet meet(ByteSet a, const ByteSet& b) { return a - ~b; }

struct Ahead {
  ByteSet next{};
  bool end = false;
  constexpr bool impossible() const { return next.empty() && !end; }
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

// Whether a match state's keys are all one byte, none of them in its boundary: its no_match then says the
// next byte starts no key.
template <class M>
constexpr bool single_bytes(const M& m, const StateEntry& st) {
  for (std::uint32_t k = st.keys; k < st.keys + st.key_count; ++k) {
    if (m.keys[k].length != 1) return false;
  }
  return meet(first_bytes(m, st, none), st.set).empty();
}

// Whether outcome o of st can happen with a ahead of the cursor, a taken after the state's skip, and if so
// what lies ahead after it. It follows the engine's routines: walk, scan, run_span and run_take.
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
        const ByteSet rest = single_bytes(m, st) ? a.next - first_bytes(m, st, none) : a.next;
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
        "an outcome consumes text no leaf holds and the grammar does not fix: a key set of several keys, a folded key, or an until, span or take with no leaf");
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

// Every state's entry and return targets, to a fixpoint from the entry state.
template <class M>
constexpr Flow<M> flow(const M& m) {
  Flow<M> f{};
  f.in[0] = anything;
  f.add_ret(0, M::state_count);
  for (bool changed = true; changed;) {
    changed = false;
    for (std::uint32_t s = 0; s < M::state_count; ++s) {
      if (f.in[s].impossible()) continue;
      const StateEntry& st = m.states[s];
      const Ahead a = after_skip(m, st.skip, f.in[s]);
      for (std::uint32_t o = 0; o < st.outcome_count; ++o) {
        Ahead c{};
        if (!step(m, st, o, a, c)) continue;
        const Transition& t = m.transitions[st.outcomes + o];
        if (t.move == MoveKind::go) {
          changed = f.enter(t.target, c) || changed;
          changed = f.add_rets(t.target, s) || changed;
        } else if (t.move == MoveKind::call) {
          changed = f.enter(t.target, c) || changed;
          changed = f.add_ret(t.target, t.resume) || changed;
          changed = f.add_rets(t.resume, s) || changed;
        } else if (t.move == MoveKind::ret) {
          for (std::uint32_t r = 0; r < M::state_count; ++r) {
            if (f.ret_to(s, r)) changed = f.enter(r, c) || changed;
          }
        }
      }
    }
  }
  return f;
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

constexpr bool is_tree_action(const Action& a) { return a.kind == ActionKind::open || a.kind == ActionKind::leaf || a.kind == ActionKind::close; }

// The events the path through outcome o of state s can begin with, where c lies ahead after the outcome.
// It follows the writer's search: calls push, a ret pops or continues where the state may return to, and a
// state is searched again only when more may lie ahead of it than before. With again false, a path back
// to s itself is not followed: that is a no_match retried, and s's other outcomes are weighed directly.
template <class M>
constexpr Events<M> first_events(const M& m, const Flow<M>& f, std::uint32_t s, std::uint32_t o, const Ahead& c, bool again) {
  constexpr std::uint32_t N = M::state_count;
  constexpr std::size_t room = 4 * N + 64;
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
  std::array<Frame, room> frames{};
  std::array<Item, room> items{};
  std::size_t nframes = 0;
  std::size_t nitems = 0;
  if (!again) seen[s] = anything;

  auto visit = [&](std::uint32_t x, std::uint32_t frame, std::uint32_t base, const Ahead& a) {
    if (a.impossible() || a.within(seen[x])) return;
    seen[x] = seen[x] | a;
    if (nitems == room) check_out_of_room(s);
    items[nitems++] = Item{x, frame, base, seen[x]};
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
      if (nframes == room) check_out_of_room(s);
      frames[nframes] = Frame{t.resume, p.frame};
      visit(t.target, static_cast<std::uint32_t>(nframes++), p.base, p.ahead);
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
  while (nitems > 0) {
    const Item it = items[--nitems];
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
  return st.kind == StateKind::match || st.kind == StateKind::span ? st.outcome_count - 2 : none;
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
    case StateKind::take:
      return t.leaf || (o == 0 && st.count_reg == none && st.count == 0);
  }
  return false;
}

template <class M>
constexpr void check_reversible(const M& m) {
  const Flow<M> f = flow(m);
  for (std::uint32_t s = 0; s < M::state_count; ++s) {
    if (f.in[s].impossible()) continue;
    const StateEntry& st = m.states[s];
    const Ahead a = after_skip(m, st.skip, f.in[s]);
    const std::uint32_t fallback = no_match_outcome<M>(st);
    for (std::uint32_t o = 0; o < st.outcome_count; ++o) {
      Ahead ao{};
      if (!step(m, st, o, a, ao)) continue;
      if (!text_kept(m, st, o)) text_not_in_the_tree(s, o);
      const Events<M> eo = first_events(m, f, s, o, ao, o != fallback);
      for (std::uint32_t p = o + 1; p < st.outcome_count; ++p) {
        Ahead ap{};
        if (!step(m, st, p, a, ap)) continue;
        if (eo.meets(first_events(m, f, s, p, ap, p != fallback))) writer_cannot_tell_apart(s, o, p);
      }
    }
  }
}

}  // namespace detail

// The machine of a grammar. Kind is the plugin's node-kind enumeration; the first state is the entry.
template <class Kind, class... States>
consteval auto grammar() {
  static_assert(std::is_enum_v<Kind>, "a grammar's first argument is its node-kind enumeration");
  static_assert(sizeof...(States) > 0, "a grammar has at least one state");
  using M =
      Machine<sizeof...(States), (detail::outcomes_of<States>() + ...), (detail::RuleTraits<detail::RuleOf<States>>::actions + ... + 0),
              (detail::chars_of<States>() + ... + 0), (detail::trie_of<States>() + ... + 0), (detail::RuleTraits<detail::RuleOf<States>>::keys + ... + 0)>;
  M m{};
  detail::Cursor at{};
  std::uint32_t index = 0;
  ((detail::add_state<States, States...>(m, at, index), ++index), ...);
  detail::check_reversible(m);
  return m;
}

}  // namespace parsetree
