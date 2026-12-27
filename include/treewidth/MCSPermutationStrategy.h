#ifndef MCSPermutationStrategy_h
#define MCSPermutationStrategy_h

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
    clear();
    unsigned long num_nodes = graph.number_nodes();
    //the queue is first used for the visit; as the smallest value comes first,
    //the value is the number of nodes minus the number of visited neighbours
    for(auto node:graph.get_nodes()) push(node, num_nodes);
    std::vector<unsigned long> visited;
    visited.reserve(num_nodes);
    while(!empty()){
      unsigned long node = get_next();
      visited.push_back(node);
      for(auto neighbour:graph.get_neighbours(node)){
        auto it = queue_nodes.find(neighbour);
        if(it==queue_nodes.end()) continue;
        node_type nstruct = *(it->second);
        nstruct.val--;
        queue.update(it->second, nstruct);
      }
    }
    for(unsigned long i=0;i<visited.size();i++) push(visited[i], num_nodes-i);
  }

  void recompute(const boost::unordered_flat_set<unsigned long>&, Graph&) override{}

protected:
  //Not used, as the values come from the visit
  unsigned long compute_statistic(unsigned long, Graph&, bool = false) override{
    return 0;
  }

private:
  void push(unsigned long node, unsigned long val){
    node_type nstruct;
    nstruct.id = node;
    nstruct.val = val;
    queue_nodes[node] = queue.push(nstruct);
  }
};

#endif /* MCSPermutationStrategy_h */
