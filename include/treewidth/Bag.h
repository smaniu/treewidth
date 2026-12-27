#ifndef Bag_h
#define Bag_h

#include <charconv>
#include <ostream>
#include <string>
#include <vector>

//A node in the tree deocomposition
class Bag{
private:
  unsigned long id;
  std::vector<unsigned long> nodes;
  unsigned long parent=0;
  std::vector<unsigned long> children;
public:
  template<class Nodes>
  Bag(unsigned long id, const Nodes& nodeset) :\
    id(id), nodes(nodeset.begin(), nodeset.end()) {}
  
  void set_parent(unsigned long parent){
    this->parent = parent;
  }
  
  void add_to_children(unsigned long node){
    children.push_back(node);
  }
  
  std::vector<unsigned long>& get_nodes(){
    return nodes;
  }
  
  friend std::ostream& operator<<(std::ostream& out, const Bag& bag);
  
};

//The numbers are put in one string first: there can be millions of them, and
//writing each one to the stream is slow
inline std::ostream& operator<<(std::ostream& out, const Bag& bag){
  std::string text;
  auto add = [&](unsigned long number, char separator){
    char digits[24];
    text.append(digits, std::to_chars(digits, digits+24, number).ptr);
    text.push_back(separator);
  };
  add(bag.id, '\n');
  add(bag.nodes.size(), '\n');
  for(auto node:bag.nodes) add(node, '\t');
  text.push_back('\n');
  add(bag.parent, '\n');
  add(bag.children.size(), '\n');
  for(auto node:bag.children) add(node, '\t');
  if(bag.children.size()>0) text.push_back('\n');
  return out.write(text.data(), text.size());
}

#endif /* Bag_h */
