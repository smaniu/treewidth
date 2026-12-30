#ifndef TreeDecomposition_h
#define TreeDecomposition_h

#include <charconv>
#include <numeric>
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
  //Graph indices of the nodes in each bag, concatenated. Each elimination
  //bag starts with the eliminated node. A final bag holds any remaining nodes.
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
  
  //Mutates the graph and returns the width of the decomposition. A positive
  //partial_degree stops elimination before a node's degree exceeds that budget.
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
    //Stop once the remaining nodes fit in a bag of the current width,
    //or when the next elimination would exceed the partial degree limit.
    while(max_bag<graph.number_nodes()&&!strategy.empty()){
      //getting the next node
      unsigned long node = strategy.get_next();
      //we stop as soon as we find a bigger bag, in case of partial decomposition;
      //  tested before removing the node, which must stay in the core bag
      unsigned long width = graph.degree(node);
      if(partial_degree!=0&&width>partial_degree) break;
      //the core of the current width is the graph before a wider node goes
      if(width>max_bag){
        add_stat(max_bag, original_nodes, original_edges);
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
    add_stat(max_bag, original_nodes, original_edges);
    //adding the remaining graph to the decomposition
    for(index_t i=0;i<graph.number_indices();i++)
      if(graph.has_index(i)) bag_nodes.push_back(i);
    if(graph.number_nodes()>0||bag_ends.empty())
      bag_ends.push_back(bag_nodes.size());
    node_ids = graph.get_ids();
    treewidth = graph.number_nodes()==0?max_bag:\
      std::max(max_bag,graph.number_nodes()-1);
    std::cout << std::string(progress.length(),'\b') << std::flush;
    std::cout << "100% " << std::flush;
    return treewidth;
  }

  //After decompose(), link each elimination bag to the bag of its
  //earliest-eliminated neighbour. Use the last bag if none was eliminated.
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
    //The last bag is the root and is its own parent.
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
  
  //Returns the statistics recorded during decomposition.
  std::string get_stat(){
    return stat.str();
  }

  //Writes a PACE decomposition (.td) after decompose() and build_tree().
  //Use a fresh graph for decompose(), since all its assigned IDs are exported.
  //Vertices are numbered from 1 in increasing ID order. If any ID changes,
  //comments map the new numbers back to the original IDs.
  void write_pace(std::ostream& out) const{
    std::vector<index_t> order(node_ids.size()), numbers(node_ids.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](index_t a, index_t b){
      return node_ids[a]<node_ids[b];
    });
    std::string text;
    auto add = [&](unsigned long number){
      char digits[24];
      text.append(digits, std::to_chars(digits, digits+24, number).ptr);
    };
    auto end_line = [&](){
      text.push_back('\n');
      if(text.size()<(1u<<16)) return;
      out.write(text.data(), text.size());
      text.clear();
    };
    bool same = true;
    for(index_t i=0;i<order.size();i++){
      numbers[order[i]] = i+1;
      same = same&&node_ids[order[i]]==i+1ul;
    }
    if(!same)
      for(index_t i=0;i<order.size();i++){
        text += "c vertex ";
        add(i+1ul);
        text += " is ";
        add(node_ids[order[i]]);
        end_line();
      }
    unsigned long largest = 0;
    for(unsigned long i=0;i<bag_ends.size();i++)
      largest = std::max(largest, bag_ends[i]-bag_begin(i));
    text += "s td ";
    add(bag_ends.size());
    text.push_back(' ');
    add(largest);
    text.push_back(' ');
    add(node_ids.size());
    end_line();
    for(unsigned long i=0;i<bag_ends.size();i++){
      text += "b ";
      add(i+1);
      for(unsigned long n=bag_begin(i);n<bag_ends[i];n++){
        text.push_back(' ');
        add(numbers[bag_nodes[n]]);
      }
      end_line();
    }
    //Write one tree edge per bag, omitting the root's self-parent.
    for(unsigned long i=0;i+1<parents.size();i++){
      add(i+1);
      text.push_back(' ');
      add(parents[i]+1ul);
      end_line();
    }
    out.write(text.data(), text.size());
  }

  friend std::ostream& operator<<(std::ostream& out,\
                                  const TreeDecomposition& dec);

private:
  //Records core counts and fractions of the original graph at this width.
  void add_stat(unsigned long width, double original_nodes, double original_edges){
    auto ratio = [](double part, double whole){ return whole==0?0:part/whole; };
    stat << width << "\t" << graph.number_nodes() << "\t"\
      << graph.number_edges() << "\t"\
      << ratio(graph.number_nodes(), original_nodes) << "\t"\
      << ratio(graph.number_edges(), original_edges) << "\n";
  }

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
