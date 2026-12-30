//The same profile as treedecomp --profile for the minimum degree, without storing
//the fill edges: for graphs whose core does not fit in memory
#include <exception>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>

#include "common.h"
#include "GraphFile.h"
#include "ImplicitProfile.h"

int main(int argc, const char * argv[]){
  if(argc<2||argc>4){
    std::cerr << "usage: profile_implicit <graph_file> [<stored_width>"\
      << " [<order_file>]]" << std::endl;
    return 1;
  }
  const std::string file_name(argv[1]);
  unsigned long stored_width = 20;
  if(argc>2){
    const std::string text(argv[2]);
    const char* pos = text.data();
    const char* end = pos+text.size();
    if(!read_number(pos, end, stored_width)||pos!=end){
      std::cerr << "error: stored_width has to be a non-negative number, not "\
        << text << std::endl;
      return 1;
    }
  }
  try{
    std::cout << "loading graph..." << std::flush;
    timestamp_t start = get_timestamp();
    GraphFile graph;
    if(!read_graph(file_name, graph)) return 1;
    std::cout << " done in " << (get_timestamp()-start)/(1000.0L*1000.0L)\
      << " sec." << std::endl;
    //opened before the computation, which can be long
    const std::string file_name_profile = file_name+".implicit.profile";
    if(argc>3){
      if(!distinct_files({file_name, file_name_profile, argv[3]})) return 1;
    }
    else if(!distinct_files({file_name, file_name_profile})) return 1;
    std::ofstream file_profile(file_name_profile), file_order;
    if(!check_output(file_profile, file_name_profile)) return 1;
    if(argc>3){
      file_order.open(argv[3]);
      if(!check_output(file_order, argv[3])) return 1;
    }
    ImplicitProfile profile(std::move(graph.edges), stored_width,\
                            ImplicitProfile::default_giant, graph.isolated);
    std::cout << "profile..." << std::flush;
    start = get_timestamp();
    ImplicitProfile::observer write_order;
    if(argc>3)
      write_order = [&](unsigned long node, unsigned long degree,\
                        unsigned long core_edges){
        file_order << node << "\t" << degree << "\t" << core_edges << "\n";
      };
    const unsigned long upper = profile.compute(write_order);
    std::cout << " done in " << (get_timestamp()-start)/(1000.0L*1000.0L)\
      << " sec." << std::endl;
    std::cout << "graph: " << profile.number_nodes() << " nodes "\
      << profile.number_edges() << " edges" << std::endl;
    std::cout << "upper bound " << upper << std::endl;
    file_profile << profile;
    file_profile.close();
    bool written = check_output(file_profile, file_name_profile);
    if(argc>3){
      file_order.close();
      written = check_output(file_order, argv[3])&&written;
    }
    return written?0:1;
  }
  catch(const std::exception& e){
    std::cerr << std::endl << "error: " << e.what() << std::endl;
    return 1;
  }
}
