//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

#pragma once

// The design, section 7: the writer runs the grammar's machine with the input replaced by the tree. A
// match writes the key it took, from the configuration; the other kinds write their leaf's text; a skip
// rule is re-run over the source at the writer's own source cursor, and what it finds is copied. Nothing
// else is read from the source: a node's extent is never copied.
//
// Each state's outcome is chosen by the reversibility rule: the outcome whose path begins with the tree's
// next event (an open or a leaf of a kind, a close, or the end), following calls and, for ret, the return
// stack; the outcome no_match only when no other outcome's path fits.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

#include "parsetree/core.h"
#include "parsetree/grammar.h"
#include "parsetree/limits.h"
#include "parsetree/tree.h"

namespace parsetree {

template <const auto& G>
class Writer {
  using M = std::remove_cvref_t<decltype(G)>;
  static constexpr std::uint32_t N = M::state_count;

  enum class Type : std::uint8_t { open, leaf, close, wrap, finished };

  // The kinds the grammar wraps. A node of one is entered with no event, and where its children end it is
  // a wrap event (the check keeps a wrapped kind from being opened or made a leaf).
  static constexpr std::uint32_t kinds = [] {
    std::uint32_t k = 0;
    for (const Action& a : G.actions) {
      if (a.kind == ActionKind::wrap && a.arg + 1 > k) k = a.arg + 1;
    }
    return k;
  }();
  static constexpr std::array<bool, kinds> wrapped_kinds = [] {
    std::array<bool, kinds> w{};
    for (const Action& a : G.actions) {
      if (a.kind == ActionKind::wrap) w[a.arg] = true;
    }
    return w;
  }();
  static constexpr bool wrapped(std::uint16_t k) {
    if constexpr (kinds == 0) {
      return false;
    } else {
      return k < kinds && wrapped_kinds[k];
    }
  }
  struct Event {
    Type type;
    std::uint16_t kind;
    std::uint32_t node;
  };

  // The tree's events in order: the next node to enter, and the node that is open.
  struct Events {
    const Tree& tree;
    std::uint32_t next;
    std::uint32_t parent;

    Event peek() const {
      if (next != none) return Event{tree.is_leaf(next) ? Type::leaf : Type::open, tree[next].kind, next};
      if (parent != tree.root()) return Event{wrapped(tree[parent].kind) ? Type::wrap : Type::close, tree[parent].kind, parent};
      return Event{Type::finished, 0, none};
    }
    void advance() {
      const Event e = peek();
      if (e.type == Type::leaf) {
        next = tree[next].next_sibling;
      } else if (e.type == Type::open) {
        parent = next;
        next = tree[next].first_child;
      } else if (e.type == Type::close || e.type == Type::wrap) {
        next = tree[parent].next_sibling;
        parent = tree[parent].parent;
      }
      enter();
    }
    // Into any wrapped nodes that begin here: they have no event of their own until their children end.
    void enter() {
      while (next != none && !tree.is_leaf(next) && wrapped(tree[next].kind)) {
        parent = next;
        next = tree[next].first_child;
      }
    }
  };

  // The return stack as a query sees it: the writer's own, with the calls the query has followed on top.
  struct Frame {
    std::uint32_t state;
    const Frame* below;
  };
  struct Stack {
    const std::uint32_t* base;
    std::uint32_t depth;
    const Frame* pushed;
  };
  // The states a search has been through, with what may lie ahead of each: a state is searched again only
  // when more may lie ahead of it than before, as in the check.
  enum class Read : std::uint8_t { not_read, top, deeper };
  struct Seen {
    std::array<detail::Ahead, N> ahead{};
    // How the search read the writer's own return stack: not at all, its top frame only (or that it is
    // empty), or further down.
    Read read = Read::not_read;
    std::uint32_t depth = 0;  // the writer's depth when the search began
  };

  // The outcomes chosen so far in this write, by state, what lay ahead, the event and, when the search read
  // it, the return stack's top frame: the choice is the same whenever these are. A choice whose search read
  // further down the stack, or found it empty, is not kept.
  struct Choice {
    detail::Ahead here;
    detail::Ahead after;
    Type type;
    std::uint16_t kind;
    bool keyed;         // whether top is part of the key
    std::uint32_t top;  // the return stack's top frame, none when it is empty
    std::uint32_t outcome = none;
  };
  static constexpr std::uint32_t ways = 4;
  struct Choices {
    std::array<std::array<Choice, ways>, N> at{};
    std::array<std::uint8_t, N> fill{};
    const Choice* find(std::uint32_t s, const detail::Ahead& here, const Event& e, std::uint32_t top) const {
      for (const Choice& c : at[s]) {
        if (c.outcome != none && c.type == e.type && c.kind == e.kind && (!c.keyed || c.top == top) && c.here == here) return &c;
      }
      return nullptr;
    }
    void keep(std::uint32_t s, const detail::Ahead& here, const Event& e, bool keyed, std::uint32_t top, std::uint32_t o, const detail::Ahead& after) {
      at[s][fill[s]] = Choice{here, after, e.type, e.kind, keyed, top, o};
      fill[s] = static_cast<std::uint8_t>((fill[s] + 1) % ways);
    }
  };

