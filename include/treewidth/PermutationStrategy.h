#ifndef PermutationStrategy_h
#define PermutationStrategy_h

#include <utility>
#include <vector>

#include "Graph.h"
#include "NodeQueue.h"

//Class for computing the permutation
class PermutationStrategy{
protected:
  NodeQueue queue;

public:
  virtual ~PermutationStrategy() = default;

  //Clears any residual queue state. init_permutation() replaces it itself, but
  //it is also exposed for callers that need to reset the queue explicitly.
  void clear(){
    queue.clear();
  }

  //Computes the initial permutation for all nodes in the graph.
  //Replaces the whole queue: the same strategy instance is reused on
  //fresh/different graphs (e.g. Delta2D per node, and the shared strategy driving
  //both CE::con_edge and a base LowerBound inside LBN/LBN+). A previous call that
  //was not fully drained would otherwise leave stale entries that desync the
  //queue from this graph -- get_next() would return a node absent from it.
  virtual void init_permutation(Graph& graph){
    std::vector<NodeQueue::entry> entries;
    entries.reserve(graph.number_nodes());
    for(auto node:graph.get_nodes())
      entries.push_back({compute_statistic(node, graph, true), node,\
        graph.index_of(node)});
    queue.assign(std::move(entries));
  }

  unsigned long  emptyQ(){
    queue.pop();
    return queue.size();
  }
  
  //Recomputes the statistic and updates the queue for a subset of nodes
  virtual void recompute(const Graph::NodeList &nodes, Graph& graph){
    for(auto node:nodes)
      update(graph.index_of(node), compute_statistic(node, graph));
  }
  
  //Gets the nodes having the smallest value
  unsigned long get_next(){ return queue.pop(); }
  
  //Gets the nodes having the smallest value without deleting
  unsigned long get_next_wo_delete(){ return queue.top(); }

  //Gets the nodes having the second smallest value and delete it
  unsigned long get_second_next_delete(){ return queue.pop_second(); }

  //Gets the nodes having the second smallest value
  unsigned long get_second_next(){ return queue.top_second(); }

  unsigned long Q_siz(){return queue.size();}
  bool empty_but1() { return !(queue.size()>1); }
  bool empty() {return !(queue.size()>0);}
  
protected:
  //Changes the value of a node, given by its index, if it is in the queue
  void update(Graph::index_t index, unsigned long val){
    if(queue.contains(index)) queue.update(index, val);
  }

  //Computes the statistic for a node -- needs to be implemented by subclasses
  virtual unsigned long compute_statistic(unsigned long node, Graph& graph,\
                                          bool initial=false) = 0;
  
};

#endif /* PermutationStrategy_h */
