#include <algorithm>
#include <iostream>
#include <memory>
#include <vector>

#include "catch.hpp"
#include "Graph.h"
#include "DegreePermutationStrategy.h"
#include "LowerBound.h"
#include "LowerBoundMMD.h"
#include "Delta2D.h"
#include "LBN.h"
#include "LBNPlus.h"
#include "TreeDecomposition.h"
#include "graph_builders.h"

// Delta2D and the meta-heuristics (LBN / LBN+) used to be excluded here:
// Delta2D queried get_neighbours() for an already-removed node (assertion in
// a debug build, SIGSEGV under NDEBUG, because the strategy queue and
// graph_temp had desynced across estimateForNode() calls), and LBN/LBN+ drove
// the buggy CE contraction (contracted on every neighbour-selection loop
// iteration instead of once after it) and the isolated-node get_neighbours UB.
// All four fixes are now in place (PermutationStrategy::clear(), the
// get_neighbours empty-set fallback, the genuine MCS recompute() override,
// and CE::con_edge() contracting once after its loop), so these paths are
// exercised below.

static unsigned long upper_tw(Graph g) {
  DegreePermutationStrategy s;
  TreeDecomposition dec(g, s);
  return dec.decompose();
}

TEST_CASE("lower bounds never exceed the greedy upper bound") {
  std::vector<Graph> graphs{clique(5), cycle(6), grid(3, 3),
                            sample_two_triangles()};
  for (auto& base : graphs) {
    unsigned long up = upper_tw(base);
    {
      Graph g = base;
      DegreePermutationStrategy s;
      LowerBoundMMD lb(g, s);
      unsigned long lo = lb.estimate();
      REQUIRE(lo >= 1);
      REQUIRE(lo <= up);
    }
    {
      Graph g = base;
      DegreePermutationStrategy s;
      LowerBoundMMDPlus lb(g, s);
      REQUIRE(lb.estimate() <= up);
    }
  }
}

TEST_CASE("MMD lower bound equals n-1 for a clique") {
  Graph g = clique(5);
  DegreePermutationStrategy s;
  LowerBoundMMD lb(g, s);
  REQUIRE(lb.estimate() == 4);
}

// --- Delta2D (bug 2: strategy-queue / graph_temp desync, SIGSEGV under
// NDEBUG) -------------------------------------------------------------

TEST_CASE("Delta2D lower bound is between 1 and the greedy upper bound") {
  std::vector<Graph> graphs{clique(5), cycle(6), grid(3, 3),
                            sample_two_triangles()};
  for (auto& base : graphs) {
    unsigned long up = upper_tw(base);
    Graph g = base;
    DegreePermutationStrategy s;
    Delta2D lb(g, s);
    unsigned long lo = lb.estimate();
    REQUIRE(lo >= 1);
    REQUIRE(lo <= up);
  }
}

TEST_CASE("Delta2D lower bound equals the greedy upper bound on a clique") {
  // A discriminating case: on clique(5) Delta2D's bound is tight (4), equal
  // to the greedy min-degree upper bound, rather than a loose lower value.
  Graph g = clique(5);
  DegreePermutationStrategy s;
  Delta2D lb(g, s);
  REQUIRE(lb.estimate() == 4);
}

// --- LBN / LBN+ meta lower bounds ---------------------------------------
//
// LBN/LBN+ hold their own Graph& alongside the wrapped LowerBound, both bound
// to the same Graph object here -- mirroring src/main.cpp's
// `new LBN(graph, *bounds[lb])`. LowerBound::graph is now a rebindable pointer,
// so setGraph() repoints the base bound at the throwaway copy a meta-heuristic
// hands it; a destructive base (LowerBoundMMD/LowerBoundMMDPlus) destroys that
// copy rather than the meta's shared graph, and the neighbour-improvement loop
// (and LBN+'s CE contraction) run on real edges. Previously setGraph()
// copy-assigned into the shared graph, emptying it and making the MMD/MMD+
// based meta bounds silent no-ops (fixed; see the improvement test below).

