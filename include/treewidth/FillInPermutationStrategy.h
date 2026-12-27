#ifndef FillInPermutationStrategy_h
#define FillInPermutationStrategy_h

#include "PermutationStrategy.h"

//Implements the fill in strategy for choosing nodes to decompose:
// - at each step, the node with the smallest "fill in" (number of missing edges
//    between neighbours) is chosen
//The fill in is not computed again at each step, but maintained by the graph
class FillInPermutationStrategy: public PermutationStrategy{
public:
  void init_permutation(Graph& graph) override{
    graph.track_fill_in();
    graph.take_touched([](Graph::index_t){});
    PermutationStrategy::init_permutation(graph);
  }

  //The fill in can change for nodes other than the neighbours of the eliminated
  //one: they are given by the graph
  void recompute(const Graph::NodeList&, Graph& graph) override{
    graph.take_touched([&](Graph::index_t i){ update(i, value(i, graph)); });
  }
  
protected:
  //The value of a node, given by its index
  virtual unsigned long value(Graph::index_t index, const Graph& graph) const{
    return graph.fill_in(index);
  }

  unsigned long compute_statistic(unsigned long node, Graph& graph,\
                                  bool = false) override{
    return value(graph.index_of(node), graph);
  }
};

#endif /* FillInPermutationStrategy_h */
