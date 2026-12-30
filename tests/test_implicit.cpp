#include <algorithm>
#include <map>
#include <random>
#include <set>
#include <utility>
#include <vector>

#include "catch.hpp"
#include "Graph.h"
#include "DegreePermutationStrategy.h"
#include "EliminationProfile.h"
#include "EliminationDegrees.h"
#include "ImplicitProfile.h"

typedef ImplicitProfile::edge_list edge_list;

// The graph with all its edges, fill included, as the reference.
struct NaiveGraph {
  std::map<unsigned long, std::set<unsigned long>> adjacency;
  unsigned long edges = 0;

  explicit NaiveGraph(const edge_list& list) {
    for (const auto& e : list) add(e.first, e.second);
  }
  void add(unsigned long a, unsigned long b) {
    edges += adjacency[a].insert(b).second;
    adjacency[b].insert(a);
  }
  unsigned long min_degree() const {
    unsigned long result = adjacency.size();
    for (const auto& a : adjacency)
      result = std::min<unsigned long>(result, a.second.size());
    return result;
  }
  void eliminate(unsigned long node) {
    const std::set<unsigned long> around = adjacency.at(node);
    for (unsigned long u : around) adjacency[u].erase(node);
    edges -= around.size();
    adjacency.erase(node);
    for (unsigned long u : around)
      for (unsigned long v : around)
        if (u < v) add(u, v);
  }
};

// Eliminates the graph, and compares each step to the definition: the node has
// the minimum degree, and the degree and the number of edges are exact.
static void require_exact(const edge_list& list, unsigned long stored_width,
                          size_t giant_size) {
  CAPTURE(list.size(), stored_width, giant_size);
  NaiveGraph naive(list);
  const unsigned long nodes = naive.adjacency.size(), edges = naive.edges;
  std::vector<ImplicitProfile::Point> expected;
  std::map<unsigned long, uint32_t> position;
  std::vector<unsigned long> degrees;
  unsigned long width = 0;
  bool exact = true;
  ImplicitProfile profile(list, stored_width, giant_size);
  unsigned long upper = profile.compute([&](unsigned long node,
                                            unsigned long degree,
                                            unsigned long core_edges) {
    exact = exact && naive.adjacency.count(node) == 1 &&
            naive.adjacency[node].size() == degree &&
            naive.min_degree() == degree && naive.edges == core_edges;
    if (!exact) return;
    if (degree > width) {
      expected.push_back({width, naive.edges, naive.adjacency.size()});
      width = degree;
    }
    position[node] = degrees.size();
    degrees.push_back(degree);
    naive.eliminate(node);
  });
  REQUIRE(exact);
  expected.push_back({width, 0, 0});
  REQUIRE(upper == width);
  REQUIRE(naive.adjacency.size() <= width);
  REQUIRE(profile.number_nodes() == nodes);
  REQUIRE(profile.number_edges() == edges);
  REQUIRE(profile.get_points().size() == expected.size());
  for (size_t i = 0; i < expected.size(); i++) {
    REQUIRE(profile.get_points()[i].width == expected[i].width);
    REQUIRE(profile.get_points()[i].core_edges == expected[i].core_edges);
    REQUIRE(profile.get_points()[i].core_nodes == expected[i].core_nodes);
  }
  // The same degrees, from the order alone.
  for (const auto& a : naive.adjacency) {
    uint32_t next = position.size();
    position[a.first] = next;
  }
  std::vector<std::pair<uint32_t, uint32_t>> ordered;
  for (const auto& e : list)
    ordered.emplace_back(position.at(e.first), position.at(e.second));
  const auto computed = elimination_degrees(nodes, ordered);
  for (size_t i = 0; i < degrees.size(); i++)
    REQUIRE(computed[i] == int64_t(degrees[i]));
}

