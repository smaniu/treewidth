#ifndef DegreePermutationStrategy_h
#define DegreePermutationStrategy_h

#include "PermutationStrategy.h"

class DegreePermutationStrategy: public PermutationStrategy{
public:
  void recompute(const Graph::NodeList& nodes, Graph& graph) override{
    for(Graph::index_t i:nodes.get_indices()) update(i, graph.degree_at(i));
  }

protected:
  unsigned long compute_statistic(unsigned long node, Graph& graph,\
                                  bool =false) override{
    return graph.degree(node);
  }
};


#endif /* DegreePermutationStrategy_h */
