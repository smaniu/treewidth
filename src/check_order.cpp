//Checks the order written by profile_implicit: computes the degree of each node
//when it is eliminated by another algorithm, from the graph and the order alone
#include <algorithm>
#include <cstdint>
#include <exception>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "EliminationDegrees.h"
#include "GraphFile.h"

int main(int argc, const char * argv[]){
  const bool prefix = argc==4&&std::string(argv[1])=="--prefix";
  if(prefix){ ++argv; --argc; }
  if(argc!=3){
    std::cerr << "usage: check_order [--prefix] <graph_file> <order_file>" << std::endl;
    return 1;
  }
  try{
    GraphFile file_graph;
    if(!read_graph(argv[1], file_graph)) return 1;
    std::vector<std::pair<unsigned long, unsigned long>>& graph = file_graph.edges;
    const size_t isolated = file_graph.isolated.size();
    std::vector<unsigned long> ids = std::move(file_graph.isolated);
    ids.reserve(ids.size()+2*graph.size());
    for(const auto& e:graph){
      ids.push_back(e.first);
      ids.push_back(e.second);
    }
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    constexpr uint32_t none = ~uint32_t(0);
    if(ids.size()>=none){
      std::cerr << "error: too many nodes" << std::endl;
      return 1;
    }
    auto index = [&](unsigned long id){
      return size_t(std::lower_bound(ids.begin(), ids.end(), id)-ids.begin());
    };

    std::ifstream file(argv[2]);
    if(!file){
      std::cerr << "error: cannot open " << argv[2] << std::endl;
      return 1;
    }
    std::vector<uint32_t> position(ids.size(), none);
    std::vector<unsigned long> degrees;
    unsigned long node, degree, core_edges;
    //An elimination removes d edges and adds at most d choose 2.
    //This rules out impossible counts without materializing the fill.
    //Initially, each edge can account for at most two non-isolated nodes.
    uint64_t min_edges = (ids.size()-isolated+1)/2, max_edges = graph.size();
    std::string line;
    while(std::getline(file, line)){
      if(!read_row(line, {&node, &degree, &core_edges})){
        std::cerr << "error: " << argv[2] << ", line " << degrees.size()+1
                  << " is not an elimination: node <TAB> degree <TAB> core_edges\n";
        return 1;
      }
      const size_t i = index(node);
      if(i==ids.size()||ids[i]!=node||position[i]!=none){
        std::cerr << "error: " << argv[2] << ", line " << degrees.size()+1\
          << ": node " << node << " is not in the graph, or is repeated"\
          << std::endl;
        return 1;
      }
      const uint64_t remaining = ids.size()-degrees.size();
      if(core_edges>remaining*(remaining-1)/2){
        std::cerr << "error: " << argv[2] << ", line " << degrees.size()+1
                  << " has too many edges for the remaining nodes\n";
        return 1;
      }
      if(degree>=remaining||degree>core_edges||core_edges<min_edges||core_edges>max_edges){
        std::cerr << "error: " << argv[2] << ", line " << degrees.size()+1
                  << " has an impossible degree or edge count\n";
        return 1;
      }
      min_edges = core_edges-degree;
      const uint64_t d = degree;
      max_edges = min_edges+(d>1 ? d*(d-1)/2 : 0);
      position[i] = degrees.size();
      degrees.push_back(degree);
    }
    if(file.bad()||!file.eof()||degrees.empty()){
      std::cerr << "error: " << argv[2] << ", line " << degrees.size()+1\
        << " is not an elimination: node <TAB> degree <TAB> core_edges"\
        << std::endl;
      return 1;
    }
    //The writer stops when the remaining nodes fit in its last bag.
    if(!prefix&&ids.size()-degrees.size()>*std::max_element(degrees.begin(), degrees.end())){
      std::cerr << "error: incomplete order in " << argv[2]
                << " (use --prefix to check a partial order)\n";
      return 1;
    }
    //the nodes left at the end come last, in any order: the degrees of the
    //others do not depend on it
    uint32_t next = degrees.size();
    for(auto& p:position) if(p==none) p = next++;

    std::vector<std::pair<uint32_t, uint32_t>> edges;
    edges.reserve(graph.size());
    for(const auto& e:graph){
      const uint32_t a = position[index(e.first)], b = position[index(e.second)];
      edges.emplace_back(std::min(a, b), std::max(a, b));
    }
    graph = {};
    const std::vector<int64_t> expected = elimination_degrees(ids.size(), edges);
    size_t different = 0;
    int64_t width = int64_t(ids.size()-degrees.size())-1;
    for(size_t i=0;i<degrees.size();i++){
      width = std::max(width, expected[i]);
      if(expected[i]==int64_t(degrees[i])) continue;
      if(different++==0)
        std::cerr << "error: " << argv[2] << ", line " << i+1 << ": degree "\
          << degrees[i] << " instead of " << expected[i] << std::endl;
    }
    std::cout << degrees.size() << " eliminations, "\
      << ids.size()-degrees.size() << " nodes left, upper bound " << width\
      << ", " << different << " different degrees" << std::endl;
    return different==0?0:1;
  }
  catch(const std::exception& e){
    std::cerr << "error: " << e.what() << std::endl;
    return 1;
  }
}
