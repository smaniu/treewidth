#include <algorithm>
#include <iostream>
#include <queue>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "catch.hpp"
#include "Graph.h"
#include "DegreePermutationStrategy.h"
#include "FillInPermutationStrategy.h"
#include "DegreeFillInPermutationStrategy.h"
#include "MCSPermutationStrategy.h"
#include "TreeDecomposition.h"
#include "EliminationProfile.h"
#include "graph_builders.h"
#include "decomposition_check.h"

static void require_point(const ProfilePoint& p, unsigned long width,
                          unsigned long edges, unsigned long nodes,
                          unsigned long height, unsigned long components,
                          unsigned long largest) {
  CAPTURE(width);
  REQUIRE(p.width == width);
  REQUIRE(p.core_edges == edges);
  REQUIRE(p.core_nodes == nodes);
  REQUIRE(p.fringe_height == height);
  REQUIRE(p.fringe_components == components);
  REQUIRE(p.largest_component == largest);
}

TEST_CASE("profile of a 5x5 grid") {
  Graph g = grid(5, 5);
  DegreePermutationStrategy s;
  EliminationProfile profile(g, s);
  profile.compute();
  const auto& p = profile.get_points();
  REQUIRE(p.size() >= 3);
  // Nothing eliminated: the whole graph.
  require_point(p[0], 0, 40, 25, 0, 0, 0);
  // Width 2: the four corners go, 8 edges are removed and 4 fill edges added.
  require_point(p[1], 2, 36, 21, 1, 4, 1);
  REQUIRE(profile.edge_ratio(p[1]) == Approx(0.9));
  REQUIRE(profile.node_ratio(p[1]) == Approx(0.84));
  // Everything eliminated: one component, the whole graph.
  REQUIRE(p.back().core_edges == 0);
  REQUIRE(p.back().core_nodes == 0);
  REQUIRE(p.back().fringe_components == 1);
  REQUIRE(p.back().largest_component == 25);
}

TEST_CASE("fill edges count, so a core can have more edges than the graph") {
  // Sparse bipartite graph: eliminating a node of degree 5 removes 5 edges and
  // can add up to 10.
  Graph g;
  for (unsigned long i = 0; i < 12; i++)
    for (unsigned long j = 1; j <= 5; j++) g.add_edge(i, 100 + (i * j) % 13);
  unsigned long original = g.number_edges();
  DegreePermutationStrategy s;
  EliminationProfile profile(g, s);
  profile.compute();
  bool larger = false;
  for (const auto& p : profile.get_points()) larger |= p.core_edges > original;
  REQUIRE(larger);
  // The smallest core is chosen on edges and is never the final, empty one.
  for (size_t i = 0; i + 1 < profile.get_points().size(); i++)
    REQUIRE(profile.smallest_core().core_edges <=
            profile.get_points()[i].core_edges);
  REQUIRE(profile.smallest_core().core_nodes > 0);
}

TEST_CASE("profile covers disconnected graphs") {
  Graph g = cycle_and_path();
  DegreePermutationStrategy s;
  EliminationProfile profile(g, s);
  REQUIRE(profile.compute() == 2);
  REQUIRE(profile.get_points().back().fringe_components == 2);
  REQUIRE(profile.get_points().back().largest_component == 4);
}

