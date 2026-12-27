#include <iostream>
#include <fstream>
#include <sstream>
#include <memory>

#include "common.h"
#include "Graph.h"

//Strategies and decompositions
#include "PermutationStrategy.h"
#include "DegreePermutationStrategy.h"
#include "FillInPermutationStrategy.h"
#include "DegreeFillInPermutationStrategy.h"
#include "MCSPermutationStrategy.h"
#include "TreeDecomposition.h"
#include "EliminationProfile.h"

//Lower Bounds
#include "LowerBound.h"
#include "LowerBoundMMD.h"
#include "Delta2D.h"
#include "CE.h"

//Meta lower bounds
#include "MetaLowerBoundHeuristic.h"
#include "LBN.h"
#include "LBNPlus.h"

//Loads the graph from the file; returns false, after printing the reason, if
//the file cannot be read entirely as a list of edges
bool load_graph(const std::string& file_name, Graph& graph){
  std::ifstream file(file_name);
  if(!file){
    std::cerr << std::endl << "error: cannot open " << file_name << std::endl;
    return false;
  }
  unsigned long src, tgt, edges = 0;
  bool complete = true;
  while(file >> src){
    if(!(file >> tgt)){
      complete = false;
      break;
    }
    if(src!=tgt) graph.add_edge(src, tgt);
    edges++;
  }
  //reading has to stop at the end of the file, and not at something that is
  //not a node or in the middle of an edge
  if(!complete||!file.eof()){
    std::cerr << std::endl << "error: cannot read " << file_name <<\
      " after edge " << edges << ", expected: node1 <TAB> node2" << std::endl;
    return false;
  }
  return true;
}

//Checks that a numeric argument is a valid index in a list of choices
bool check_choice(const std::string& name, int value, size_t choices){
  if(value>=0&&(size_t)value<choices) return true;
  std::cerr << "error: " << name << " has to be between 0 and " <<\
    choices-1 << std::endl;
  return false;
}

int lower(int argc, const char * argv[]){
  std::string file_name_graph(argv[2]);
  std::stringstream ss, ss_stat;
  timestamp_t t0, t1;
  double time_sec;
  int meta = 0;
  int lb = 0;
  if(argc>3)
    lb = atoi(argv[3]);
  if(argc>4)
    meta = atoi(argv[4]);
  ss << file_name_graph << "." << meta << "." << lb << "." << ".lb";
  Graph graph;
  //strategy
  std::unique_ptr<PermutationStrategy> strategy(new DegreePermutationStrategy());
  //lower bounds estimators
  std::vector<std::unique_ptr<LowerBound>> bounds;
  bounds.push_back(std::unique_ptr<LowerBound>\
                   (new LowerBoundMMD(graph, *strategy)));
  bounds.push_back(std::unique_ptr<LowerBound>\
                   (new LowerBoundMMDPlus(graph, *strategy)));
  bounds.push_back(std::unique_ptr<LowerBound>\
                   (new Delta2D(graph, *strategy)));
  if(!check_choice("lb", lb, bounds.size())) return 1;
  //meta lower bound estimators
  std::vector<std::unique_ptr<MetaLowerBoundHeuristic>> metas;
  metas.push_back(std::unique_ptr<MetaLowerBoundHeuristic>\
                 (new LBN(graph, *bounds[lb])));
  metas.push_back(std::unique_ptr<MetaLowerBoundHeuristic>\
                  (new LBNPlus(graph, *bounds[lb])));
  if(!check_choice("meta", meta, metas.size()+1)) return 1;
  
  std::cout << "loading graph..." << std::flush;
  t0 = get_timestamp();
  if(!load_graph(file_name_graph, graph)) return 1;
  std::ofstream filestat(ss.str());
  t1 = get_timestamp();
  time_sec = (t1-t0)/(1000.0L*1000.0L);
  std::cout << " done in " << time_sec << " sec."<< std::endl;
  std::cout << "graph: " << graph.number_nodes() << " nodes " <<\
  graph.number_edges() << " edges" << std::endl;
  std::cout << "lower bound..."  << std::flush;
  t0 = get_timestamp();
  unsigned long lower = 0;
  if(meta==0){
    lower = bounds[lb]->estimate();
  }
  else{
    lower = metas[meta-1]->estimate();
  }
  t1 = get_timestamp();
  time_sec = (t1-t0)/(1000.0L*1000.0L);
  std::cout << " done in " << time_sec << " sec."<< std::endl;
  std::cout << "lower bound " << lower << std::endl;
  filestat << lower << "\t" << time_sec << std::endl;
  filestat.close();
  return 0;
}

//The elimination strategies, indexed by the <method> argument
std::vector<std::unique_ptr<PermutationStrategy>> get_strategies(){
  std::vector<std::unique_ptr<PermutationStrategy>> strategies;
  strategies.push_back(std::unique_ptr<PermutationStrategy>
                       (new DegreePermutationStrategy()));
  strategies.push_back(std::unique_ptr<PermutationStrategy>
                       (new FillInPermutationStrategy()));
  strategies.push_back(std::unique_ptr<PermutationStrategy>
                       (new DegreeFillInPermutationStrategy()));
  strategies.push_back(std::unique_ptr<PermutationStrategy>
                       (new MCSPermutationStrategy()));
  return strategies;
}