 public:
  // Writes the tree to out, which has append(const char*, std::size_t). The source is the one the tree
  // was parsed from, read for trivia only. Returns false when the tree is not one this grammar yields.
  template <class Out>
  static bool write(const Tree& tree, Workspace& workspace, Out& out) {
    const std::string_view src = tree.source();
    std::uint32_t* returns = workspace.returns();
    const std::uint32_t depth_limit = workspace.limits().return_depth;
    std::uint32_t depth = 0;
    Events events{tree, tree[tree.root()].first_child, tree.root()};
    events.enter();
    std::uint32_t scur = 0;
    std::uint32_t idle = 0;
    std::uint32_t s = 0;
    detail::Ahead ahead = detail::anything;
    Choices choices{};
    // The registers, replayed as the parse ran them: the register actions, and a call's save of the frame.
    constexpr std::uint32_t F = G.frame_registers;
    std::array<std::uint64_t, G.registers> r{};
    std::array<std::uint64_t, F> f{};
    std::uint64_t* frames = workspace.frames(F);
    constexpr std::uint32_t tables = detail::table_count(G);
    SymbolTable* symbols = tables > 0 ? workspace.symbols(tables) : nullptr;
    auto slot = [&](std::uint32_t i) -> std::uint64_t& { return (i & detail::frame_bit) != 0 ? f.data()[i & 0xFFu] : r.data()[i]; };

    while (s < N) {
      const StateEntry& st = G.states[s];
      if (st.skip.any) {
        const std::uint32_t q = skip(st.skip, src, scur);
        out.append(src.data() + scur, q - scur);
        scur = q;
      }

      // Only the outcomes the parse could have taken here are weighed, as the check weighed them.
      const detail::Ahead here = detail::after_skip(G, st.skip, ahead);
      const Event e = events.peek();
      std::uint32_t o = none;
      const std::uint32_t top = depth == 0 ? none : returns[depth - 1];
      if (st.kind == StateKind::compare) {
        // Decided as the parse decided it, from the registers replayed so far.
        const std::uint64_t v = slot(st.compare_reg);
        const std::uint64_t with = st.count_reg != none ? slot(st.count_reg) : st.count;
        o = v < with ? 0 : v == with ? 1 : 2;
        ahead = here;
      } else if (const Choice* c = choices.find(s, here, e, top)) {
        o = c->outcome;
        ahead = c->after;
      } else {
        const std::uint32_t fallback = no_match_of(st);
        Read read = Read::not_read;
        for (std::uint32_t i = 0; i < st.outcome_count && o == none; ++i) {
          detail::Ahead after{};
          if (i == fallback || !detail::step(G, st, i, here, after)) continue;
          Seen seen{};
          seen.depth = depth;
          const bool found = begins(st.outcomes + i, e, Stack{returns, depth, nullptr}, after, seen);
          read = std::max(read, seen.read);
          if (found) {
            o = i;
            ahead = after;
          }
        }
        if (o == none && fallback != none && detail::step(G, st, fallback, here, ahead)) o = fallback;
        if (o == none) return false;
        // An outcome that is one choice with the one taken may be the one the parse took: either may lie ahead.
        for (std::uint32_t i = 0; i < st.outcome_count; ++i) {
          detail::Ahead after{};
          if (i != o && detail::one_choice(G, st, o, i) && detail::step(G, st, i, here, after)) ahead = ahead | after;
        }
        if (read != Read::deeper) choices.keep(s, here, e, read == Read::top, top, o, ahead);
      }

      const Transition& t = G.transitions[st.outcomes + o];
      const bool key = o < st.outcome_count - fixed(st.kind);
      // A match's key is the leaf's text when it makes a leaf, and a literal otherwise.
      // The check has shown that any other text an outcome consumes is in a leaf.
      if (st.kind == StateKind::match && key && !t.leaf) {
        const std::string_view k = first_key(st, o);
        out.append(k.data(), k.size());
        scur += static_cast<std::uint32_t>(k.size());
      }
      // An infix's operator, from its leaf or the one the state has, must be one the parse would take here.
      std::uint32_t rhs = 0;
      if (st.kind == StateKind::infix && o == 0) {
        const std::string_view text = t.leaf ? token_of(st, o, key, t, events) : G.key(st.keys);
        const std::uint32_t k = operator_of(st, text);
        if (k == none || G.keys[k].prec < slot(st.compare_reg)) return false;
        rhs = G.keys[k].rhs;
        if (!t.leaf) {
          out.append(text.data(), text.size());
          scur += static_cast<std::uint32_t>(text.size());
        }
      }

      if (F > 0 && t.move == MoveKind::call && depth < depth_limit) std::copy_n(f.data(), F, frames + std::size_t{depth} * F);
      const std::string_view token = t.reads_token ? token_of(st, o, key, t, events) : std::string_view{};
      bool moved = false;
      for (std::uint32_t a = t.actions; a < t.actions + t.action_count; ++a) {
        const Action& act = G.actions[a];
        if (act.kind == ActionKind::set) {
          slot(act.arg) = act.value;
          continue;
        }
        if (act.kind == ActionKind::add) {
          slot(act.arg) += act.value;
          continue;
        }
        if (act.kind == ActionKind::capture) {
          slot(act.arg) = detail::decimal(reinterpret_cast<const unsigned char*>(token.data()), static_cast<std::uint32_t>(token.size()));
          continue;
        }
        if (act.kind == ActionKind::length) {
          slot(act.arg) = token.size();
          continue;
        }
        if (act.kind == ActionKind::precedence) {
          slot(act.arg) = rhs;
          continue;
        }
        // The symbol actions, with the token as the parse had it. A full table is a tree no parse yields.
        if (act.kind == ActionKind::declare || act.kind == ActionKind::declare_from) {
          const std::uint64_t tag = act.kind == ActionKind::declare ? act.value : slot(static_cast<std::uint32_t>(act.value));
          if (!symbols[act.arg].declare(token, tag)) return false;
          continue;
        }
        if (act.kind == ActionKind::lookup) {
          slot(static_cast<std::uint32_t>(act.value)) = symbols[act.arg].lookup(token);
          continue;
        }
        if (act.kind == ActionKind::scope_push) {
          if (!symbols[act.arg].push()) return false;
          continue;
        }
        if (act.kind == ActionKind::scope_pop) {
          symbols[act.arg].pop();
          continue;
        }
        const Event next = events.peek();
        if (!fits(act, next)) return false;
        if (act.kind == ActionKind::wrap) {
          // The count the parse had: the constant, or the register as replayed, over 0xFFFFFFFF as that.
          const bool counted = (act.value & detail::count_in_register) != 0;
          const std::uint64_t count = counted ? slot(static_cast<std::uint32_t>(act.value & 0x1FFu)) : act.value;
          if (!holds(tree, next.node, count > 0xFFFFFFFFu ? 0xFFFFFFFFu : count)) return false;
        }
        if (act.kind == ActionKind::leaf) {
          const std::string_view text = tree.text(next.node);
          out.append(text.data(), text.size());
          scur = tree[next.node].offset + tree[next.node].length;
        }
        events.advance();
        moved = true;
      }
      if (st.kind == StateKind::until && key) {
        const std::string_view k = first_key(st, o);
        out.append(k.data(), k.size());
        scur += static_cast<std::uint32_t>(k.size());
      }
      // A loop of states that consume no event is a tree the grammar does not yield.
      idle = moved ? 0 : idle + 1;
      if (idle > N) return false;

      if (t.move == MoveKind::go) {
        s = t.target;
      } else if (t.move == MoveKind::call) {
        if (depth == depth_limit) return false;
        returns[depth++] = t.resume;
        s = t.target;
      } else if (t.move == MoveKind::ret) {
        if (depth == 0) {
          s = N;
        } else {
          --depth;
          if (F > 0) std::copy_n(frames + std::size_t{depth} * F, F, f.data());
          s = returns[depth];
        }
      } else {
        s = N;
      }
    }
    return events.peek().type == Type::finished;
  }

