#ifndef MCSPermutationStrategy_h
#define MCSPermutationStrategy_h

#include <utility>
#include <vector>

#include "PermutationStrategy.h"

//Implements the Maximum Cardinality Search permutation strategy:
// - the nodes of the initial graph are visited one by one, choosing at each step
//    the node with the largest number of already visited neighbours
// - they are then eliminated in the reverse order of the visit; on chordal
//    graphs, this adds no fill edge
//The order is fixed at the start, and does not depend on the elimination
class MCSPermutationStrategy: public PermutationStrategy{
public:
  void init_permutation(Graph& graph) override{
    unsigned long num_nodes = graph.number_nodes();
    //the queue is first used for the visit; as the smallest value comes first,
    //the value is the number of nodes minus the number of visited neighbours
    std::vector<NodeQueue::entry> entries;
    entries.reserve(num_nodes);
    for(auto node:graph.get_nodes())
      entries.push_back({num_nodes, node, graph.index_of(node)});
    queue.assign(std::move(entries));
    std::vector<NodeQueue::entry> visited;
    visited.reserve(num_nodes);
    while(!empty()){
      unsigned long node = queue.pop();
      visited.push_back({num_nodes-visited.size(), node, graph.index_of(node)});
      graph.for_each_neighbour_index(node, [&](Graph::index_t i){
        if(queue.contains(i)) queue.update(i, queue.value(i)-1);
      });
    }
    queue.assign(std::move(visited));
  }

  void recompute(const Graph::NodeList&, Graph&) override{}

protected:
  //Not used, as the values come from the visit
  unsigned long compute_statistic(unsigned long, Graph&, bool = false) override{
    return 0;
  }
};

#endif /* MCSPermutationStrategy_h */
