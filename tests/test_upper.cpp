#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "catch.hpp"
#include "Graph.h"
#include "PermutationStrategy.h"
#include "DegreePermutationStrategy.h"
#include "FillInPermutationStrategy.h"
#include "DegreeFillInPermutationStrategy.h"
#include "MCSPermutationStrategy.h"
#include "TreeDecomposition.h"
#include "graph_builders.h"
#include "decomposition_check.h"

// decompose() is destructive, so each call takes the graph by value.
static unsigned long upper_tw(Graph g, PermutationStrategy& s) {
  TreeDecomposition dec(g, s);
  return dec.decompose();
}

TEST_CASE("upper bound is exact on structured graphs (min-degree)") {
  { DegreePermutationStrategy s; REQUIRE(upper_tw(clique(5), s) == 4); }
  { DegreePermutationStrategy s; REQUIRE(upper_tw(clique(2), s) == 1); }
  { DegreePermutationStrategy s; REQUIRE(upper_tw(path(6), s) == 1); }
  { DegreePermutationStrategy s; REQUIRE(upper_tw(cycle(5), s) == 2); }
  { DegreePermutationStrategy s; REQUIRE(upper_tw(cycle(3), s) == 2); }
}

TEST_CASE("upper bound never exceeds N-1 (N = number of nodes)") {
  for (unsigned long n = 2; n <= 8; n++) {
    DegreePermutationStrategy s;
    REQUIRE(upper_tw(grid(n, 3), s) <= 3 * n - 1);
  }
}

// Golden treewidth values (first line of the .dec output) pinned per method on
// the CLI baseline graph. The graph is chordal, so all methods are exact.
TEST_CASE("golden treewidth per method on the sample graph") {
  { DegreePermutationStrategy s;       REQUIRE(upper_tw(sample_two_triangles(), s) == 2); }
  { FillInPermutationStrategy s;       REQUIRE(upper_tw(sample_two_triangles(), s) == 2); }
  { DegreeFillInPermutationStrategy s; REQUIRE(upper_tw(sample_two_triangles(), s) == 2); }
  { MCSPermutationStrategy s;          REQUIRE(upper_tw(sample_two_triangles(), s) == 2); }
}

TEST_CASE("min-degree output is a valid tree decomposition") {
  auto check = [](Graph g) {
    auto edges = collect_edges(g);
    auto verts = collect_vertices(g);
    DegreePermutationStrategy s;
    TreeDecomposition dec(g, s);
    dec.decompose();
    dec.build_tree();
    std::ostringstream ss;
    ss << dec;
    ParsedDecomp parsed = parse_decomposition(ss.str());
    REQUIRE(is_valid_tree_decomposition(parsed, edges, verts));
  };
  check(clique(5));
  check(path(6));
  check(cycle(6));
  check(grid(3, 3));
  check(sample_two_triangles());
  check(cycle_and_path());
}

// Regression: decompose(partial_degree) used to remove the chosen node before
// testing the stopping condition, so on an early stop that node had no bag of
// its own and was absent from the core (last) bag. Edges -- or the whole node
// -- were left uncovered and the reported width was one too small.
template <class Strategy>
static ParsedDecomp partial_decomposition(Graph g, unsigned long partial) {
  Strategy s;
  TreeDecomposition dec(g, s);
  unsigned long width = dec.decompose(partial);
  dec.build_tree();
  std::ostringstream ss;
  ss << dec;
  ParsedDecomp parsed = parse_decomposition(ss.str());
  REQUIRE(parsed.treewidth == width);
  return parsed;
}

template <class Strategy>
static void check_partial(const Graph& g, unsigned long partial) {
  CAPTURE(partial);
  ParsedDecomp d = partial_decomposition<Strategy>(g, partial);
  REQUIRE(is_valid_tree_decomposition(d, collect_edges(g), collect_vertices(g)));
  // Every bag but the core respects the bound; the width is the largest bag - 1.
  size_t largest = 0;
  for (size_t i = 0; i < d.bags.size(); i++) {
    largest = std::max(largest, d.bags[i].nodes.size());
    if (i + 1 < d.bags.size()) REQUIRE(d.bags[i].nodes.size() <= partial + 1);
  }
  REQUIRE(d.treewidth == largest - 1);
}

TEST_CASE("partial decomposition stopped early is a valid tree decomposition") {
  for (const Graph& g : {clique(6), cycle(6), grid(3, 3), grid(5, 5),
                         sample_two_triangles(), cycle_and_path()})
    for (unsigned long partial = 1; partial <= 5; partial++) {
      check_partial<DegreePermutationStrategy>(g, partial);
      check_partial<FillInPermutationStrategy>(g, partial);
      check_partial<DegreeFillInPermutationStrategy>(g, partial);
      check_partial<MCSPermutationStrategy>(g, partial);
    }
}

TEST_CASE("partial decomposition keeps the whole core in the last bag") {
  // 5x5 grid: at degree 1 nothing can be eliminated; at degree 2 exactly the
  // four corners go, whatever the order, leaving a core of 21 nodes.
  ParsedDecomp d1 = partial_decomposition<DegreePermutationStrategy>(grid(5, 5), 1);
  REQUIRE(d1.bags.size() == 1);
  REQUIRE(d1.treewidth == 24);
  ParsedDecomp d2 = partial_decomposition<DegreePermutationStrategy>(grid(5, 5), 2);
  REQUIRE(d2.bags.size() == 5);
  REQUIRE(d2.bags.back().nodes.size() == 21);
  REQUIRE(d2.treewidth == 20);
}

TEST_CASE("upper bound of a graph without edges is 0") {
  Graph g;
  { DegreePermutationStrategy s; REQUIRE(upper_tw(g, s) == 0); }
  g.add_node(1);
  g.add_node(2);
  { DegreePermutationStrategy s; REQUIRE(upper_tw(g, s) == 0); }
}

// The rows of the .stat output give the core left at each width: the 5x5 grid
// itself at width 0, and the grid without its corners at width 2.
TEST_CASE("statistics describe the core, for full and partial runs") {
  for (unsigned long partial : {0, 2, 3}) {
    CAPTURE(partial);
    Graph g = grid(5, 5);
    DegreePermutationStrategy s;
    TreeDecomposition dec(g, s);
    dec.decompose(partial);
    std::istringstream in(dec.get_stat());
    std::string line;
    for (auto expected : {std::vector<unsigned long>{0, 25, 40}, {2, 21, 36}}) {
      REQUIRE(std::getline(in, line));
      std::istringstream row(line);
      unsigned long width, nodes, edges;
      row >> width >> nodes >> edges;
      REQUIRE(std::vector<unsigned long>{width, nodes, edges} == expected);
    }
  }
}
