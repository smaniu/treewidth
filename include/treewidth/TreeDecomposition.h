#ifndef TreeDecomposition_h
#define TreeDecomposition_h

#include <vector>
#include <iostream>
#include <ostream>
#include <sstream>
#include <string>
#include <algorithm>

#include "PermutationStrategy.h"
#include "Graph.h"
#include "Bag.h"

//Class implementing a greedy tree decomposition, which also computes
//an upper bound on the treewidth
class TreeDecomposition{
private:
  Graph& graph;
  PermutationStrategy& strategy;
  std::vector<Bag> bags;
  boost::unordered_flat_map<unsigned long, unsigned long> bag_ids;
  unsigned long treewidth = 0;
  std::stringstream stat;
public:
  TreeDecomposition(Graph& gr, PermutationStrategy& str):\
    graph(gr), strategy(str) {}
  
  //Computes decomposition
  unsigned long decompose(unsigned long partial_degree=0){
    //building the first permutation
    strategy.init_permutation(graph);
    double original_nodes = graph.number_nodes();
    double original_edges = graph.number_edges();
    unsigned long one = std::max((unsigned long)1,\
                                 (unsigned long)(graph.number_nodes()/100));

    // Upper bound on size of the bags vector to avoid redimensioning
    bags.reserve(graph.number_nodes());

    std::string progress= "0% ";
    std::cout << progress << std::flush;
    unsigned long max_bag = 0;
    unsigned long bag_id = 0;
    //looping greedily through the permutation
    //we stop when the maximum bag has the same width as the remaining graph
    //or when we achive the partial decomposition condition
    while(max_bag<graph.number_nodes()&&!strategy.empty()){
      //getting the next node
      unsigned long node = strategy.get_next();
      //we stop as soon as we find a bigger bag, in case of partial decomposition;
      //  tested before removing the node, which must stay in the core bag
      unsigned long width = graph.get_neighbours(node).size();
      if(partial_degree!=0&&width>partial_degree) break;
      //the core of the current width is the graph before a wider node goes
      if(width>max_bag){
        stat << max_bag << "\t" << graph.number_nodes() <<"\t"\
          << graph.number_edges() << "\t" <<\
          (double)graph.number_nodes()/original_nodes << "\t" <<\
          (double)graph.number_edges()/original_edges << "\n";
        max_bag = width;
      }
      //removing the node from the graph and getting its neighbours
      boost::unordered_flat_set<unsigned long> neigh = graph.remove_node(node);
      //filling missing edges between the neighbours and recomputing statistics
      //  for relevant nodes in the graph (the neighbours, most of the time)
      graph.fill(neigh);
      strategy.recompute(neigh, graph);
      //adding the bag
      neigh.insert(node);
      bags.emplace_back(bag_id, neigh);
      bag_ids[node] = bag_id;
      bag_id++;
      if(bag_id%one==0){
        std::cout << std::string(progress.length(),'\b');
        std::stringstream ss_progress;
        ss_progress << (unsigned long)((bag_id*100)/original_nodes) << "% ";
        progress = ss_progress.str();
        std::cout << progress << std::flush;
      }
    }
    stat << max_bag << "\t" << graph.number_nodes() <<"\t"\
      << graph.number_edges() << "\t" <<\
      (double)graph.number_nodes()/original_nodes << "\t" <<\
      (double)graph.number_edges()/original_edges << "\n";
    //adding the remaining graph to the decomposition
    Bag bag = Bag(bag_id, graph.get_nodes());
    bags.push_back(bag);
    //the last bag can be empty, if the graph has no edges
    treewidth = graph.number_nodes()==0?max_bag:\
      std::max(max_bag,graph.number_nodes()-1);
    std::cout << std::string(progress.length(),'\b') << std::flush;
    std::cout << "100% " << std::flush;
    return treewidth;
  }

  //Computes the decomposition tree by choosing, for each bag, the neighbour
  //  that is closest in the permutation
  void build_tree(){
    for(unsigned long i=0;i<bags.size()-1;i++){
      std::vector<unsigned long> nodes = bags[i].get_nodes();
      unsigned long min_bag = bags.size()-1;
      for(unsigned long n=0;n<nodes.size();n++){
        if(bag_ids.find(nodes[n])!=bag_ids.end()&&bag_ids[nodes[n]]!=i)
          min_bag = std::min(bag_ids[nodes[n]], min_bag);
      }
      bags[i].set_parent(min_bag);
      bags[min_bag].add_to_children(i);
    }

    // Special semantics: a node is its own parent if it is the root
    bags[bags.size()-1].set_parent(bags.size()-1); 
  }
  
  //Returns a string cotaining the statistics about the decomposition process
  std::string get_stat(){
    return stat.str();
  }

  friend std::ostream& operator<<(std::ostream& out, TreeDecomposition& dec);
};

inline std::ostream& operator<<(std::ostream& out, TreeDecomposition& dec){
  out << dec.treewidth << "\n";
  out << dec.bags.size() << "\n";
  for(Bag& bag:dec.bags) out << bag;
  return out;
}

#endif /* TreeDecomposition_h */
