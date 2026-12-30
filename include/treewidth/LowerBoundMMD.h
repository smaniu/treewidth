//
//  LowerBoundMMD.h
//  treewidth
//
//  Created by Silviu Maniu on 23/02/16.
//  Copyright � 2016 Silviu Maniu. All rights reserved.
//

#ifndef LowerBoundMMD_h
#define LowerBoundMMD_h

#include <ostream>
#include <string>
#include <algorithm>

#include "PermutationStrategy.h"
#include "Graph.h"
#include "LowerBound.h"

//MMD bounds treewidth by tracking the largest minimum degree encountered
//while deleting vertices.
class LowerBoundMMD : public LowerBound {
private:
	unsigned long treewidth = 0;
public:
	LowerBoundMMD(Graph& gr, PermutationStrategy& str) :\
		LowerBound(gr, str) {}

	//Consumes the graph while computing the lower bound.
  virtual unsigned long estimate(unsigned long = 0) override {
		//Start with the heuristic order for the full graph.
  
		strategy.init_permutation(*graph);
		treewidth = 0;
		unsigned long u = 0;
		while (!strategy.empty()) {
			unsigned long node = strategy.get_next();
			u = u+1;
			Graph::NodeList neigh = graph->remove_node(node);
			treewidth = std::max(treewidth, neigh.size());
		//recomputing the degrees in the graph
		strategy.recompute(neigh, *graph);
	}
	return treewidth;
}
};


#endif /* LowerBoundMMD_h */