TEST_CASE("implicit profile is exact on random graphs") {
  std::mt19937 random(1);
  for (int round = 0; round < 120; round++) {
    const unsigned long nodes = 2 + random() % 90;
    const unsigned long edges = 1 + random() % (4 * nodes);
    // some graphs have hubs
    const bool hubs = round % 3 == 0;
    edge_list list;
    while (list.size() < edges) {
      unsigned long a = random() % nodes, b = random() % nodes;
      if (hubs && random() % 2) a = random() % (1 + nodes / 20);
      // gaps between the ids
      if (a != b) list.emplace_back(7 * a + 3, 7 * b + 3);
    }
    require_exact(list, random() % 6, 1 + random() % 30);
  }
}

TEST_CASE("implicit profile counts blocks of more than 256 nodes") {
  std::mt19937 random(2);
  edge_list list;
  // a hub next to all the others, and a sparse graph
  for (unsigned long i = 1; i <= 700; i++) list.emplace_back(0, i);
  for (unsigned long i = 0; i < 1500; i++) {
    unsigned long a = 1 + random() % 700, b = 1 + random() % 700;
    if (a != b) list.emplace_back(a, b);
  }
  for (size_t giant_size : {50, 280, 5000}) require_exact(list, 2, giant_size);
}

TEST_CASE("implicit profile of dense graphs") {
  std::mt19937 random(4);
  auto dense = [&](unsigned long first, unsigned long nodes, unsigned percent) {
    edge_list list;
    for (unsigned long i = 0; i < nodes; i++)
      for (unsigned long j = 0; j < i; j++)
        if (random() % 100 < percent) list.emplace_back(first + i, first + j);
    return list;
  };
  // each clique is extended with few nodes: only these are counted
  require_exact(dense(0, 330, 92), 2, 5000);
  // node 0 makes a giant of 10 nodes, each one being next to 300 others that
  // have larger degrees and join it at once
  edge_list list = dense(100, 420, 97);
  for (unsigned long i = 1; i <= 10; i++) {
    list.emplace_back(0, i);
    for (unsigned long j = 0; j < 300; j++)
      list.emplace_back(i, 100 + (i * 31 + j) % 420);
  }
  require_exact(list, 2, 9);
}

TEST_CASE("implicit profile agrees with the stored one where ties do not matter") {
  // up to width 2 the core does not depend on the order
  std::mt19937 random(3);
  for (int round = 0; round < 20; round++) {
    edge_list list;
    for (int i = 0; i < 260; i++) {
      unsigned long a = random() % 200, b = random() % 200;
      if (a != b) list.emplace_back(a, b);
    }
    Graph graph;
    graph.add_edges(list);
    DegreePermutationStrategy strategy;
    EliminationProfile stored(graph, strategy);
    stored.compute();
    ImplicitProfile implicit(list, 0, 10);
    implicit.compute();
    auto core = [](const auto& points, unsigned long width) {
      auto result = std::make_pair(points[0].core_edges, points[0].core_nodes);
      for (const auto& p : points)
        if (p.width <= width) result = {p.core_edges, p.core_nodes};
      return result;
    };
    for (unsigned long width : {0, 1, 2})
      REQUIRE(core(implicit.get_points(), width) ==
              core(stored.get_points(), width));
  }
}

TEST_CASE("implicit profile of small graphs") {
  require_exact({{1, 2}}, 20, 1000);
  // repeated edges count once
  require_exact({{1, 2}, {2, 1}, {1, 2}, {2, 3}}, 0, 1);
  // a clique is a single bag
  edge_list clique;
  for (unsigned long i = 0; i < 12; i++)
    for (unsigned long j = 0; j < i; j++) clique.emplace_back(i, j);
  for (unsigned long stored_width : {0, 5, 20})
    require_exact(clique, stored_width, 3);
}

TEST_CASE("nodes without edges are eliminated first, and counted") {
  ImplicitProfile profile({{1, 2}, {2, 3}, {3, 1}}, 20, 1000, {4, 9});
  std::vector<unsigned long> order;
  REQUIRE(profile.compute([&](unsigned long node, unsigned long, unsigned long) {
    order.push_back(node);
  }) == 2);
  REQUIRE(profile.number_nodes() == 5);
  REQUIRE(order.size() == 3);
  REQUIRE(std::set<unsigned long>(order.begin(), order.begin() + 2) ==
          std::set<unsigned long>{4, 9});
  REQUIRE(profile.get_points().front().core_nodes == 3);
}
