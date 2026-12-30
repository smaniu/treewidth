//
//  LowerBound.h
//  treewidth
//
//  Created by Silviu Maniu on 23/02/16.
//  Copyright © 2016 Silviu Maniu. All rights reserved.
//

#ifndef LowerBound_h
#define LowerBound_h

#include <ostream>
#include <string>
#include <algorithm>

#include "PermutationStrategy.h"
#include "Graph.h"

class LowerBound {
protected:
  //`graph` is a rebindable pointer, not a reference: setGraph() must repoint the
  //bound at a different Graph. A meta-heuristic (LBN/LBN+) hands the base bound a
  //throwaway copy to estimate on; a destructive base (MMD/MMD+) must destroy that
  //copy, not the meta's shared graph. With a reference member, `graph = newGraph`
  //copy-assigned into the shared graph and emptied it, making LBN/LBN+ no-ops.
  Graph* graph;
  PermutationStrategy& strategy;
public:
  LowerBound(Graph& graph, PermutationStrategy& strategy) :\
  graph(&graph), strategy(strategy) {};

  virtual ~LowerBound() = default;

  void setGraph(Graph& newGraph) { graph = &newGraph;}

  void setStrategy(PermutationStrategy& newStrategy) {strategy = newStrategy;}

  Graph& getGraph() {return *graph;}
  
  PermutationStrategy& getStrategy() {return strategy;}
  
  virtual unsigned long estimate(unsigned long prevBound=0)=0;
};

//MMD+ bounds treewidth by tracking the selected node's degree in successive
//minors. Contract each selected node into a neighbour with the least overlap.
class LowerBoundMMDPlus: public LowerBound{
private:
  unsigned long treewidth = 0;
public:
  LowerBoundMMDPlus(Graph& gr, PermutationStrategy& str):\
  LowerBound(gr, str) {};
  
  //Consumes the graph while computing the lower bound.
  virtual unsigned long estimate(unsigned long =0) override{
    strategy.init_permutation(*graph);
    treewidth = 0;

    unsigned long u = 0;

    while(!strategy.empty()){
      unsigned long node = strategy.get_next();
      u = u+1;
      Graph::NodeList neigh = graph->copy_neighbours(node);
      treewidth = std::max(treewidth,neigh.size());
      //getting the neighbour with least overlap
      unsigned long min_v = 0;
      unsigned long min_ovl = neigh.size();
      for(auto v:neigh){
        unsigned long ovl = graph->common_neighbours(v,node);
        if(min_ovl>=ovl){
          min_v = v;
          min_ovl = ovl;
        }
      }

      //With no neighbours, this just removes the isolated node.
      graph->contract_edge(min_v,node);
      //recomputing the degrees in the graph
      strategy.recompute(neigh, *graph);
    }
    return treewidth;
  }
};


#endif /* LowerBound_h */
