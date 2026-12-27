#include <algorithm>
#include <map>
#include <set>
#include <vector>

#include "catch.hpp"
#include "Graph.h"
#include "DegreePermutationStrategy.h"
#include "FillInPermutationStrategy.h"
#include "DegreeFillInPermutationStrategy.h"
#include "MCSPermutationStrategy.h"
#include "graph_builders.h"

// Checks the elimination orders against a direct implementation of their
// definitions, which recomputes everything at each step.

typedef std::map<unsigned long, std::set<unsigned long>> Adjacency;
typedef std::vector<unsigned long> Order;

static Adjacency adjacency(const Graph& g) {
  Adjacency adj;
  for (auto v : g.get_nodes())
    adj[v] = {g.get_neighbours(v).begin(), g.get_neighbours(v).end()};
  return adj;
}

static unsigned long missing_edges(const Adjacency& adj, unsigned long v) {
  unsigned long missing = 0;
  for (auto a : adj.at(v))
    for (auto b : adj.at(v))
      if (a < b && !adj.at(a).count(b)) missing++;
  return missing;
}

// Eliminates the node with the smallest cost, then the smallest id.
template <class Cost>
static Order expected_order(const Graph& g, Cost cost) {
  Adjacency adj = adjacency(g);
  Order order;
  while (!adj.empty()) {
    unsigned long best = adj.begin()->first;
    for (const auto& entry : adj)
      if (cost(adj, entry.first) < cost(adj, best)) best = entry.first;
    order.push_back(best);
    std::set<unsigned long> neigh = adj[best];
    adj.erase(best);
    for (auto a : neigh) {
      adj[a].erase(best);
      for (auto b : neigh) if (a != b) adj[a].insert(b);
    }
  }
  return order;
}

static Order expected_mcs(const Graph& g) {
  Adjacency adj = adjacency(g);
  std::set<unsigned long> visited;
  Order order;
  while (visited.size() < adj.size()) {
    bool found = false;
    unsigned long best = 0, best_count = 0;
    for (const auto& entry : adj) {
      if (visited.count(entry.first)) continue;
      unsigned long count = 0;
      for (auto n : entry.second) count += visited.count(n);
      if (!found || count > best_count) {
        found = true;
        best = entry.first;
        best_count = count;
      }
    }
    visited.insert(best);
    order.push_back(best);
  }
  std::reverse(order.begin(), order.end());
  return order;
}

template <class Strategy>
static Order actual_order(Graph g) {
  Strategy s;
  s.init_permutation(g);
  Order order;
  while (g.number_nodes() > 0) {
    unsigned long node = s.get_next();
    order.push_back(node);
    auto neigh = g.remove_node(node);
    g.fill(neigh);
    s.recompute(neigh, g);
  }
  return order;
}

static std::vector<Graph> sample_graphs() {
  std::vector<Graph> graphs = {clique(5), path(6), cycle(7), grid(4, 5),
                               sample_two_triangles(), cycle_and_path()};
  // Pseudo-random graphs, with a small generator to be the same everywhere.
  unsigned long state = 7;
  auto next = [&]() { return state = (state * 1103515245 + 12345) % 2147483648; };
  for (unsigned long n = 6; n <= 20; n += 2) {
    Graph g = path(n);
    for (unsigned long e = 0; e < 2 * n; e++) {
      unsigned long a = (next() >> 8) % n, b = (next() >> 8) % n;
      if (a != b) g.add_edge(a, b);
    }
    graphs.push_back(g);
  }
  return graphs;
}

TEST_CASE("elimination orders follow the definition of each strategy") {
  auto degree = [](const Adjacency& adj, unsigned long v) { return adj.at(v).size(); };
  auto both = [&](const Adjacency& adj, unsigned long v) {
    return degree(adj, v) + missing_edges(adj, v);
  };
  for (const Graph& g : sample_graphs()) {
    REQUIRE(actual_order<DegreePermutationStrategy>(g) == expected_order(g, degree));
    REQUIRE(actual_order<FillInPermutationStrategy>(g) == expected_order(g, missing_edges));
    REQUIRE(actual_order<DegreeFillInPermutationStrategy>(g) == expected_order(g, both));
    REQUIRE(actual_order<MCSPermutationStrategy>(g) == expected_mcs(g));
  }
}

TEST_CASE("maximum cardinality search adds no edge to a chordal graph") {
  // Each node is joined to a clique of earlier ones, with ids going down, so
  // that following the ids would not work.
  Graph g;
  for (unsigned long i = 1; i < 30; i++)
    for (unsigned long j = 1; j <= std::min(i, 3ul); j++)
      g.add_edge(100 - (i * 37) % 30, 100 - ((i - j) * 37) % 30);
  MCSPermutationStrategy s;
  s.init_permutation(g);
  while (g.number_nodes() > 0) {
    auto neigh = g.remove_node(s.get_next());
    unsigned long before = g.number_edges();
    g.fill(neigh);
    REQUIRE(g.number_edges() == before);
  }
}