TEST_CASE("LBN meta lower bound (Delta2D base) is between 1 and the upper bound") {
  std::vector<Graph> graphs{clique(5), cycle(6), grid(3, 3),
                            sample_two_triangles()};
  for (auto& base : graphs) {
    unsigned long up = upper_tw(base);
    Graph g = base;
    DegreePermutationStrategy s;
    Delta2D base_lb(g, s);
    LBN lbn(g, base_lb);
    unsigned long lo = lbn.estimate();
    REQUIRE(lo >= 1);
    REQUIRE(lo <= up);
  }
}

TEST_CASE("LBN+ meta lower bound (Delta2D base) is between 1 and the upper bound") {
  std::vector<Graph> graphs{clique(5), cycle(6), grid(3, 3),
                            sample_two_triangles()};
  for (auto& base : graphs) {
    unsigned long up = upper_tw(base);
    Graph g = base;
    DegreePermutationStrategy s;
    Delta2D base_lb(g, s);
    LBNPlus lbnp(g, base_lb);
    unsigned long lo = lbnp.estimate();
    REQUIRE(lo >= 1);
    REQUIRE(lo <= up);
  }
}

TEST_CASE("LBN meta lower bound (MMD base) is between 1 and the upper bound") {
  // With the setGraph() fix the destructive MMD base no longer empties the
  // meta's shared graph, so this drives LBN's improvement loop on real edges.
  std::vector<Graph> graphs{clique(5), cycle(6), grid(3, 3),
                            sample_two_triangles()};
  for (auto& base : graphs) {
    unsigned long up = upper_tw(base);
    Graph g = base;
    DegreePermutationStrategy s;
    LowerBoundMMD base_lb(g, s);
    LBN lbn(g, base_lb);
    unsigned long lo = lbn.estimate();
    REQUIRE(lo >= 1);
    REQUIRE(lo <= up);
  }
}

// Regression anchor for the setGraph() no-op fix: with a *destructive* MMD
// base, LBN+ must be able to strictly improve on the base bound rather than
// silently returning it. On the 4x4 grid (treewidth 4) the plain MMD bound is
// 2; the fixed LBN+ neighbour-improvement + contraction reaches the exact
// treewidth 4. Before the fix this returned the base value (2), unchanged.
TEST_CASE("LBN+ meta lower bound (MMD base) improves over the base bound") {
  Graph grid44 = grid(4, 4);
  unsigned long up = upper_tw(grid44);

  unsigned long base_val;
  {
    Graph g = grid44;
    DegreePermutationStrategy s;
    LowerBoundMMD base_lb(g, s);
    base_val = base_lb.estimate();
  }

  Graph g = grid44;
  DegreePermutationStrategy s;
  LowerBoundMMD base_lb(g, s);
  LBNPlus lbnp(g, base_lb);
  unsigned long meta_val = lbnp.estimate();

  REQUIRE(meta_val > base_val);   // fix active: not a silent no-op
  REQUIRE(meta_val <= up);        // still a valid lower bound
}

// LBN+ with the destructive MMD+ base must also stay valid (<= upper) on the
// standard graphs now that it runs on real edges.
TEST_CASE("LBN+ meta lower bound (MMD+ base) is between 1 and the upper bound") {
  std::vector<Graph> graphs{clique(5), cycle(6), grid(3, 3), grid(4, 4),
                            sample_two_triangles()};
  for (auto& base : graphs) {
    unsigned long up = upper_tw(base);
    Graph g = base;
    DegreePermutationStrategy s;
    LowerBoundMMDPlus base_lb(g, s);
    LBNPlus lbnp(g, base_lb);
    unsigned long lo = lbnp.estimate();
    REQUIRE(lo >= 1);
    REQUIRE(lo <= up);
  }
}

// --- Comparison with the exact treewidth ----------------------------------
//
// Delta2D used to keep the initial degrees while removing nodes, and LBN/LBN+
// the edges added for smaller bounds: they could exceed the treewidth. The
// greedy upper bound is not always enough to see it.

