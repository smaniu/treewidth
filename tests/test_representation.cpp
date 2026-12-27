#include <algorithm>
#include <map>
#include <set>
#include <sstream>
#include <vector>

#include "catch.hpp"
#include "BitMatrix.h"
#include "Graph.h"
#include "NodeQueue.h"
#include "DegreePermutationStrategy.h"
#include "FillInPermutationStrategy.h"
#include "TreeDecomposition.h"
#include "graph_builders.h"
#include "decomposition_check.h"

// Checks the graph, whose neighbours are stored in arrays and then in a matrix,
// against sets of neighbours. The graphs are large enough to go through both.

typedef std::map<unsigned long, std::set<unsigned long>> Adjacency;
typedef std::vector<std::pair<unsigned long, unsigned long>> Edges;

struct Random {
  unsigned long state;
  unsigned long operator()(unsigned long n) {
    state = (state * 1103515245 + 12345) % 2147483648;
    return (state >> 8) % n;
  }
};

// Ids are spread out and not in order; edges can be repeated.
static Edges random_edges(unsigned long nodes, unsigned long edges, Random& next) {
  Edges result;
  for (unsigned long e = 0; e < edges; e++)
    result.push_back({(next(nodes) * 7919) % 1000003, (next(nodes) * 7919) % 1000003});
  return result;
}

static Adjacency model_of(const Edges& edges) {
  Adjacency adj;
  for (const auto& e : edges)
    if (e.first != e.second) {
      adj[e.first].insert(e.second);
      adj[e.second].insert(e.first);
    }
  return adj;
}

static void model_remove(Adjacency& adj, unsigned long v) {
  for (auto n : adj[v]) adj[n].erase(v);
  adj.erase(v);
}

static void model_eliminate(Adjacency& adj, unsigned long v) {
  std::set<unsigned long> neigh = adj[v];
  model_remove(adj, v);
  for (auto a : neigh)
    for (auto b : neigh)
      if (a != b) adj[a].insert(b);
}

static unsigned long model_fill_in(const Adjacency& adj, unsigned long v) {
  unsigned long missing = 0;
  for (auto a : adj.at(v))
    for (auto b : adj.at(v))
      if (a < b && !adj.at(a).count(b)) missing++;
  return missing;
}

static bool same(const Graph& g, const Adjacency& adj) {
  unsigned long degrees = 0;
  std::set<unsigned long> nodes;
  for (const auto& entry : adj) {
    nodes.insert(entry.first);
    degrees += entry.second.size();
    auto neigh = g.get_neighbours(entry.first);
    if (neigh.size() != entry.second.size()) return false;
    if (std::set<unsigned long>(neigh.begin(), neigh.end()) != entry.second) return false;
  }
  return g.number_nodes() == nodes.size() && 2 * g.number_edges() == degrees &&
         std::set<unsigned long>(g.get_nodes().begin(), g.get_nodes().end()) == nodes;
}

static unsigned long smallest_degree(const Adjacency& adj) {
  auto best = adj.begin();
  for (auto it = adj.begin(); it != adj.end(); ++it)
    if (it->second.size() < best->second.size()) best = it;
  return best->first;
}

TEST_CASE("edges added together or one by one give the same graph") {
  Random next{3};
  Edges edges = random_edges(300, 900, next);
  edges.push_back({5, 5});
  Graph one_by_one, together;
  for (const auto& e : edges) one_by_one.add_edge(e.first, e.second);
  together.add_edges(edges);
  REQUIRE(same(one_by_one, model_of(edges)));
  REQUIRE(same(together, model_of(edges)));
  // more edges, on a graph which is not empty and has removed nodes
  Adjacency adj = model_of(edges);
  for (int i = 0; i < 50; i++) {
    unsigned long node = adj.begin()->first;
    together.remove_node(node);
    model_remove(adj, node);
  }
  Edges more = random_edges(300, 300, next);
  for (const auto& e : more)
    if (e.first != e.second) {
      adj[e.first].insert(e.second);
      adj[e.second].insert(e.first);
    }
  together.add_edges(more);
  REQUIRE(same(together, adj));
}

