//
//  LBN.h
//  treewidth
//
//  Created by Silviu Maniu on 12/09/16.
//  Copyright © 2016 Silviu Maniu. All rights reserved.
//

#ifndef LBN_h
#define LBN_h

#include "MetaLowerBoundHeuristic.h"

//Implement the LBN meta-heuristic
class LBN : public MetaLowerBoundHeuristic {
public:
  LBN(Graph& graph, LowerBound& lower_bound) :\
  MetaLowerBoundHeuristic(graph, lower_bound) {};
  
  virtual unsigned long estimate() override {
    Graph graph_temp_estimation = graph;
    lower_bound.setGraph(graph_temp_estimation);
    Graph graph_temp = graph;
    unsigned long lower = lower_bound.estimate();
    bool change = true;
    while(change) {
      //creating the (lower+1)-neighbor improved graph of graph
      change = false;
      //starting again from the graph: the edges added for a smaller bound need
      //fewer common neighbours, and can increase the treewidth for this one
      graph_temp = graph;
      graph.improve(graph_temp, lower+1);
      //if the lower bound on the improved graph is greater
      //increase the lower bound estimation
      //estimate on a disposable copy: the base bound is destructive, and
      //graph_temp (the neighbour-improved graph) must survive to the next
      //iteration (cf. LBNPlus, which likewise copies into graph_temp1)
      Graph graph_temp_eval = graph_temp;
      lower_bound.setGraph(graph_temp_eval);
      unsigned long lower_temp = lower_bound.estimate();
      if (lower_temp > lower){
        lower = lower+1;
        change = true;
      }
    }
    //restore the base bound to the still-alive shared graph: it was last
    //repointed at a loop-local copy that is about to go out of scope
    lower_bound.setGraph(graph);
    return lower;
  }
};

#endif /* LBN_h */
