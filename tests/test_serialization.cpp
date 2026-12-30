#include <iostream>
#include <sstream>
#include <boost/unordered/unordered_flat_set.hpp>

#include "catch.hpp"
#include "Bag.h"
#include "Graph.h"
#include "DegreePermutationStrategy.h"
#include "TreeDecomposition.h"
#include "graph_builders.h"

TEST_CASE("Bag serializes id, node list, parent and child count") {
  boost::unordered_flat_set<unsigned long> ns{7};
  Bag bag(3, ns);
  std::ostringstream ss;
  ss << bag;
  std::istringstream in(ss.str());
  unsigned long id, count, node, parent, num_children;
  in >> id >> count >> node >> parent >> num_children;
  REQUIRE(id == 3);
  REQUIRE(count == 1);
  REQUIRE(node == 7);
  REQUIRE(num_children == 0);
}

TEST_CASE("decomposition header reports treewidth then bag count") {
  Graph g = clique(4);
  DegreePermutationStrategy s;
  TreeDecomposition dec(g, s);
  unsigned long tw = dec.decompose();
  dec.build_tree();
  std::ostringstream ss;
  ss << dec;
  std::istringstream in(ss.str());
  unsigned long first_tw, num_bags;
  in >> first_tw >> num_bags;
  REQUIRE(first_tw == tw);
  REQUIRE(first_tw == 3);  // clique(4) has treewidth 3
  REQUIRE(num_bags >= 1);
}

static std::string pace_of(Graph g, unsigned long partial = 0) {
  DegreePermutationStrategy s;
  TreeDecomposition dec(g, s);
  dec.decompose(partial);
  dec.build_tree();
  std::ostringstream ss;
  dec.write_pace(ss);
  return ss.str();
}

TEST_CASE("PACE output keeps ids from 1 to n, and maps the others in comments") {
  Graph dense, sparse;
  dense.add_edge(2, 1);
  dense.add_edge(3, 2);
  sparse.add_edge(70, 0);
  sparse.add_edge(500, 70);
  const std::string solution = "s td 3 2 3\nb 1 1 2\nb 2 2 3\nb 3 3\n1 2\n2 3\n";
  REQUIRE(pace_of(dense) == solution);
  REQUIRE(pace_of(sparse) ==
          "c vertex 1 is 0\nc vertex 2 is 70\nc vertex 3 is 500\n" + solution);
}

TEST_CASE("PACE output of a graph without edges has one bag for each node") {
  Graph g;
  for (unsigned long node : {3, 1, 2}) g.add_node(node);
  REQUIRE(pace_of(g) == "s td 3 1 3\nb 1 1\nb 2 2\nb 3 3\n1 3\n2 3\n");
}