TEST_CASE("eliminations are the same as on sets of neighbours") {
  for (bool tracked : {false, true}) {
    Random next{11};
    Edges edges = random_edges(500, 800, next);
    Graph g;
    g.add_edges(edges);
    if (tracked) g.track_fill_in();
    Adjacency adj = model_of(edges);
    unsigned long step = 0;
    while (!adj.empty()) {
      // mostly the smallest degree, sometimes any node
      unsigned long node = smallest_degree(adj);
      if (step % 10 == 0) node = std::next(adj.begin(), next(adj.size()))->first;
      std::set<unsigned long> expected = adj[node];
      const auto& neigh = g.eliminate(node);
      REQUIRE(std::set<unsigned long>(neigh.begin(), neigh.end()) == expected);
      model_eliminate(adj, node);
      if (step % 25 == 0 || adj.size() < 20) {
        CAPTURE(step);
        REQUIRE(same(g, adj));
        if (tracked) {
          bool equal = true;
          for (const auto& entry : adj)
            equal &= g.fill_in(g.index_of(entry.first)) == model_fill_in(adj, entry.first);
          REQUIRE(equal);
        }
      }
      step++;
    }
    REQUIRE(g.number_nodes() == 0);
    REQUIRE(g.number_edges() == 0);
  }
}

TEST_CASE("contractions, removals and additions can be mixed with eliminations") {
  Random next{23};
  Edges edges = random_edges(500, 1000, next);
  Graph g;
  g.add_edges(edges);
  Adjacency adj = model_of(edges);
  for (unsigned long step = 0; step < 1200 && adj.size() > 10; step++) {
    unsigned long node = std::next(adj.begin(), next(adj.size()))->first;
    unsigned long other = std::next(adj.begin(), next(adj.size()))->first;
    switch (next(4)) {
      case 0:
        g.eliminate(node);
        model_eliminate(adj, node);
        break;
      case 1:
        if (adj[node].empty()) break;
        other = *adj[node].begin();
        REQUIRE(g.common_neighbours(node, other) ==
                static_cast<unsigned long>(std::count_if(
                    adj[node].begin(), adj[node].end(),
                    [&](unsigned long n) { return adj[other].count(n) == 1; })));
        g.contract_edge(node, other);
        for (auto n : adj[other])
          if (n != node) {
            adj[node].insert(n);
            adj[n].insert(node);
          }
        model_remove(adj, other);
        break;
      case 2:
        if (node == other) break;
        g.add_edge(node, other);
        adj[node].insert(other);
        adj[other].insert(node);
        break;
      default:
        g.remove_node(node);
        model_remove(adj, node);
        if (step % 3 == 0) {  // the same id can come back, with other neighbours
          other = adj.begin()->first;
          g.add_edge(node, other);
          adj[node].insert(other);
          adj[other].insert(node);
        }
    }
    if (step % 10 == 0) {
      CAPTURE(step);
      REQUIRE(same(g, adj));
    }
  }
  REQUIRE(same(g, adj));
}

TEST_CASE("a node can lose and get thousands of neighbours one by one") {
  // Each leaf is between the hub (0) and its own node, which becomes a new
  // neighbour of the hub when the leaf is eliminated. A second leaf for the same
  // node finds that edge already there, and adds nothing.
  const unsigned long n = 5000;
  Graph g;
  Adjacency adj;
  Edges edges;
  for (unsigned long i = 1; i <= n; i++) {
    unsigned long own = 100000 + (i * 7919) % n;
    edges.push_back({0, i});
    edges.push_back({i, own});
    edges.push_back({0, n + i});
    edges.push_back({n + i, own});
  }
  g.add_edges(edges);
  for (unsigned long i = 1; i <= 2 * n; i++) {
    g.eliminate(i);
    if (i % 500 == 0) REQUIRE(g.degree(0) == (i <= n ? 2 * n : 3 * n - i));
  }
  for (unsigned long i = 0; i < n; i++) adj[0].insert(100000 + i);
  for (unsigned long i = 0; i < n; i++) adj[100000 + i].insert(0);
  REQUIRE(same(g, adj));
}

