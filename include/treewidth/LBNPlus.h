//
//  LBNPlus.h
//  treewidth
//
//  Created by Silviu Maniu on 12/09/16.
//  Copyright © 2016 Silviu Maniu. All rights reserved.
//

#ifndef LBNPlus_h
#define LBNPlus_h

#include "MetaLowerBoundHeuristic.h"
#include "CE.h"

//Implement the LBN+ meta-heuristic
class LBNPlus : public MetaLowerBoundHeuristic {
public:
  LBNPlus(Graph& graph, LowerBound& lower_bound) :\
  MetaLowerBoundHeuristic(graph, lower_bound) {};
  
  virtual unsigned long estimate() override {
    Graph graph_temp = graph;
    lower_bound.setGraph(graph_temp);
    unsigned long lower = lower_bound.estimate();
    graph_temp = graph;
    bool change = true;
    CE contract(graph_temp, lower_bound.getStrategy());
    while(change) {
      change = false;
      //We need to perform neighbour improvement on graph
      //starting again from the graph: the edges added for a smaller bound need
      //fewer common neighbours, and can increase the treewidth for this one
      graph_temp = graph;
      graph.improve(graph_temp, lower+1);
      Graph graph_temp1 = graph_temp;
      lower_bound.setGraph(graph_temp1);
      unsigned long lower_temp = lower_bound.estimate();
      while(lower_temp<=lower&&graph_temp.number_edges()>0) {
        contract.con_edge();
        graph_temp.improve(lower+1);
        graph_temp1 = graph_temp;
        lower_bound.setGraph(graph_temp1);
        lower_temp = lower_bound.estimate();
      }
      if(lower_temp>lower) {
        lower = lower+1;
        change = true;
      }
    }
    //restore the base bound to the still-alive shared graph: it was last
    //repointed at a loop-local copy (graph_temp1) that is about to go out of scope
    lower_bound.setGraph(graph);
    return lower;
  }
};

#endif /* LBNPlus_h */
