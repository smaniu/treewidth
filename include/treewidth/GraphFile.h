#ifndef GraphFile_h
#define GraphFile_h

#include <charconv>
#include <fstream>
#include <iostream>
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

//Reads a line containing an edge: two nodes separated by spaces or tabs
inline bool read_edge(const std::string& line, unsigned long& src,\
                      unsigned long& tgt){
  const char* pos = line.data();
  const char* end = pos+line.size();
  auto skip_blanks = [&](){
    const char* start = pos;
    while(pos!=end&&(*pos==' '||*pos=='\t'||*pos=='\r')) pos++;
    return pos!=start;
  };
  skip_blanks();
  if(!read_number(pos, end, src)||!skip_blanks()) return false;
  if(!read_number(pos, end, tgt)) return false;
  skip_blanks();
  return pos==end;
}

//Reads the edges of the file, in its order, leaving out those between a node
//and itself; returns false, after printing the reason, if a line of the file is
//not an edge, or if there are no edges
inline bool read_edges(const std::string& file_name,\
                std::vector<std::pair<unsigned long, unsigned long>>& edges){
  std::ifstream file(file_name);
  if(!file){
    std::cerr << std::endl << "error: cannot open " << file_name << std::endl;
    return false;
  }
  std::string line;
  unsigned long src, tgt, line_number = 0;
  while(std::getline(file, line)){
    line_number++;
    if(line.find_first_not_of(" \t\r")==std::string::npos) continue;
    if(!read_edge(line, src, tgt)){
      std::cerr << std::endl << "error: " << file_name << ", line " <<\
        line_number << " is not an edge: node1 <TAB> node2" << std::endl;
      return false;
    }
    if(src!=tgt) edges.emplace_back(src, tgt);
  }
  if(!file.eof()){
    std::cerr << std::endl << "error: cannot read " << file_name << std::endl;
    return false;
  }
  if(edges.empty()){
    std::cerr << std::endl << "error: no edges in " << file_name << std::endl;
    return false;
  }
  return true;
}

//Checks an output file, after opening it and after closing it
inline bool check_output(const std::ofstream& file, const std::string& file_name){
  if(file) return true;
  std::cerr << std::endl << "error: cannot write " << file_name << std::endl;
  return false;
}

#endif /* GraphFile_h */
