//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

#pragma once

// The design, sections 2, 3 and 10: the engine reads the buffer once, forward, in the states of a
// machine, and sends events to a sink. Each state is its own routine, a template on the state's index
// reading constant tables, so every branch the configuration fixes is settled by the compiler. A
// trampoline loop runs them; only ret has a target known at run time.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>

#include "parsetree/core.h"
#include "parsetree/grammar.h"
#include "parsetree/limits.h"

namespace parsetree {

template <const auto& G, class Sink>
class Engine {
  using M = std::remove_cvref_t<decltype(G)>;
  static constexpr std::uint32_t N = M::state_count;
  static constexpr std::uint32_t stop_state = N;
  static constexpr std::uint32_t tables = detail::table_count(G);

  struct Ctx {
    std::string_view src;
    const unsigned char* in;
    std::uint32_t size;
    std::uint32_t cur;
    // The state's token, and after it the cursor; between te and cur is an until's terminator.
    std::uint32_t tb;
    std::uint32_t te;
    Sink& sink;
    std::uint32_t* returns;
    std::uint32_t depth;
    std::uint32_t depth_limit;
    Limit limit;
    std::array<std::uint64_t, G.registers> r;
    std::array<std::uint64_t, G.frame_registers> f;  // the current frame's
    std::uint64_t* frames;                           // the frames saved by calls, one per depth
    std::uint32_t rhs;                               // the last operator's minimum for its right operand
    SymbolTable* tables;                             // the grammar's symbol tables
  };
  using Routine = std::uint32_t (*)(Ctx&);

 public:
  static Result run(std::string_view input, Workspace& workspace, Sink& sink) {
    if (input.size() > 0xFFFFFFFFull) throw std::invalid_argument("parsetree: a buffer over 4 GiB");
    Ctx c{input,
          reinterpret_cast<const unsigned char*>(input.data()),
          static_cast<std::uint32_t>(input.size()),
          0,
          0,
          0,
          sink,
          workspace.returns(),
          0,
          workspace.limits().return_depth,
          Limit::no_limit,
          {},
          {},
          workspace.frames(G.frame_registers),
          0,
          tables > 0 ? workspace.symbols(tables) : nullptr};
    std::uint32_t s = 0;
    while (s < N) s = table[s](c);
    return Result{c.limit == Limit::no_limit ? Status::completed : Status::stopped_at_limit, c.limit, c.cur};
  }

 private:
  template <std::size_t... I>
  static constexpr std::array<Routine, N> make_table(std::index_sequence<I...>) {
    return {&step<static_cast<std::uint32_t>(I)>...};
  }
  static constexpr std::array<Routine, N> table = make_table(std::make_index_sequence<N>{});

  template <std::uint32_t S>
  static std::uint32_t step(Ctx& c) {
    constexpr const StateEntry& st = G.states[S];
    if constexpr (st.skip.any) skip<S>(c);
    std::uint32_t o;
    if constexpr (st.kind == StateKind::match) {
      o = walk<S>(c);
    } else if constexpr (st.kind == StateKind::until) {
      o = scan<S>(c);
    } else if constexpr (st.kind == StateKind::span) {
      o = run_span<S>(c);
    } else if constexpr (st.kind == StateKind::pattern) {
      o = run_pattern<S>(c);
    } else if constexpr (st.kind == StateKind::take) {
      o = run_take<S>(c);
    } else if constexpr (st.kind == StateKind::compare) {
      o = run_compare<S>(c);
    } else {
      o = run_infix<S>(c);
    }
    return dispatch<G.states[S].outcomes>(c, o, std::make_index_sequence<G.states[S].outcome_count>{});
  }

  template <std::uint32_t First, std::size_t... O>
  static std::uint32_t dispatch(Ctx& c, std::uint32_t o, std::index_sequence<O...>) {
    std::uint32_t next = stop_state;
    static_cast<void>(((o == O ? (next = apply<First + static_cast<std::uint32_t>(O)>(c), true) : false) || ...));
    return next;
  }