int upper(int argc, const char * argv[]){
  std::string file_name_graph(argv[2]);
  std::stringstream ss, ss_stat;
  timestamp_t t0, t1;
  double time_sec;
  int str = 0;
  int part = 0;
  if(argc>3)
    str = atoi(argv[3]);
  if(argc>4)
    part = atoi(argv[4]);
  ss << file_name_graph << "." << str << "." << part << ".dec";
  ss_stat << file_name_graph << "." << str << "." << part << ".stat";
  Graph graph;
  std::vector<std::unique_ptr<PermutationStrategy>> strategies = get_strategies();
  if(!check_choice("method", str, strategies.size())) return 1;
  std::cout << "loading graph..." << std::flush;
  t0 = get_timestamp();
  if(!load_graph(file_name_graph, graph)) return 1;
  std::ofstream filestat(ss_stat.str());
  t1 = get_timestamp();
  time_sec = (t1-t0)/(1000.0L*1000.0L);
  std::cout << " done in " << time_sec << " sec."<< std::endl;
  std::cout << "graph: " << graph.number_nodes() << " nodes " <<\
  graph.number_edges() << " edges" << std::endl;
  TreeDecomposition decomposition(graph, *strategies[str]);
  std::cout << "upper bound..."  << std::flush;
  t0 = get_timestamp();
  unsigned long upper = decomposition.decompose(part);
  t1 = get_timestamp();
  time_sec = (t1-t0)/(1000.0L*1000.0L);
  std::cout << " done in " << time_sec << " sec."<< std::endl;
  std::cout << "upper bound " << upper << std::endl;
  filestat << upper << "\t";
  filestat << time_sec << "\t";
  std::cout << "building tree..."  << std::flush;
  t0 = get_timestamp();
  decomposition.build_tree();
  t1 = get_timestamp();
  time_sec = (t1-t0)/(1000.0L*1000.0L);
  std::cout << " done in " << time_sec << " sec."<< std::endl;
  filestat << time_sec << std::endl;
  std::cout << "writing decomposition..." << std::flush;
  t0 = get_timestamp();
  std::ofstream filedec(ss.str());
  filedec << decomposition;
  filedec.close();
  filestat << decomposition.get_stat();
  filestat.close();
  t1 = get_timestamp();
  time_sec = (t1-t0)/(1000.0L*1000.0L);
  std::cout << " done in " << time_sec << " sec."<< std::endl;
  return 0;
}

int profile(int argc, const char * argv[]){
  std::string file_name_graph(argv[2]);
  std::stringstream ss;
  timestamp_t t0, t1;
  double time_sec;
  int str = 0;
  if(argc>3)
    str = atoi(argv[3]);
  ss << file_name_graph << "." << str << ".profile";
  Graph graph;
  std::vector<std::unique_ptr<PermutationStrategy>> strategies = get_strategies();
  if(!check_choice("method", str, strategies.size())) return 1;
  std::cout << "loading graph..." << std::flush;
  t0 = get_timestamp();
  if(!load_graph(file_name_graph, graph)) return 1;
  t1 = get_timestamp();
  time_sec = (t1-t0)/(1000.0L*1000.0L);
  std::cout << " done in " << time_sec << " sec."<< std::endl;
  std::cout << "graph: " << graph.number_nodes() << " nodes " <<\
  graph.number_edges() << " edges" << std::endl;
  if(graph.number_nodes()==0){
    std::cerr << "error: no edges in " << file_name_graph << std::endl;
    return 1;
  }
  //opened before the computation, which can be long
  std::ofstream fileprofile(ss.str());
  if(!fileprofile){
    std::cerr << "error: cannot write " << ss.str() << std::endl;
    return 1;
  }
  EliminationProfile elimination(graph, *strategies[str]);
  std::cout << "profile..."  << std::flush;
  t0 = get_timestamp();
  unsigned long upper = elimination.compute();
  t1 = get_timestamp();
  time_sec = (t1-t0)/(1000.0L*1000.0L);
  std::cout << " done in " << time_sec << " sec."<< std::endl;
  fileprofile << elimination;
  fileprofile.close();
  if(!fileprofile)
    std::cerr << "error: cannot write " << ss.str() << std::endl;
  const ProfilePoint& best = elimination.smallest_core();
  std::cout << "smallest core: " << best.core_edges << " edges (" <<\
    elimination.edge_ratio(best) << " of the graph, fill included), " <<\
    best.core_nodes << " nodes (" << elimination.node_ratio(best) <<\
    "), at width " << best.width << std::endl;
  std::cout << "upper bound " << upper << std::endl;
  return fileprofile?0:1;
}

int main(int argc, const char * argv[]) {
  std::string first_arg(argv[1]);
  if(first_arg=="--upper") return upper(argc, argv);
  else if(first_arg=="--lower") return lower(argc, argv);
  else if(first_arg=="--profile") return profile(argc, argv);
}
