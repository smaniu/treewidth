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
  //one component of the fringe, identified by its last eliminated node
  struct component{
    unsigned long size;
    unsigned long height;
    bool merged;
  };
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
    strategy.init_permutation(graph);
    std::vector<component> components;
    components.reserve(original_nodes);
    //for each core node, the components having it as a neighbour
    boost::unordered_flat_map<unsigned long, std::vector<unsigned long>> attached;
    unsigned long max_width = 0;
    unsigned long height = 0, num_components = 0, largest = 0;
    while(max_width<graph.number_nodes()&&!strategy.empty()){
      unsigned long node = strategy.get_next();
      unsigned long width = graph.get_neighbours(node).size();
      //the core of the current width is the graph before a wider node goes
      if(width>max_width){
        points.push_back({max_width, graph.number_edges(),\
          graph.number_nodes(), height, num_components, largest});
        max_width = width;
      }
      boost::unordered_flat_set<unsigned long> neigh = graph.remove_node(node);
      //the node joins the components it is a neighbour of
      component comp = {1, 1, false};
      auto it = attached.find(node);
      if(it!=attached.end()){
        for(auto id:it->second){
          if(components[id].merged) continue;
          components[id].merged = true;
          comp.size += components[id].size;
          comp.height = std::max(comp.height, components[id].height+1);
          num_components--;
        }
        attached.erase(it);
      }
      for(auto n:neigh) attached[n].push_back(components.size());
      components.push_back(comp);
      num_components++;
      height = std::max(height, comp.height);
      largest = std::max(largest, comp.size);
      graph.fill(neigh);
      strategy.recompute(neigh, graph);
    }
    //what remains fits in one bag: at this width the core is empty and the
    //fringe is the whole graph. The remaining nodes are not eliminated one by
    //one (they can be many, and dense); each of their connected components is
    //taken as a chain, so that the height of this last point is only an upper
    //bound on the height of the elimination forest
    treewidth = max_width;
    boost::unordered_flat_set<unsigned long> visited;
    for(auto start:graph.get_nodes()){
      if(!visited.insert(start).second) continue;
      std::vector<unsigned long> chain(1, start);
      unsigned long size = 0, below = 0;
      for(unsigned long i=0;i<chain.size();i++){
        for(auto n:graph.get_neighbours(chain[i]))
          if(visited.insert(n).second) chain.push_back(n);
        for(auto id:attached[chain[i]]){
          if(components[id].merged) continue;
          components[id].merged = true;
          size += components[id].size;
          below = std::max(below, components[id].height);
          num_components--;
        }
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