  template <std::uint32_t S>
  static void skip(Ctx& c) {
    constexpr const SkipEntry& k = G.states[S].skip;
    const std::uint32_t from = c.cur;
    for (;;) {
      while (c.cur < c.size && k.space.has(c.in[c.cur])) ++c.cur;
      bool again = false;
      for (std::uint32_t i = 0; i < k.comments && !again; ++i) {
        const std::string_view open = G.text(k.open[i], k.open_length[i]);
        if (c.src.substr(c.cur, open.size()) != open) continue;
        const std::size_t close = c.src.find(G.text(k.close[i], k.close_length[i]), c.cur + open.size());
        c.cur = close == std::string_view::npos ? c.size : static_cast<std::uint32_t>(close + k.close_length[i]);
        again = true;
      }
      if (!again) break;
    }
    if (c.cur > from) c.sink.trivia(from, c.cur);
  }

  template <std::uint32_t S>
  static std::uint32_t walk(Ctx& c) {
    constexpr const StateEntry& st = G.states[S];
    constexpr std::uint32_t no_match_o = st.outcome_count - 2;
    constexpr std::uint32_t end_o = st.outcome_count - 1;
    std::uint32_t n = st.trie;
    std::uint32_t p = c.cur;
    std::uint32_t best = none;
    std::uint32_t best_end = 0;
    unsigned char best_byte = 0;
    while (n != none && p < c.size) {
      const unsigned char b = st.fold ? detail::fold_byte(c.in[p]) : c.in[p];
      const TrieNode& node = G.trie[n];
      if (b < node.byte) {
        n = node.lo;
      } else if (b > node.byte) {
        n = node.hi;
      } else {
        ++p;
        if (node.outcome != none) {
          best = node.outcome;
          best_end = p;
          best_byte = b;
        }
        n = node.eq;
      }
    }
    c.tb = c.te = c.cur;
    if (best == none) return c.cur >= c.size ? end_o : no_match_o;
    if constexpr (!st.set.empty()) {
      if (st.set.has(best_byte) && best_end < c.size && st.set.has(c.in[best_end])) return no_match_o;
    }
    c.te = c.cur = best_end;
    return best;
  }

  template <std::uint32_t S>
  static std::uint32_t scan(Ctx& c) {
    constexpr const StateEntry& st = G.states[S];
    constexpr std::uint32_t end_o = st.outcome_count - 1;
    const std::uint32_t from = c.cur;
    std::uint32_t p = from;
    c.tb = from;
    for (;;) {
      while (p < c.size && !st.set.has(c.in[p])) ++p;
      if (p >= c.size) {
        c.te = c.cur = c.size;
        return end_o;
      }
      if constexpr (st.escape >= 0) {
        if (c.in[p] == static_cast<unsigned char>(st.escape)) {
          p = p + 2 < c.size ? p + 2 : c.size;
          continue;
        }
      }
      for (std::uint32_t k = st.keys; k < st.keys + st.key_count; ++k) {
        const std::string_view t = G.key(k);
        if (c.src.substr(p, t.size()) == t) {
          c.te = p;
          c.cur = p + static_cast<std::uint32_t>(t.size());
          return G.keys[k].outcome;
        }
      }
      ++p;
    }
  }

  template <std::uint32_t S>
  static std::uint32_t run_span(Ctx& c) {
    constexpr const StateEntry& st = G.states[S];
    std::uint32_t p = c.cur;
    while (p < c.size && st.set.has(c.in[p])) ++p;
    c.tb = c.te = c.cur;
    if (p - c.cur >= st.min) {
      c.te = c.cur = p;
      return 0;
    }
    return p >= c.size ? 2 : 1;
  }

  // The DFA's longest match. A match cut off by the end of input, with none shorter, is end, and its
  // token is the rest of the input.
  template <std::uint32_t S>
  static std::uint32_t run_pattern(Ctx& c) {
    constexpr const StateEntry& st = G.states[S];
    constexpr std::uint32_t C = st.classes;
    constexpr const std::uint16_t* classes = G.patterns.data() + st.pattern;
    constexpr const std::uint16_t* next = classes + 256;
    constexpr const std::uint16_t* accept = next + std::size_t{st.pattern_states} * C;
    std::uint32_t q = 1;
    std::uint32_t p = c.cur;
    std::uint32_t last = accept[1] != 0 ? p : none;
    while (p < c.size) {
      q = next[q * C + classes[c.in[p]]];
      if (q == 0) break;
      ++p;
      if (accept[q] != 0) last = p;
    }
    c.tb = c.te = c.cur;
    if (last != none) {
      c.te = c.cur = last;
      return 0;
    }
    if (q != 0) {
      c.te = c.cur = c.size;
      return 2;
    }
    return 1;
  }