static unsigned long popcount(unsigned long set) {
  unsigned long count = 0;
  for (; set != 0; set &= set - 1) count++;
  return count;
}

// Dynamic programming over the sets of nodes eliminated first; the nodes are
// numbered from 0, and there are only a few of them.
static unsigned long exact_tw(const Graph& g) {
  const unsigned long n = g.number_nodes();
  std::vector<unsigned long> adj(n, 0), best(1ul << n, 0);
  for (auto u : g.get_nodes())
    for (auto v : g.get_neighbours(u)) adj[u] |= 1ul << v;
  for (unsigned long set = 1; set < best.size(); set++) {
    best[set] = n;
    for (unsigned long v = 0; v < n; v++) {
      if (!(set >> v & 1)) continue;
      // the neighbours of v once the others in the set are eliminated
      unsigned long before = set & ~(1ul << v), reached = 1ul << v, last = 0;
      while (reached != last) {
        last = reached;
        for (unsigned long u = 0; u < n; u++)
          if ((reached >> u & 1) && (u == v || (before >> u & 1))) reached |= adj[u];
      }
      best[set] = std::min(best[set], std::max(best[before], popcount(reached & ~set)));
    }
  }
  return best.back();
}

static std::vector<unsigned long> all_lower_bounds(const Graph& graph) {
  std::vector<unsigned long> bounds;
  for (int base = 0; base < 3; base++)
    for (int meta = 0; meta < 3; meta++) {
      Graph g = graph;
      DegreePermutationStrategy s;
      std::unique_ptr<LowerBound> lb;
      if (base == 0) lb.reset(new LowerBoundMMD(g, s));
      else if (base == 1) lb.reset(new LowerBoundMMDPlus(g, s));
      else lb.reset(new Delta2D(g, s));
      if (meta == 0) bounds.push_back(lb->estimate());
      else if (meta == 1) bounds.push_back(LBN(g, *lb).estimate());
      else bounds.push_back(LBNPlus(g, *lb).estimate());
    }
  return bounds;
}

TEST_CASE("Delta2D bound of a tree is 1") {
  Graph g;
  g.add_edge(0, 2); g.add_edge(4, 2); g.add_edge(3, 0);
  g.add_edge(5, 0); g.add_edge(1, 3); g.add_edge(6, 5);
  DegreePermutationStrategy s;
  Delta2D lb(g, s);
  REQUIRE(lb.estimate() == 1);
}

TEST_CASE("lower bounds never exceed the exact treewidth") {
  REQUIRE(exact_tw(clique(5)) == 4);
  REQUIRE(exact_tw(cycle(6)) == 2);
  REQUIRE(exact_tw(grid(3, 3)) == 3);
  std::vector<Graph> graphs;
  Graph lbn_case;  // LBN on MMD used to give 4, and the treewidth is 3
  for (auto e : std::vector<std::pair<int, int>>{{3, 6}, {7, 6}, {5, 7}, {0, 7}, {4, 5},
           {1, 4}, {2, 5}, {1, 5}, {2, 4}, {3, 4}, {6, 1}, {1, 0}, {2, 6}})
    lbn_case.add_edge(e.first, e.second);
  graphs.push_back(lbn_case);
  unsigned long state = 5;
  auto next = [&](unsigned long n) {
    state = (state * 1103515245 + 12345) % 2147483648;
    return (state >> 8) % n;
  };
  for (int i = 0; i < 200; i++) {
    unsigned long n = 6 + next(5);
    Graph g;
    for (unsigned long v = 1; v < n; v++) g.add_edge(v, next(v));
    for (unsigned long e = next(2 * n); e > 0; e--) g.add_edge(next(n), next(n));
    graphs.push_back(g);
  }
  for (const Graph& g : graphs) {
    unsigned long tw = exact_tw(g);
    std::vector<unsigned long> bounds = all_lower_bounds(g);
    CAPTURE(tw, bounds);
    REQUIRE(*std::max_element(bounds.begin(), bounds.end()) <= tw);
  }
}
