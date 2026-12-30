#include <exception>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <memory>
#include <utility>
#include <vector>

#include "common.h"
#include "Graph.h"
#include "GraphFile.h"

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

//Loads the graph from the file, with its isolated nodes; returns false, after
//printing the reason, if the file is not valid
bool load_graph(const std::string& file_name, Graph& graph){
  GraphFile file;
  if(!read_graph(file_name, file)) return false;
  graph.add_edges(file.edges);
  for(unsigned long node:file.isolated) graph.add_node(node);
  return true;
}

//Reads the optional numeric argument at a position, which has to be lower than
//the number of choices, if there is one; returns false after printing the reason
bool read_argument(int argc, const char * argv[], int position,\
                   const std::string& name, unsigned long& value,\
                   unsigned long choices=0){
  if(argc<=position) return true;
  std::string text(argv[position]);
  const char* pos = text.data();
  const char* end = pos+text.size();
  if(read_number(pos, end, value)&&pos==end&&(choices==0||value<choices))
    return true;
  std::cerr << "error: " << name << " has to be ";
  if(choices==0) std::cerr << "a non-negative number";
  else std::cerr << "a number between 0 and " << choices-1;
  std::cerr << ", not " << text << std::endl;
  return false;
}

int lower(int argc, const char * argv[]){
  std::string file_name_graph(argv[2]);
  std::stringstream ss, ss_stat;
  timestamp_t t0, t1;
  double time_sec;
  unsigned long meta = 0;
  unsigned long lb = 0;
  if(!read_argument(argc, argv, 3, "lb", lb, 3)) return 1;
  if(!read_argument(argc, argv, 4, "meta", meta, 3)) return 1;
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
  //meta lower bound estimators
  std::vector<std::unique_ptr<MetaLowerBoundHeuristic>> metas;
  metas.push_back(std::unique_ptr<MetaLowerBoundHeuristic>\
                 (new LBN(graph, *bounds[lb])));
  metas.push_back(std::unique_ptr<MetaLowerBoundHeuristic>\
                  (new LBNPlus(graph, *bounds[lb])));
  
  std::cout << "loading graph..." << std::flush;
  t0 = get_timestamp();
  if(!load_graph(file_name_graph, graph)) return 1;
  if(!distinct_files({file_name_graph, ss.str()})) return 1;
  std::ofstream filestat(ss.str());
  if(!check_output(filestat, ss.str())) return 1;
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
  return check_output(filestat, ss.str())?0:1;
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

//Computes an upper bound and writes a .td or .dec decomposition and .stat.
int upper(int argc, const char * argv[], bool pace){
  std::string file_name_graph(argv[2]);
  std::stringstream ss, ss_stat;
  timestamp_t t0, t1;
  double time_sec;
  unsigned long str = 0;
  unsigned long part = 0;
  std::vector<std::unique_ptr<PermutationStrategy>> strategies = get_strategies();
  if(!read_argument(argc, argv, 3, "method", str, strategies.size())) return 1;
  if(!read_argument(argc, argv, 4, "partial_degree", part)) return 1;
  ss << file_name_graph << "." << str << "." << part << (pace?".td":".dec");
  ss_stat << file_name_graph << "." << str << "." << part << ".stat";
  Graph graph;
  std::cout << "loading graph..." << std::flush;
  t0 = get_timestamp();
  if(!load_graph(file_name_graph, graph)) return 1;
  if(!distinct_files({file_name_graph, ss_stat.str(), ss.str()})) return 1;
  //opened before the computation, which can be long
  std::ofstream filestat(ss_stat.str());
  if(!check_output(filestat, ss_stat.str())) return 1;
  std::ofstream filedec(ss.str());
  if(!check_output(filedec, ss.str())) return 1;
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
  if(pace) decomposition.write_pace(filedec);
  else filedec << decomposition;
  filedec.close();
  if(!check_output(filedec, ss.str())) return 1;
  filestat << decomposition.get_stat();
  filestat.close();
  if(!check_output(filestat, ss_stat.str())) return 1;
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
  unsigned long str = 0;
  std::vector<std::unique_ptr<PermutationStrategy>> strategies = get_strategies();
  if(!read_argument(argc, argv, 3, "method", str, strategies.size())) return 1;
  ss << file_name_graph << "." << str << ".profile";
  Graph graph;
  std::cout << "loading graph..." << std::flush;
  t0 = get_timestamp();
  if(!load_graph(file_name_graph, graph)) return 1;
  if(!distinct_files({file_name_graph, ss.str()})) return 1;
  t1 = get_timestamp();
  time_sec = (t1-t0)/(1000.0L*1000.0L);
  std::cout << " done in " << time_sec << " sec."<< std::endl;
  std::cout << "graph: " << graph.number_nodes() << " nodes " <<\
  graph.number_edges() << " edges" << std::endl;
  //opened before the computation, which can be long
  std::ofstream fileprofile(ss.str());
  if(!check_output(fileprofile, ss.str())) return 1;
  EliminationProfile elimination(graph, *strategies[str]);
  std::cout << "profile..."  << std::flush;
  t0 = get_timestamp();
  unsigned long upper = elimination.compute();
  t1 = get_timestamp();
  time_sec = (t1-t0)/(1000.0L*1000.0L);
  std::cout << " done in " << time_sec << " sec."<< std::endl;
  fileprofile << elimination;
  fileprofile.close();
  bool written = check_output(fileprofile, ss.str());
  if(elimination.get_points().size()>1){
    const ProfilePoint& best = elimination.smallest_core();
    std::cout << "smallest core: " << best.core_edges << " edges (" <<\
      elimination.edge_ratio(best) << " of the graph, fill included), " <<\
      best.core_nodes << " nodes (" << elimination.node_ratio(best) <<\
      "), at width " << best.width << std::endl;
  }
  else std::cout << "no edges: the core is empty at width 0" << std::endl;
  std::cout << "upper bound " << upper << std::endl;
  return written?0:1;
}

int usage(){
  std::cerr << "usage: treedecomp --upper [--td] <graph_file> [<method> [<partial_degree>]]\n"\
    << "       treedecomp --lower <graph_file> [<lb> [<meta>]]\n"\
    << "       treedecomp --profile <graph_file> [<method>]" << std::endl;
  return 1;
}

int main(int argc, const char * argv[]) {
  if(argc<3) return usage();
  const std::string first_arg(argv[1]);
  //Shift past --td so upper() can read the usual positional arguments.
  const bool pace = argc>3&&first_arg=="--upper"&&std::string(argv[2])=="--td";
  if(pace){
    argv++;
    argc--;
  }
  if(argc>5) return usage();
  try{
    if(first_arg=="--upper") return upper(argc, argv, pace);
    else if(first_arg=="--lower") return lower(argc, argv);
    else if(first_arg=="--profile"&&argc<=4) return profile(argc, argv);
  }
  catch(const std::exception& e){
    std::cerr << std::endl << "error: " << e.what() << std::endl;
    return 1;
  }
  return usage();
}