  template <std::uint32_t S>
  static std::uint32_t run_take(Ctx& c) {
    constexpr const StateEntry& st = G.states[S];
    std::uint64_t n = st.count;
    if constexpr (st.count_reg != none) n = slot<st.count_reg>(c);
    c.tb = c.cur;
    if (n <= c.size - c.cur) {
      c.te = c.cur = c.cur + static_cast<std::uint32_t>(n);
      return 0;
    }
    c.te = c.cur = c.size;
    return 1;
  }

  // less, equal or greater: the register against the constant or the other register. Its text is empty.
  template <std::uint32_t S>
  static std::uint32_t run_compare(Ctx& c) {
    constexpr const StateEntry& st = G.states[S];
    std::uint64_t with = st.count;
    if constexpr (st.count_reg != none) with = slot<st.count_reg>(c);
    const std::uint64_t v = slot<st.compare_reg>(c);
    c.tb = c.te = c.cur;
    return v < with ? 0 : v == with ? 1 : 2;
  }

  // taken: the longest operator, if its precedence is at least the minimum; else no_match, nothing consumed.
  template <std::uint32_t S>
  static std::uint32_t run_infix(Ctx& c) {
    constexpr const StateEntry& st = G.states[S];
    std::uint32_t n = st.trie;
    std::uint32_t p = c.cur;
    std::uint32_t best = none;
    std::uint32_t best_end = 0;
    while (n != none && p < c.size) {
      const unsigned char b = c.in[p];
      const TrieNode& node = G.trie[n];
      if (b < node.byte) {
        n = node.lo;
      } else if (b > node.byte) {
        n = node.hi;
      } else {
        ++p;
        if (node.outcome != none) {
          best = node.outcome;
          best_end = p;
        }
        n = node.eq;
      }
    }
    c.tb = c.te = c.cur;
    if (best == none) return 1;
    if constexpr (!st.set.empty()) {
      if (st.set.has(c.in[best_end - 1]) && best_end < c.size && st.set.has(c.in[best_end])) return 1;
    }
    const Key& k = G.keys[st.keys + best];
    if (k.prec < slot<st.compare_reg>(c)) return 1;
    c.rhs = k.rhs;
    c.te = c.cur = best_end;
    return 0;
  }

  static bool full(Ctx& c) {
    if constexpr (requires(Sink& s) { s.full(); }) {
      if (c.sink.full()) {
        c.limit = Limit::nodes;
        return true;
      }
    }
    return false;
  }

  // A symbol table with no room stops the parse.
  static bool declared(Ctx& c, bool room) {
    if (!room) c.limit = Limit::symbols;
    return room;
  }

  // The token's literal and the terminator's, in source order: after the opens and leaves, before the
  // first close.
  template <std::uint32_t T>
  static void flush(Ctx& c, bool& flushed) {
    if (flushed) return;
    flushed = true;
    if constexpr (!G.transitions[T].leaf) {
      if (c.tb < c.te) c.sink.literal(c.tb, c.te);
    }
    if (c.te < c.cur) c.sink.literal(c.te, c.cur);
  }