TEST_CASE("improvement adds the edges between nodes with k common neighbours") {
  Random next{5};
  for (int round = 0; round < 20; round++) {
    Edges edges = random_edges(40, 120, next);
    Adjacency adj = model_of(edges), expected = adj;
    Graph g;
    g.add_edges(edges);
    for (const auto& a : adj)
      for (const auto& b : adj) {
        if (a.first == b.first) continue;
        unsigned long common = 0;
        for (auto n : a.second) common += b.second.count(n);
        if (common >= 3) expected[a.first].insert(b.first);
      }
    Graph target = g;
    g.improve(target, 3);
    REQUIRE(same(target, expected));
    REQUIRE(same(g, adj));
    // on the graph itself, repeated until nothing changes: no pair is left
    unsigned long before;
    do {
      before = g.number_edges();
      g.improve(3);
    } while (g.number_edges() > before);
    for (auto a : g.get_nodes())
      for (auto b : g.get_nodes())
        if (a != b && !g.has_edge(a, b)) REQUIRE(g.common_neighbours(a, b) < 3);
  }
}

TEST_CASE("large decompositions are valid for both representations") {
  Graph g = grid(30, 25);  // sparse, then dense
  auto edges = collect_edges(g);
  auto verts = collect_vertices(g);
  auto check = [&](Graph h, PermutationStrategy& s) {
    TreeDecomposition dec(h, s);
    dec.decompose();
    dec.build_tree();
    std::ostringstream ss;
    ss << dec;
    REQUIRE(is_valid_tree_decomposition(parse_decomposition(ss.str()), edges, verts));
  };
  { DegreePermutationStrategy s; check(g, s); }
  { FillInPermutationStrategy s; check(g, s); }
}

TEST_CASE("node queue gives the smallest value, then the smallest id") {
  Random next{17};
  std::vector<NodeQueue::entry> entries;
  std::set<std::pair<unsigned long, unsigned long>> model;  // value, id
  std::map<unsigned long, unsigned long> value;
  for (unsigned int i = 0; i < 300; i++) {
    unsigned long id = 1000 - i, val = next(20);
    entries.push_back({val, id, i});
    model.insert({val, id});
    value[id] = val;
  }
  NodeQueue queue;
  queue.assign(std::move(entries));
  while (model.size() > 1) {
    for (int i = 0; i < 5; i++) {
      unsigned long id = 1000 - next(300), val = next(20);
      REQUIRE(queue.contains(1000 - id) == (value.count(id) == 1));
      if (!value.count(id)) continue;
      queue.update(1000 - id, val);
      model.erase({value[id], id});
      model.insert({val, id});
      value[id] = val;
    }
    auto expected = next(2) ? model.begin() : std::next(model.begin());
    REQUIRE(queue.top() == model.begin()->second);
    REQUIRE(queue.top_second() == std::next(model.begin())->second);
    REQUIRE((expected == model.begin() ? queue.pop() : queue.pop_second()) ==
            expected->second);
    value.erase(expected->second);
    model.erase(expected);
    REQUIRE(queue.size() == model.size());
  }
}

TEST_CASE("bit counter counts the bits of each position") {
  Random next{29};
  BitMatrix rows(200);
  BitCounter counter(rows.words());
  for (int round = 0; round < 2; round++) {  // it starts again from 0
    std::vector<unsigned long> expected(200, 0), counts(200, 0);
    for (unsigned long i = 0; i < 100; i++) {
      for (int j = 0; j < 150; j++) rows.set(i, next(200));
      std::size_t common = counter.add_common(rows.row(i), rows.row(i / 2));
      std::size_t both = 0;
      for (std::size_t j = 0; j < 200; j++)
        if (rows.get(i, j) && rows.get(i / 2, j)) {
          expected[j]++;
          both++;
        }
      REQUIRE(common == both);
    }
    counter.take([&](std::size_t j, unsigned long n) { counts[j] += n; });
    REQUIRE(counts == expected);
  }
}