 private:
  static constexpr std::uint32_t fixed(StateKind k) { return detail::fixed_outcomes(k); }

  static constexpr std::uint32_t no_match_of(const StateEntry& st) { return detail::no_match_outcome<M>(st); }

  static std::string_view first_key(const StateEntry& st, std::uint32_t o) {
    for (std::uint32_t k = st.keys; k < st.keys + st.key_count; ++k) {
      if (G.keys[k].outcome == o) return G.key(k);
    }
    return {};
  }

  // The token the parse's state consumed, as the writer writes it: a leaf's text, or a match's key.
  static std::string_view token_of(const StateEntry& st, std::uint32_t o, bool key, const Transition& t, Events events) {
    if (t.leaf) {
      for (std::uint32_t a = t.actions; a < t.actions + t.action_count; ++a) {
        const Action& act = G.actions[a];
        if (act.kind == ActionKind::leaf) return events.peek().type == Type::leaf ? events.tree.text(events.peek().node) : std::string_view{};
        if (act.kind == ActionKind::open || act.kind == ActionKind::close || act.kind == ActionKind::wrap) events.advance();
      }
    }
    if (st.kind == StateKind::match && key) return first_key(st, o);
    if (st.kind == StateKind::infix && o == 0) return first_key(st, o);
    return {};
  }

