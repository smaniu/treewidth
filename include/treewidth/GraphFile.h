#ifndef GraphFile_h
#define GraphFile_h

#include <charconv>
#include <filesystem>
#include <fstream>
#include <initializer_list>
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