  template <std::uint32_t T, std::uint32_t A>
  static bool act(Ctx& c, bool& flushed) {
    constexpr const Action& a = G.actions[A];
    constexpr auto kind = static_cast<std::uint16_t>(a.arg);
    if constexpr (a.kind == ActionKind::open) {
      c.sink.open(kind, c.tb);
      return !full(c);
    } else if constexpr (a.kind == ActionKind::close) {
      flush<T>(c, flushed);
      c.sink.close(c.cur);
    } else if constexpr (a.kind == ActionKind::leaf) {
      c.sink.leaf(kind, c.tb, c.te);
      return !full(c);
    } else if constexpr (a.kind == ActionKind::wrap) {
      static_assert(requires(Sink& k) { k.wrap(kind, std::uint32_t{}); }, "this grammar wraps, so its sink needs wrap(kind, count)");
      flush<T>(c, flushed);
      if constexpr ((a.value & detail::count_in_register) != 0) {
        const std::uint64_t count = slot<static_cast<std::uint32_t>(a.value & 0x1FFu)>(c);
        c.sink.wrap(kind, count > 0xFFFFFFFFu ? 0xFFFFFFFFu : static_cast<std::uint32_t>(count));
      } else {
        c.sink.wrap(kind, static_cast<std::uint32_t>(a.value));
      }
      return !full(c);
    } else if constexpr (a.kind == ActionKind::set) {
      slot<a.arg>(c) = a.value;
    } else if constexpr (a.kind == ActionKind::add) {
      slot<a.arg>(c) += a.value;
    } else if constexpr (a.kind == ActionKind::precedence) {
      slot<a.arg>(c) = c.rhs;
    } else if constexpr (a.kind == ActionKind::capture) {
      slot<a.arg>(c) = detail::decimal(c.in + c.tb, c.te - c.tb);
    } else if constexpr (a.kind == ActionKind::length) {
      slot<a.arg>(c) = c.te - c.tb;
    } else if constexpr (a.kind == ActionKind::declare) {
      return declared(c, c.tables[a.arg].declare(c.src.substr(c.tb, c.te - c.tb), a.value));
    } else if constexpr (a.kind == ActionKind::declare_from) {
      return declared(c, c.tables[a.arg].declare(c.src.substr(c.tb, c.te - c.tb), slot<static_cast<std::uint32_t>(a.value)>(c)));
    } else if constexpr (a.kind == ActionKind::lookup) {
      slot<static_cast<std::uint32_t>(a.value)>(c) = c.tables[a.arg].lookup(c.src.substr(c.tb, c.te - c.tb));
    } else if constexpr (a.kind == ActionKind::scope_push) {
      return declared(c, c.tables[a.arg].push());
    } else {
      c.tables[a.arg].pop();
    }
    return true;
  }

  template <std::uint32_t T, std::size_t... I>
  static bool actions(Ctx& c, bool& flushed, std::index_sequence<I...>) {
    return (act<T, G.transitions[T].actions + static_cast<std::uint32_t>(I)>(c, flushed) && ...);
  }

  template <std::uint32_t R>
  static std::uint64_t& slot(Ctx& c) {
    if constexpr ((R & detail::frame_bit) != 0) {
      return c.f[R & 0xFFu];
    } else {
      return c.r[R];
    }
  }

  template <std::uint32_t T>
  static std::uint32_t apply(Ctx& c) {
    constexpr const Transition& t = G.transitions[T];
    constexpr std::uint32_t F = G.frame_registers;
    // A call saves the frame before its actions run, so that they set the frame of the state called.
    if constexpr (t.move == MoveKind::call && F > 0) {
      if (c.depth < c.depth_limit) std::copy_n(c.f.data(), F, c.frames + std::size_t{c.depth} * F);
    }
    bool flushed = false;
    if (!actions<T>(c, flushed, std::make_index_sequence<G.transitions[T].action_count>{})) return stop_state;
    flush<T>(c, flushed);
    if constexpr (t.move == MoveKind::go) {
      return t.target;
    } else if constexpr (t.move == MoveKind::call) {
      if (c.depth == c.depth_limit) {
        c.limit = Limit::return_depth;
        return stop_state;
      }
      c.returns[c.depth++] = t.resume;
      return t.target;
    } else if constexpr (t.move == MoveKind::ret) {
      if (c.depth == 0) return stop_state;
      --c.depth;
      if constexpr (F > 0) std::copy_n(c.frames + std::size_t{c.depth} * F, F, c.f.data());
      return c.returns[c.depth];
    } else {
      return stop_state;
    }
  }
};

// Parses input with grammar G, sending events to sink. Bad input never throws; a buffer over 4 GiB does.
template <const auto& G, class Sink>
Result parse(std::string_view input, Workspace& workspace, Sink& sink) {
  return Engine<G, Sink>::run(input, workspace, sink);
}

}  // namespace parsetree