// Recomputes every column independently, from the partial decomposition of the
// same width and the original graph.
template <class Strategy>
static void check_against_decomposition(const Graph& original) {
  Graph g = original;
  Strategy s;
  EliminationProfile profile(g, s);
  unsigned long upper = profile.compute();
  {
    Graph h = original;
    Strategy t;
    TreeDecomposition dec(h, t);
    REQUIRE(dec.decompose() == upper);
  }
  const auto& points = profile.get_points();
  REQUIRE(points.back().width == upper);
  for (size_t i = 0; i + 1 < points.size(); i++) {
    const ProfilePoint& p = points[i];
    CAPTURE(p.width);
    REQUIRE(p.width < points[i + 1].width);
    if (p.width == 0) continue;  // a partial degree of 0 means a full run
    Graph h = original;
    Strategy t;
    TreeDecomposition dec(h, t);
    dec.decompose(p.width);
    dec.build_tree();
    std::ostringstream ss;
    ss << dec;
    ParsedDecomp d = parse_decomposition(ss.str());
    // h is left holding the core, with its fill edges (the node that stopped
    // the run is still there)
    REQUIRE(p.core_nodes == h.number_nodes());
    REQUIRE(p.core_edges == h.number_edges());
    const auto& core_bag = d.bags.back().nodes;
    REQUIRE(p.core_nodes == core_bag.size());
    // height: longest chain of bags below the core
    std::vector<unsigned long> depth(d.bags.size(), 1);
    unsigned long height = 0;
    for (size_t b = 0; b + 1 < d.bags.size(); b++) {
      height = std::max(height, depth[b]);
      size_t parent = d.bags[b].parent;
      depth[parent] = std::max(depth[parent], depth[b] + 1);
    }
    REQUIRE(p.fringe_height == height);
    // components: search in the original graph without the core
    std::set<unsigned long> seen(core_bag.begin(), core_bag.end());
    unsigned long components = 0, largest = 0;
    for (auto v : original.get_nodes()) {
      if (!seen.insert(v).second) continue;
      unsigned long size = 0;
      std::queue<unsigned long> q;
      q.push(v);
      while (!q.empty()) {
        unsigned long u = q.front();
        q.pop();
        size++;
        for (auto w : original.get_neighbours(u))
          if (seen.insert(w).second) q.push(w);
      }
      components++;
      largest = std::max(largest, size);
    }
    REQUIRE(p.fringe_components == components);
    REQUIRE(p.largest_component == largest);
  }
}

TEST_CASE("profile matches the partial decomposition of every width") {
  Graph irregular;
  for (unsigned long i = 0; i < 40; i++) {
    irregular.add_edge(i, i + 1);
    irregular.add_edge(i, (i * i + 3) % 41 == i ? i + 1 : (i * i + 3) % 41);
  }
  for (const Graph& g : {clique(6), path(7), cycle(6), grid(3, 3), grid(5, 5),
                         grid(4, 7), sample_two_triangles(), cycle_and_path(), irregular}) {
    check_against_decomposition<DegreePermutationStrategy>(g);
    check_against_decomposition<FillInPermutationStrategy>(g);
    check_against_decomposition<DegreeFillInPermutationStrategy>(g);
    check_against_decomposition<MCSPermutationStrategy>(g);
  }
}

TEST_CASE("last height counts the remaining nodes above the fringe") {
  // A path of 3 nodes hanging from a clique of 5. The path is eliminated first,
  // then one node of the clique; the other 4 are on top of the path.
  Graph g = clique(5);
  g.add_edge(4, 5); g.add_edge(5, 6); g.add_edge(6, 7);
  DegreePermutationStrategy s;
  EliminationProfile profile(g, s);
  REQUIRE(profile.compute() == 4);
  REQUIRE(profile.get_points().back().fringe_height == 7);
}

TEST_CASE("profile output lists edges first, then nodes") {
  Graph g = grid(5, 5);
  DegreePermutationStrategy s;
  EliminationProfile profile(g, s);
  profile.compute();
  std::ostringstream ss;
  ss << profile;
  std::istringstream in(ss.str());
  std::string header, first, second;
  std::getline(in, header);
  std::getline(in, first);
  std::getline(in, second);
  REQUIRE(header == "width\tcore_edges\tcore_edges_ratio\tcore_nodes\t"
                    "core_nodes_ratio\tfringe_height\tfringe_components\t"
                    "largest_component");
  REQUIRE(first == "0\t40\t1\t25\t1\t0\t0\t0");
  REQUIRE(second == "2\t36\t0.9\t21\t0.84\t1\t4\t1");
}
