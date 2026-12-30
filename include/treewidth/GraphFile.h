#ifndef GraphFile_h
#define GraphFile_h

#include <charconv>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

//Reads a non-negative integer, and moves pos after it
inline bool read_number(const char*& pos, const char* end, unsigned long& value){
  auto result = std::from_chars(pos, end, value);
  if(result.ec!=std::errc()) return false;
  pos = result.ptr;
  return true;
}

//Read one complete row of unsigned integers. Do not cross line boundaries.
inline bool read_row(const std::string& line,
                     std::initializer_list<unsigned long*> fields){
  const char* pos = line.data();
  const char* end = pos+line.size();
  auto skip_blanks = [&](){
    const char* start = pos;
    while(pos!=end&&(*pos==' '||*pos=='\t'||*pos=='\r')) pos++;
    return pos!=start;
  };
  for(auto it=fields.begin();it!=fields.end();++it){
    if(!skip_blanks()&&it!=fields.begin()) return false;
    if(!read_number(pos, end, **it)) return false;
  }
  skip_blanks();
  return pos==end;
}

inline bool read_edge(const std::string& line, unsigned long& src,
                      unsigned long& tgt){
  return read_row(line, {&src, &tgt});
}

//Check all paths before opening the first output. Compare identities for
//existing files and normalized names for outputs that do not yet exist.
inline bool distinct_files(std::initializer_list<std::filesystem::path> paths){
  namespace fs = std::filesystem;
  try{
    for(auto p=paths.begin();p!=paths.end();++p){
      const bool exists = fs::exists(*p);
      if(exists&&fs::is_directory(*p)){
        std::cerr << "error: cannot write to directory " << *p << '\n';
        return false;
      }
      if(!exists&&fs::is_symlink(fs::symlink_status(*p))){
        std::cerr << "error: cannot write through dangling link " << *p << '\n';
        return false;
      }
      for(auto q=paths.begin();q!=p;++q){
        if(exists!=fs::exists(*q)) continue;
        const bool same = exists ? fs::equivalent(*p, *q) :
          fs::weakly_canonical(fs::absolute(*p))==fs::weakly_canonical(fs::absolute(*q));
        if(same){
          std::cerr << "error: use different files for " << *q
                    << " and " << *p << '\n';
          return false;
        }
      }
    }
    return true;
  }
  catch(const fs::filesystem_error& e){
    std::cerr << "error: cannot check file paths: " << e.what() << '\n';
    return false;
  }
}

//The contents of a graph file
struct GraphFile{
  //Non-loop edges in file order, including repeated records.
  std::vector<std::pair<unsigned long, unsigned long>> edges;
  //PACE vertices that have no non-loop edge, in increasing order.
  std::vector<unsigned long> isolated;
};

//Replaces graph with the contents of the file. If the first nonblank line
//starts with c or p after leading whitespace, read PACE format (c comments and
//a p tw header). Otherwise read an edge list (# comments).
//PACE headers must declare at least one vertex and can declare zero edges.
//An edge list must contain a non-loop edge. On failure, prints an error and
//returns false. The graph may then contain partial input.
inline bool read_graph(const std::string& file_name, GraphFile& graph){
  graph = GraphFile();
  std::ifstream file(file_name);
  if(!file){
    std::cerr << std::endl << "error: cannot open " << file_name << std::endl;
    return false;
  }
  unsigned long line_number = 0;
  auto line_error = [&](const std::string& reason){
    std::cerr << std::endl << "error: " << file_name << ", line " <<\
      line_number << " " << reason << std::endl;
    return false;
  };
  auto file_error = [&](const std::string& reason){
    std::cerr << std::endl << "error: " << reason << file_name << std::endl;
    return false;
  };
  //Keep the vertex count below Graph's reserved index values.
  constexpr unsigned long max_nodes = 0xFFFFFFFDul;
  bool started = false, pace = false, header = false;
  unsigned long nodes = 0, declared = 0, records = 0;
  std::string line;
  unsigned long src, tgt;
  while(std::getline(file, line)){
    line_number++;
    const size_t start = line.find_first_not_of(" \t\r");
    if(start==std::string::npos) continue;
    const char first = line[start];
    if(!started) pace = first=='c'||first=='p';
    started = true;
    if(first==(pace?'c':'#')) continue;
    if(pace&&first=='p'){
      if(header) return line_error("is a second header");
      std::istringstream words(line);
      std::string p, tw, numbers;
      words >> p >> tw;
      std::getline(words, numbers);
      if(p!="p"||tw!="tw"||!read_row(numbers, {&nodes, &declared}))
        return line_error("is not a PACE header: p tw nodes edges");
      if(nodes==0) return line_error("declares no nodes");
      if(nodes>max_nodes) return line_error("declares too many nodes");
      header = true;
      continue;
    }
    if(pace&&!header) return line_error("comes before the header: p tw nodes edges");
    if(!read_edge(line, src, tgt))
      return line_error(pace ? "is not an edge: node1 node2" :\
                        "is not an edge: node1 <TAB> node2");
    if(pace){
      if(src<1||src>nodes||tgt<1||tgt>nodes)
        return line_error("has a node that is not between 1 and "+\
                          std::to_string(nodes));
      //The header counts input records, including loops and duplicates.
      if(++records>declared)
        return line_error("has more edges than the "+std::to_string(declared)+\
                          " declared in the header");
    }
    if(src!=tgt) graph.edges.emplace_back(src, tgt);
  }
  if(!file.eof()) return file_error("cannot read ");
  if(!pace){
    if(graph.edges.empty()) return file_error("no edges in ");
    return true;
  }
  if(!header) return file_error("no header (p tw nodes edges) in ");
  if(records<declared)
    return file_error("only "+std::to_string(records)+" of the "+\
                      std::to_string(declared)+" edges declared in ");
  std::vector<bool> has_edge(nodes+1, false);
  for(const auto& e:graph.edges) has_edge[e.first] = has_edge[e.second] = true;
  for(unsigned long node=1;node<=nodes;node++)
    if(!has_edge[node]) graph.isolated.push_back(node);
  return true;
}

//Checks an output file, after opening it and after closing it
inline bool check_output(const std::ofstream& file, const std::string& file_name){
  if(file) return true;
  std::cerr << std::endl << "error: cannot write " << file_name << std::endl;
  return false;
}

#endif /* GraphFile_h */