  // The key of an infix state whose text is this, or none.
  static std::uint32_t operator_of(const StateEntry& st, std::string_view text) {
    for (std::uint32_t k = st.keys; k < st.keys + st.key_count; ++k) {
      if (G.key(k) == text) return k;
    }
    return none;
  }

  static bool fits(const Action& a, const Event& e) {
    if (a.kind == ActionKind::close) return e.type == Type::close;
    const Type want = a.kind == ActionKind::open ? Type::open : a.kind == ActionKind::wrap ? Type::wrap : Type::leaf;
    return e.type == want && e.kind == static_cast<std::uint16_t>(a.arg);
  }

  // Whether a wrap of count made node w: it has count children, or fewer and nothing before it to take.
  static bool holds(const Tree& tree, std::uint32_t w, std::uint64_t count) {
    std::uint64_t n = 0;
    for (std::uint32_t x = tree[w].first_child; x != none && n <= count; x = tree[x].next_sibling) ++n;
    return n == count || (n < count && tree[tree[w].parent].first_child == w);
  }

  // Whether the path through transition t, with c ahead after it, begins with event e.
  static bool begins(std::uint32_t t, const Event& e, Stack rs, const detail::Ahead& c, Seen& seen) {
    const Transition& tr = G.transitions[t];
    for (std::uint32_t a = tr.actions; a < tr.actions + tr.action_count; ++a) {
      const Action& act = G.actions[a];
      if (detail::is_tree_action(act)) return fits(act, e);
    }
    if (tr.move == MoveKind::go) return state_begins(tr.target, e, rs, c, seen);
    if (tr.move == MoveKind::call) {
      const Frame f{tr.resume, rs.pushed};
      return state_begins(tr.target, e, Stack{rs.base, rs.depth, &f}, c, seen);
    }
    if (tr.move == MoveKind::ret) {
      if (rs.pushed != nullptr) return state_begins(rs.pushed->state, e, Stack{rs.base, rs.depth, rs.pushed->below}, c, seen);
      // The top frame, or an empty stack, may key a kept choice; a frame further down may not.
      seen.read = std::max(seen.read, rs.depth == seen.depth ? Read::top : Read::deeper);
      if (rs.depth > 0) return state_begins(rs.base[rs.depth - 1], e, Stack{rs.base, rs.depth - 1, nullptr}, c, seen);
    }
    return e.type == Type::finished;
  }

  static bool state_begins(std::uint32_t s, const Event& e, Stack rs, const detail::Ahead& c, Seen& seen) {
    if (c.impossible() || c.within(seen.ahead[s])) return false;
    seen.ahead[s] = seen.ahead[s] | c;
    const StateEntry& st = G.states[s];
    const detail::Ahead a = detail::after_skip(G, st.skip, seen.ahead[s]);
    for (std::uint32_t i = 0; i < st.outcome_count; ++i) {
      detail::Ahead after{};
      if (detail::step(G, st, i, a, after) && begins(st.outcomes + i, e, rs, after, seen)) return true;
    }
    return false;
  }

  static std::uint32_t skip(const SkipEntry& k, std::string_view src, std::uint32_t at) {
    const auto size = static_cast<std::uint32_t>(src.size());
    for (;;) {
      while (at < size && k.space.has(static_cast<unsigned char>(src[at]))) ++at;
      bool again = false;
      for (std::uint32_t i = 0; i < k.comments && !again; ++i) {
        const std::string_view open = G.text(k.open[i], k.open_length[i]);
        if (src.substr(at, open.size()) != open) continue;
        const std::size_t close = src.find(G.text(k.close[i], k.close_length[i]), at + open.size());
        at = close == std::string_view::npos ? size : static_cast<std::uint32_t>(close + k.close_length[i]);
        again = true;
      }
      if (!again) return at;
    }
  }
};

// Writes tree, which grammar G yielded, back to text.
template <const auto& G, class Out>
bool write(const Tree& tree, Workspace& workspace, Out& out) {
  return Writer<G>::write(tree, workspace, out);
}

}  // namespace parsetree
