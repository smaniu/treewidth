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
  typedef Graph::index_t index_t;
  static constexpr index_t no_bag = ~index_t(0);
  //the nodes of all bags one after the other, by their index in the graph; the
  //first node of each bag is the eliminated one, except for the last bag
  std::vector<index_t> bag_nodes;
  std::vector<unsigned long> bag_ends;
  //for each node of the graph: its id, and the bag for which it is eliminated
  std::vector<unsigned long> node_ids;
  std::vector<index_t> node_bags;
  //the tree: the parent of each bag, and the children of all bags one after the
  //other
  std::vector<index_t> parents;
  std::vector<index_t> children;
  std::vector<unsigned long> children_ends;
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

    bag_nodes.clear();
    bag_ends.clear();
    parents.clear();
    node_bags.assign(graph.number_indices(), no_bag);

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
      unsigned long width = graph.degree(node);
      if(partial_degree!=0&&width>partial_degree) break;
      //the core of the current width is the graph before a wider node goes
      if(width>max_bag){
        stat << max_bag << "\t" << graph.number_nodes() <<"\t"\
          << graph.number_edges() << "\t" <<\
          (double)graph.number_nodes()/original_nodes << "\t" <<\
          (double)graph.number_edges()/original_edges << "\n";
        max_bag = width;
      }
      index_t index = graph.index_of(node);
      //removing the node from the graph, getting its neighbours, and filling the
      //  missing edges between them; then recomputing statistics for relevant
      //  nodes in the graph (the neighbours, most of the time)
      const Graph::NodeList& neigh = graph.eliminate(node);
      strategy.recompute(neigh, graph);
      //adding the bag
      bag_nodes.push_back(index);
      bag_nodes.insert(bag_nodes.end(), neigh.get_indices().begin(),\
                       neigh.get_indices().end());
      bag_ends.push_back(bag_nodes.size());
      node_bags[index] = bag_id;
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
    for(index_t i=0;i<graph.number_indices();i++)
      if(graph.has_index(i)) bag_nodes.push_back(i);
    bag_ends.push_back(bag_nodes.size());
    node_ids = graph.get_ids();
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
    index_t last = bag_ends.size()-1;
    parents.assign(bag_ends.size(), last);
    children_ends.assign(bag_ends.size(), 0);
    for(index_t i=0;i<last;i++){
      //the nodes without a bag are in the last one, and no_bag is larger
      for(unsigned long n=bag_begin(i)+1;n<bag_ends[i];n++)
        parents[i] = std::min(parents[i], node_bags[bag_nodes[n]]);
      children_ends[parents[i]]++;
    }
    // Special semantics: a node is its own parent if it is the root
    //grouping the children by parent: each end starts as the beginning of the
    //  group, and moves by one for each child
    unsigned long begin = 0;
    for(unsigned long& end:children_ends){
      unsigned long number = end;
      end = begin;
      begin += number;
    }
    children.resize(last);
    for(index_t i=0;i<last;i++) children[children_ends[parents[i]]++] = i;
  }
  
  //Returns a string cotaining the statistics about the decomposition process
  std::string get_stat(){
    return stat.str();
  }

  friend std::ostream& operator<<(std::ostream& out,\
                                  const TreeDecomposition& dec);

private:
  unsigned long bag_begin(unsigned long i) const{
    return i==0?0:bag_ends[i-1];
  }

  Bag get_bag(unsigned long i) const{
    std::vector<unsigned long> nodes;
    nodes.reserve(bag_ends[i]-bag_begin(i));
    for(unsigned long n=bag_begin(i);n<bag_ends[i];n++)
      nodes.push_back(node_ids[bag_nodes[n]]);
    Bag bag(i, nodes);
    if(parents.empty()) return bag;
    bag.set_parent(parents[i]);
    for(unsigned long c=i==0?0:children_ends[i-1];c<children_ends[i];c++)
      bag.add_to_children(children[c]);
    return bag;
  }
};

inline std::ostream& operator<<(std::ostream& out,\
                                const TreeDecomposition& dec){
  out << dec.treewidth << "\n";
  out << dec.bag_ends.size() << "\n";
  for(unsigned long i=0;i<dec.bag_ends.size();i++) out << dec.get_bag(i);
  return out;
}

#endif /* TreeDecomposition_h */
