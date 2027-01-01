//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

#pragma once

// The design, section 5. A regular pattern is built from combinators (a byte set, a literal, a sequence,
// an alternative, an optional part, a repeat) and compiled at compile time to a DFA over byte classes. It
// has no back-references and no look-around, so the engine runs it forward once and never backtracks.
//
// The DFA is the position automaton: each byte set of the pattern is a position, and a DFA state is a set
// of positions, the ones the bytes so far may have ended in. State 0 is dead and state 1 the start.

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "parsetree/core.h"

namespace parsetree {

void configuration_error(const char* reason);

enum class PatternOp : std::uint8_t { bytes, sequence, either, optional, zero_or_more, one_or_more };

struct PatternNode {
  PatternOp op = PatternOp::bytes;
  std::uint32_t a = 0;
  std::uint32_t b = 0;
  ByteSet set{};
};

// A pattern of N nodes, each after the nodes it is made of: the last is the whole.
template <std::size_t N>
struct Regular {
  std::array<PatternNode, N> nodes{};
};

namespace detail {

constexpr Regular<1> as_pattern(const ByteSet& set) {
  Regular<1> r;
  r.nodes[0] = PatternNode{PatternOp::bytes, 0, 0, set};
  return r;
}

template <std::size_t L>
constexpr Regular<2 * L - 3> as_pattern(const char (&text)[L]) {
  static_assert(L > 1, "an empty literal in a pattern");
  Regular<2 * L - 3> r;
  r.nodes[0] = PatternNode{PatternOp::bytes, 0, 0, ByteSet{}.add(static_cast<unsigned char>(text[0]))};
  std::uint32_t whole = 0;
  for (std::uint32_t i = 1, k = 1; i + 1 < L; ++i, k += 2) {
    r.nodes[k] = PatternNode{PatternOp::bytes, 0, 0, ByteSet{}.add(static_cast<unsigned char>(text[i]))};
    r.nodes[k + 1] = PatternNode{PatternOp::sequence, whole, k, {}};
    whole = k + 1;
  }
  return r;
}

template <std::size_t N>
constexpr const Regular<N>& as_pattern(const Regular<N>& r) {
  return r;
}

template <std::size_t A, std::size_t B>
constexpr Regular<A + B + 1> join(PatternOp op, const Regular<A>& a, const Regular<B>& b) {
  Regular<A + B + 1> r;
  for (std::size_t i = 0; i < A; ++i) r.nodes[i] = a.nodes[i];
  for (std::size_t i = 0; i < B; ++i) {
    PatternNode n = b.nodes[i];
    n.a += static_cast<std::uint32_t>(A);
    n.b += static_cast<std::uint32_t>(A);
    r.nodes[A + i] = n;
  }
  r.nodes[A + B] = PatternNode{op, static_cast<std::uint32_t>(A - 1), static_cast<std::uint32_t>(A + B - 1), {}};
  return r;
}

template <std::size_t A>
constexpr Regular<A + 1> wrap(PatternOp op, const Regular<A>& a) {
  Regular<A + 1> r;
  for (std::size_t i = 0; i < A; ++i) r.nodes[i] = a.nodes[i];
  r.nodes[A] = PatternNode{op, static_cast<std::uint32_t>(A - 1), 0, {}};
  return r;
}

}  // namespace detail

// The combinators. Each takes patterns, byte sets or string literals.
template <std::size_t L>
constexpr auto literal(const char (&text)[L]) {
  return detail::as_pattern(text);
}
template <class P>
constexpr auto sequence(const P& p) {
  return Regular(detail::as_pattern(p));
}
template <class P, class Q, class... R>
constexpr auto sequence(const P& p, const Q& q, const R&... rest) {
  return sequence(detail::join(PatternOp::sequence, detail::as_pattern(p), detail::as_pattern(q)), rest...);
}
template <class P>
constexpr auto either(const P& p) {
  return Regular(detail::as_pattern(p));
}
template <class P, class Q, class... R>
constexpr auto either(const P& p, const Q& q, const R&... rest) {
  return either(detail::join(PatternOp::either, detail::as_pattern(p), detail::as_pattern(q)), rest...);
}
template <class P>
constexpr auto optional(const P& p) {
  return detail::wrap(PatternOp::optional, detail::as_pattern(p));
}
template <class P>
constexpr auto zero_or_more(const P& p) {
  return detail::wrap(PatternOp::zero_or_more, detail::as_pattern(p));
}
template <class P>
constexpr auto one_or_more(const P& p) {
  return detail::wrap(PatternOp::one_or_more, detail::as_pattern(p));
}

namespace detail {

// How big a pattern's DFA is: its states, the dead and the start among them, and its byte classes.
struct DfaSize {
  std::uint32_t states = 0;
  std::uint32_t classes = 0;
};

// A compiled pattern. next[q * C + byte_class[b]] is the state after byte b in state q.
template <std::size_t Q, std::size_t C>
struct Dfa {
  std::array<std::uint16_t, 256> byte_class{};
  std::array<std::uint16_t, Q * C> next{};
  std::array<bool, Q> accept{};
};

// The construction, into vectors that live only while the compiler evaluates it.
struct DfaBuild {
  std::array<std::uint16_t, 256> byte_class{};
  std::uint32_t classes = 0;
  std::vector<std::uint32_t> next;
  std::vector<bool> accept;
};

template <std::size_t N>
constexpr DfaBuild build_dfa(const Regular<N>& r) {
  constexpr std::size_t W = (N + 63) / 64;
  using Bits = std::array<std::uint64_t, W>;
  auto has = [](const Bits& s, std::uint32_t i) { return ((s[i >> 6] >> (i & 63u)) & 1u) != 0; };
  auto add = [](Bits& s, std::uint32_t i) { s[i >> 6] |= std::uint64_t{1} << (i & 63u); };
  auto unite = [](Bits& s, const Bits& t) {
    for (std::size_t w = 0; w < W; ++w) s[w] |= t[w];
  };
  auto any = [](const Bits& s) {
    for (const std::uint64_t w : s) {
      if (w != 0) return true;
    }
    return false;
  };

  // Each node's facts, children first: whether it matches nothing, the positions it may begin and end
  // with; and for each position, the positions that may follow it.
  std::array<bool, N> nullable{};
  std::array<Bits, N> first{};
  std::array<Bits, N> last{};
  std::array<Bits, N> follow{};
  auto follow_all = [&](const Bits& from, const Bits& to) {
    for (std::uint32_t p = 0; p < N; ++p) {
      if (has(from, p)) unite(follow[p], to);
    }
  };
  for (std::uint32_t i = 0; i < N; ++i) {
    const PatternNode& n = r.nodes[i];
    switch (n.op) {
      case PatternOp::bytes:
        if (n.set.empty()) configuration_error("a pattern with an empty byte set");
        add(first[i], i);
        add(last[i], i);
        break;
      case PatternOp::sequence:
        nullable[i] = nullable[n.a] && nullable[n.b];
        first[i] = first[n.a];
        if (nullable[n.a]) unite(first[i], first[n.b]);
        last[i] = last[n.b];
        if (nullable[n.b]) unite(last[i], last[n.a]);
        follow_all(last[n.a], first[n.b]);
        break;
      case PatternOp::either:
        nullable[i] = nullable[n.a] || nullable[n.b];
        first[i] = first[n.a];
        unite(first[i], first[n.b]);
        last[i] = last[n.a];
        unite(last[i], last[n.b]);
        break;
      case PatternOp::optional:
      case PatternOp::zero_or_more:
      case PatternOp::one_or_more:
        nullable[i] = n.op != PatternOp::one_or_more || nullable[n.a];
        first[i] = first[n.a];
        last[i] = last[n.a];
        if (n.op != PatternOp::optional) follow_all(last[n.a], first[n.a]);
        break;
    }
  }
  const std::uint32_t root = N - 1;

  // Bytes that are in the same positions' sets are one class.
  DfaBuild d;
  std::array<Bits, 256> in{};
  for (std::uint32_t b = 0; b < 256; ++b) {
    for (std::uint32_t p = 0; p < N; ++p) {
      if (r.nodes[p].op == PatternOp::bytes && r.nodes[p].set.has(static_cast<unsigned char>(b))) add(in[b], p);
    }
  }
  std::array<std::uint32_t, 256> sample{};
  for (std::uint32_t b = 0; b < 256; ++b) {
    std::uint32_t c = 0;
    while (c < d.classes && in[sample[c]] != in[b]) ++c;
    if (c == d.classes) sample[d.classes++] = b;
    d.byte_class[b] = static_cast<std::uint16_t>(c);
  }

  // The subset construction, from the start.
  std::vector<Bits> states(2);
  std::vector<bool> start_of(2);
  start_of[1] = true;
  d.accept = {false, nullable[root]};
  d.next.assign(2 * d.classes, 0);
  for (std::uint32_t q = 1; q < states.size(); ++q) {
    for (std::uint32_t c = 0; c < d.classes; ++c) {
      const Bits& on = in[sample[c]];
      Bits to{};
      if (start_of[q]) {
        to = first[root];
      } else {
        for (std::uint32_t p = 0; p < N; ++p) {
          if (has(states[q], p)) unite(to, follow[p]);
        }
      }
      for (std::size_t w = 0; w < W; ++w) to[w] &= on[w];
      if (!any(to)) continue;
      std::uint32_t t = 2;
      while (t < states.size() && states[t] != to) ++t;
      if (t == states.size()) {
        if (t == 0xFFFFu) configuration_error("a pattern whose DFA has more than 65534 states");
        states.push_back(to);
        start_of.push_back(false);
        bool accepting = false;
        for (std::size_t w = 0; w < W; ++w) accepting = accepting || (to[w] & last[root][w]) != 0;
        d.accept.push_back(accepting);
        d.next.resize(d.next.size() + d.classes, 0);
      }
      d.next[q * d.classes + c] = t;
    }
  }
  return d;
}

template <std::size_t N>
constexpr DfaSize dfa_size(const Regular<N>& r) {
  const DfaBuild d = build_dfa(r);
  return DfaSize{static_cast<std::uint32_t>(d.accept.size()), d.classes};
}

template <std::size_t Q, std::size_t C, std::size_t N>
constexpr Dfa<Q, C> dfa(const Regular<N>& r) {
  const DfaBuild d = build_dfa(r);
  Dfa<Q, C> out;
  out.byte_class = d.byte_class;
  for (std::size_t i = 0; i < Q * C; ++i) out.next[i] = static_cast<std::uint16_t>(d.next[i]);
  for (std::size_t q = 0; q < Q; ++q) out.accept[q] = d.accept[q];
  return out;
}

}  // namespace detail

}  // namespace parsetree
