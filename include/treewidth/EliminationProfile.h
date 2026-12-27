#ifndef EliminationProfile_h
#define EliminationProfile_h

#include <algorithm>
#include <cassert>
#include <ostream>
#include <vector>

#include "PermutationStrategy.h"
#include "Graph.h"

//State of the partial decomposition of a given width: what is left (the core)
//and what has been eliminated (the fringe)
struct ProfilePoint{
  unsigned long width;
  //edges of the core, including the fill edges added by the elimination
  unsigned long core_edges;
  unsigned long core_nodes;
  //height of the elimination forest of the fringe; this is an upper bound on
  //its tree-depth, and can be very loose on long chains
  unsigned long fringe_height;
  //connected components of the fringe in the original graph
  unsigned long fringe_components;
  unsigned long largest_component;
};

//Class computing, in a single greedy elimination, the core left by the partial
//decomposition of every width. A point is stored for each width at which the
//core changes: a width between two points has the core of the smaller one.
//Same elimination as TreeDecomposition, but the bags are not kept.
class EliminationProfile{
private:
  Graph& graph;
  PermutationStrategy& strategy;
  std::vector<ProfilePoint> points;
  unsigned long original_edges = 0;
  unsigned long original_nodes = 0;
  unsigned long treewidth = 0;
  //The components of the fringe. Each one is a tree of eliminated nodes (a
  //union-find structure), whose root is the last one eliminated and has the size
  //and the height of the component. Two nodes are in the same component if they
  //are connected in the original graph, so that its edges are enough, and the
  //fill edges are not stored
  typedef Graph::index_t index_t;
  struct fringe_node{
    index_t parent;
    //0 if the node is not eliminated, or if the component has been counted
    index_t size;
    index_t height;
  };
  std::vector<fringe_node> fringe;
  std::vector<unsigned long> original_ends;
  std::vector<index_t> original_neighbours;

  index_t find_root(index_t i){
    while(fringe[i].parent!=i){
      fringe[i].parent = fringe[fringe[i].parent].parent;
      i = fringe[i].parent;
    }
    return i;
  }

  //Calls f with the root of each component being next to a node, only once
  //if f sets its size to 0
  template<class F>
  void for_each_component(index_t i, F f){
    for(unsigned long n=i==0?0:original_ends[i-1];n<original_ends[i];n++){
      index_t neighbour = original_neighbours[n];
      if(fringe[neighbour].parent==not_eliminated) continue;
      fringe_node& root = fringe[find_root(neighbour)];
      if(root.size!=0) f(root);
    }
  }

  static constexpr index_t not_eliminated = ~index_t(0);
public:
  EliminationProfile(Graph& gr, PermutationStrategy& str):\
    graph(gr), strategy(str) {}

  //Eliminates the whole graph (which is destroyed) and returns the upper bound
  //on the treewidth, the same as TreeDecomposition::decompose()
  unsigned long compute(){
    points.clear();
    treewidth = 0;
    original_nodes = graph.number_nodes();
    original_edges = graph.number_edges();
    if(original_nodes==0) return 0;
    fringe.assign(graph.number_indices(), {not_eliminated, 0, 0});
    original_ends.clear();
    original_neighbours.clear();
    original_neighbours.reserve(2*original_edges);
    for(index_t i=0;i<graph.number_indices();i++){
      if(graph.has_index(i))
        graph.for_each_neighbour_index(graph.get_ids()[i], [&](index_t n){
          original_neighbours.push_back(n);
        });
      original_ends.push_back(original_neighbours.size());
    }
    strategy.init_permutation(graph);
    unsigned long max_width = 0;
    unsigned long height = 0, num_components = 0, largest = 0;
    while(max_width<graph.number_nodes()&&!strategy.empty()){
      unsigned long node = strategy.get_next();
      unsigned long width = graph.degree(node);
      //the core of the current width is the graph before a wider node goes
      if(width>max_width){
        points.push_back({max_width, graph.number_edges(),\
          graph.number_nodes(), height, num_components, largest});
        max_width = width;
      }
      index_t index = graph.index_of(node);
      strategy.recompute(graph.eliminate(node), graph);
      //the node joins the components it is a neighbour of
      //its size is 0 until the end, for its component not to be counted
      fringe_node joined = {index, 1, 1};
      fringe[index].parent = index;
      for_each_component(index, [&](fringe_node& root){
        joined.size += root.size;
        joined.height = std::max(joined.height, root.height+1);
        root.size = 0;
        root.parent = index;
        num_components--;
      });
      fringe[index] = joined;
      num_components++;
      height = std::max<unsigned long>(height, joined.height);
      largest = std::max<unsigned long>(largest, joined.size);
    }
    //what remains fits in one bag: at this width the core is empty and the
    //fringe is the whole graph. The remaining nodes are not eliminated one by
    //one (they can be many, and dense); each of their connected components is
    //taken as a chain, so that the height of this last point is only an upper
    //bound on the height of the elimination forest
    treewidth = max_width;
    std::vector<char> visited(graph.number_indices(), 0);
    for(index_t start=0;start<graph.number_indices();start++){
      if(!graph.has_index(start)||visited[start]) continue;
      visited[start] = 1;
      std::vector<index_t> chain(1, start);
      unsigned long size = 0, below = 0;
      for(unsigned long i=0;i<chain.size();i++){
        graph.for_each_neighbour_index(graph.get_ids()[chain[i]], [&](index_t n){
          if(visited[n]) return;
          visited[n] = 1;
          chain.push_back(n);
        });
        for_each_component(chain[i], [&](fringe_node& root){
          size += root.size;
          below = std::max<unsigned long>(below, root.height);
          root.size = 0;
          num_components--;
        });
      }
      num_components++;
      height = std::max(height, below+chain.size());
      largest = std::max(largest, size+chain.size());
    }
    points.push_back({treewidth, 0, 0, height, num_components, largest});
    return treewidth;
  }

  const std::vector<ProfilePoint>& get_points() const{
    return points;
  }

  //The point whose core has the fewest edges, among the non-empty cores; needs
  //a profile computed on a graph having at least one edge
  const ProfilePoint& smallest_core() const{
    assert(points.size()>1);
    return *std::min_element(points.begin(), points.end()-1,\
      [](const ProfilePoint& a, const ProfilePoint& b){
        return a.core_edges<b.core_edges;
      });
  }

  double edge_ratio(const ProfilePoint& p) const{
    return original_edges==0?0:(double)p.core_edges/original_edges;
  }

  double node_ratio(const ProfilePoint& p) const{
    return original_nodes==0?0:(double)p.core_nodes/original_nodes;
  }

  friend std::ostream& operator<<(std::ostream& out,\
                                  const EliminationProfile& profile);
};

inline std::ostream& operator<<(std::ostream& out,\
                                const EliminationProfile& profile){
  out << "width\tcore_edges\tcore_edges_ratio\tcore_nodes\tcore_nodes_ratio"\
    << "\tfringe_height\tfringe_components\tlargest_component\n";
  for(const auto& p:profile.points)
    out << p.width << "\t" << p.core_edges << "\t" << profile.edge_ratio(p)\
      << "\t" << p.core_nodes << "\t" << profile.node_ratio(p) << "\t"\
      << p.fringe_height << "\t" << p.fringe_components << "\t"\
      << p.largest_component << "\n";
  return out;
}

#endif /* EliminationProfile_h */
