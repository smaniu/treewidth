#ifndef Graph_h
#define Graph_h

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <utility>
#include <vector>
#include <boost/unordered/unordered_flat_map.hpp>

#include "BitMatrix.h"

//Class for the graph: undirected, without edges between a node and itself.
//
//Nodes are given by their id, which can be any number. Internally they are
//numbered from 0 in the order in which they are added (their index), and what
//concerns them is in arrays. The neighbours are stored in one of two ways:
// - sparse: an array of indices for each node. A removed node is not taken out
//    of the arrays of its neighbours, but skipped when reading them; an array is
//    cleaned when it is written again, or when half of it has been removed
// - dense: a matrix of bits. An elimination ends with a small and dense graph,
//    on which adding the fill edges is then a union of rows, 64 nodes at a time
//The change to dense is made by eliminate() and contract_edge(), when the matrix
//is not much larger than the arrays.
//
//References and iterators are not valid anymore after a change to the graph.
class Graph{
public:
  typedef std::uint32_t index_t;

  //A list of nodes, by id and by index, which does not depend on the graph
  class NodeList{
    friend class Graph;
    std::vector<unsigned long> ids;
    std::vector<index_t> indices;
  public:
    std::vector<unsigned long>::const_iterator begin() const{ return ids.begin(); }
    std::vector<unsigned long>::const_iterator end() const{ return ids.end(); }
    std::size_t size() const{ return ids.size(); }
    bool empty() const{ return ids.empty(); }
    std::size_t count(unsigned long node) const{
      return std::count(ids.begin(), ids.end(), node);
    }
    const std::vector<index_t>& get_indices() const{ return indices; }
  };

  //The neighbours of a node, or all the nodes, read from the graph itself
  class NodeView{
    friend class Graph;
    const Graph* graph;
    index_t node;
    NodeView(const Graph* graph, index_t node) : graph(graph), node(node) {}
  public:
    class iterator{
      const Graph* graph = nullptr;
      index_t node = 0;
      std::size_t pos = 0;
    public:
      typedef std::forward_iterator_tag iterator_category;
      typedef unsigned long value_type;
      typedef std::ptrdiff_t difference_type;
      typedef const unsigned long* pointer;
      typedef unsigned long reference;
      iterator() {}
      iterator(const Graph* graph, index_t node, std::size_t pos) :\
        graph(graph), node(node), pos(pos) {}
      unsigned long operator*() const{ return graph->ids[graph->index_at(node, pos)]; }
      iterator& operator++(){
        pos = graph->next_position(node, pos+1);
        return *this;
      }
      iterator operator++(int){
        iterator before = *this;
        ++*this;
        return before;
      }
      bool operator==(const iterator& a) const{ return pos==a.pos; }
      bool operator!=(const iterator& a) const{ return pos!=a.pos; }
    };
    iterator begin() const{
      return iterator(graph, node, graph->next_position(node, 0));
    }
    iterator end() const{
      return iterator(graph, node, graph->end_position(node));
    }
    std::size_t size() const{
      if(node==all_nodes) return graph->num_nodes;
      return node==no_node?0:graph->degrees[node];
    }
    bool empty() const{ return size()==0; }
    std::size_t count(unsigned long id) const{
      index_t other = graph->index_of(id);
      if(other==no_node) return 0;
      if(node==all_nodes) return 1;
      return node!=no_node&&graph->adjacent(node, other);
    }
  };

private:
  static constexpr index_t no_node = ~index_t(0);
  static constexpr index_t all_nodes = no_node-1;
  //the graph becomes dense when the matrix has at most 256 bits per edge, that
  //is, 4 times the 64 bits per edge taken by the arrays. With less, the change
  //comes later, which is slower; with more, the matrix takes too much memory
  static constexpr unsigned long dense_bits = 256;
  //new neighbours of a node having more than this are inserted in batches
  static constexpr std::size_t batch = 1024;
  //the triangles of this many new neighbours of a node are counted together
  static constexpr std::size_t count_batch = 8;

  //Neighbours of a node, in two sorted parts; the second one has the last nodes
  //inserted, and is empty for all but the largest lists
  struct neighbour_list{
    std::vector<index_t> nodes;
    std::size_t sorted = 0;

    bool contains(index_t node) const{
      auto middle = nodes.begin()+sorted;
      return std::binary_search(nodes.begin(), middle, node)||\
        (sorted<nodes.size()&&std::binary_search(middle, nodes.end(), node));
    }
    void sort(){
      if(sorted<nodes.size())
        std::inplace_merge(nodes.begin(), nodes.begin()+sorted, nodes.end());
      sorted = nodes.size();
    }
    void insert(index_t node){
      if(sorted==nodes.size()&&\
         (nodes.size()<batch||nodes.back()<node)){
        if(nodes.empty()||nodes.back()<node) nodes.push_back(node);
        else nodes.insert(std::lower_bound(nodes.begin(), nodes.end(), node), node);
        sorted++;
        return;
      }
      nodes.insert(std::lower_bound(nodes.begin()+sorted, nodes.end(), node), node);
      if(nodes.size()-sorted>=batch) sort();
    }
  };

  boost::unordered_flat_map<unsigned long, index_t> index;
  //for each index; a removed node keeps its index, and gets another one if it is
  //added again
  std::vector<unsigned long> ids;
  std::vector<char> present;
  std::vector<index_t> degrees;
  //the size of the last clique left by eliminate() around the neighbours of a
  //removed node, for the nodes in it, or 0. If a node has as many neighbours as
  //there are other nodes in its clique, they are the same, and removing the node
  //needs no fill edge. No clique misses a node: when one is removed, those of all
  //its neighbours are replaced
  std::vector<index_t> clique_sizes;
  unsigned long num_nodes = 0;
  unsigned long num_edges = 0;

  bool dense = false;
  //if sparse
  std::vector<neighbour_list> lists;
  //if dense: the matrix, the row of each index, and the index of each row
  BitMatrix matrix;
  std::vector<index_t> rows;
  std::vector<index_t> row_index;

  //number of edges between the neighbours of each node, if fill in is tracked,
  //and the nodes whose fill in may have changed
  bool tracking = false;
  std::vector<unsigned long> triangles;
  std::vector<char> is_touched;
  std::vector<index_t> touched;

  //for improve(): when each node last got a new neighbour and was last checked
  unsigned long clock = 0;
  unsigned long improved_k = 0;
  std::vector<unsigned long> extended;
  std::vector<unsigned long> checked;

  //buffers
  NodeList eliminated;
  std::vector<index_t> buffer;
  std::vector<bits::word> mask;

  index_t get_or_add(unsigned long node){
    auto inserted = index.emplace(node, ids.size());
    index_t& i = inserted.first->second;
    if(!inserted.second&&present[i]) return i;
    if(ids.size()>=all_nodes) throw std::length_error("too many nodes");
    if(dense) make_sparse();
    i = ids.size();
    ids.push_back(node);
    present.push_back(1);
    degrees.push_back(0);
    clique_sizes.push_back(0);
    lists.emplace_back();
    if(tracking){
      triangles.push_back(0);
      is_touched.push_back(0);
    }
    num_nodes++;
    return i;
  }

  bool adjacent(index_t a, index_t b) const{
    if(dense) return matrix.get(rows[a], rows[b]);
    return lists[a].contains(b);
  }

  //Positions in the neighbours of a node, for the iterators
  std::size_t end_position(index_t node) const{
    if(node==all_nodes) return ids.size();
    if(node==no_node) return 0;
    return dense?matrix.words()*64:lists[node].nodes.size();
  }
  std::size_t next_position(index_t node, std::size_t pos) const{
    if(node==no_node) return 0;
    if(node==all_nodes){
      while(pos<ids.size()&&!present[pos]) pos++;
      return pos;
    }
    if(dense) return matrix.next(rows[node], pos);
    const std::vector<index_t>& nodes = lists[node].nodes;
    while(pos<nodes.size()&&!present[nodes[pos]]) pos++;
    return pos;
  }
  index_t index_at(index_t node, std::size_t pos) const{
    if(node==all_nodes) return pos;
    return dense?row_index[pos]:lists[node].nodes[pos];
  }

  template<class F>
  void for_each_neighbour(index_t node, F f) const{
    if(dense) matrix.for_each(rows[node], [&](std::size_t j){ f(row_index[j]); });
    else
      for(index_t n:lists[node].nodes) if(present[n]) f(n);
  }

  //Sorts the list of a node, and takes out the removed nodes
  std::vector<index_t>& clean(index_t node){
    neighbour_list& list = lists[node];
    list.sort();
    if(list.nodes.size()!=degrees[node]){
      list.nodes.erase(std::remove_if(list.nodes.begin(), list.nodes.end(),\
        [&](index_t n){ return !present[n]; }), list.nodes.end());
      list.sorted = list.nodes.size();
    }
    return list.nodes;
  }

  //Calls f for each common neighbour of two nodes
  template<class F>
  void for_each_common(index_t a, index_t b, F f){
    if(dense){
      BitMatrix::for_each_common(matrix.row(rows[a]), matrix.row(rows[b]),\
        matrix.words(), [&](std::size_t j){ f(row_index[j]); });
      return;
    }
    if(degrees[a]>degrees[b]) std::swap(a, b);
    const std::vector<index_t>& small = clean(a);
    if(lists[b].nodes.size()/8>small.size()){
      for(index_t n:small) if(lists[b].contains(n)) f(n);
      return;
    }
    const std::vector<index_t>& large = clean(b);
    auto i = small.begin(), j = large.begin();
    while(i!=small.end()&&j!=large.end()){
      if(*i==*j) f(*i);
      index_t x = *i, y = *j;
      i += x<=y;
      j += y<=x;
    }
  }

  unsigned long count_common(index_t a, index_t b){
    if(dense)
      return bits::common(matrix.row(rows[a]), matrix.row(rows[b]), matrix.words());
    unsigned long common = 0;
    for_each_common(a, b, [&](index_t){ common++; });
    return common;
  }

  void touch(index_t node){
    if(is_touched[node]) return;
    is_touched[node] = 1;
    touched.push_back(node);
  }

  //Adds an edge which does not exist
  void link(index_t a, index_t b){
    if(tracking){
      unsigned long common = 0;
      for_each_common(a, b, [&](index_t n){
        triangles[n]++;
        touch(n);
        common++;
      });
      triangles[a] += common;
      triangles[b] += common;
      touch(a);
      touch(b);
    }
    if(!extended.empty()) mark_extended(a, b);
    if(dense){
      matrix.set(rows[a], rows[b]);
      matrix.set(rows[b], rows[a]);
    }
    else{
      lists[a].insert(b);
      lists[b].insert(a);
    }
    degrees[a]++;
    degrees[b]++;
    num_edges++;
  }

  //Removes a node, and puts its neighbours in a list
  void remove(index_t node, NodeList& neighbours){
    std::vector<index_t>& indices = neighbours.indices;
    if(dense){
      indices.clear();
      for_each_neighbour(node, [&](index_t n){ indices.push_back(n); });
    }
    else indices = clean(node);
    if(tracking)
      for(index_t n:indices){
        triangles[n] -= count_common(node, n);
        touch(n);
      }
    present[node] = 0;
    num_nodes--;
    num_edges -= indices.size();
    degrees[node] = 0;
    if(!dense) lists[node] = neighbour_list();
    neighbours.ids.clear();
    for(index_t n:indices){
      neighbours.ids.push_back(ids[n]);
      degrees[n]--;
      clique_sizes[n] = 0;
      if(dense) matrix.reset(rows[n], rows[node]);
      else if(lists[n].nodes.size()>2*std::size_t(degrees[n])+8) clean(n);
    }
  }

  //Adds the missing edges between nodes, which are given in increasing order
  void fill_indices(const std::vector<index_t>& nodes){
    if(nodes.size()<2) return;
    if(tracking&&dense){
      fill_and_count(nodes);
      return;
    }
    if(tracking||!extended.empty()||(dense&&nodes.size()<matrix.words())){
      for(std::size_t i=0;i<nodes.size();i++)
        for(std::size_t j=i+1;j<nodes.size();j++)
          if(!adjacent(nodes[i], nodes[j])) link(nodes[i], nodes[j]);
      return;
    }
    unsigned long added = 0;
    if(dense){
      mask.assign(matrix.words(), 0);
      for(index_t n:nodes) mask[rows[n]/64] |= bits::word(1)<<(rows[n]%64);
      for(index_t n:nodes){
        //the row also gets the node itself, which is taken out
        std::size_t more = bits::merge(matrix.row(rows[n]), mask.data(),\
                                       mask.size())-1;
        matrix.reset(rows[n], rows[n]);
        degrees[n] += more;
        added += more;
      }
    }
    else
      for(index_t n:nodes) added += add_neighbours(n, nodes);
    num_edges += added/2;
  }

  //Same, for a dense graph with the fill in tracked
  void fill_and_count(const std::vector<index_t>& nodes){
    BitCounter counter(matrix.words());
    std::vector<index_t> missing;
    for(std::size_t i=0;i<nodes.size();i++){
      index_t a = nodes[i];
      missing.clear();
      for(std::size_t j=i+1;j<nodes.size();j++)
        if(!adjacent(a, nodes[j])) missing.push_back(nodes[j]);
      if(missing.size()<count_batch){
        for(index_t b:missing) link(a, b);
        continue;
      }
      //link() for each missing neighbour, with the triangles counted together
      for(index_t b:missing){
        unsigned long common = counter.add_common(matrix.row(rows[a]),\
                                                  matrix.row(rows[b]));
        triangles[a] += common;
        triangles[b] += common;
        touch(b);
        matrix.set(rows[a], rows[b]);
        matrix.set(rows[b], rows[a]);
        degrees[b]++;
        if(!extended.empty()) mark_extended(a, b);
      }
      touch(a);
      degrees[a] += missing.size();
      num_edges += missing.size();
      counter.take([&](std::size_t j, unsigned long number){
        triangles[row_index[j]] += number;
        touch(row_index[j]);
      });
    }
  }

  //Adds nodes to the list of one of them, and returns how many are new
  unsigned long add_neighbours(index_t node, const std::vector<index_t>& nodes){
    neighbour_list& list = lists[node];
    index_t before = degrees[node];
    if(list.nodes.size()/8>nodes.size()){
      for(index_t n:nodes)
        if(n!=node&&!list.contains(n)){
          list.insert(n);
          degrees[node]++;
        }
      return degrees[node]-before;
    }
    const std::vector<index_t>& old = clean(node);
    buffer.resize(old.size()+nodes.size());
    index_t* out = buffer.data();
    auto i = old.begin(), j = nodes.begin();
    while(i!=old.end()&&j!=nodes.end()){
      index_t x = *i, y = *j;
      *out = std::min(x, y);
      out += *out!=node;
      i += x<=y;
      j += y<=x;
    }
    out = std::copy(i, old.end(), out);
    for(;j!=nodes.end();++j) if(*j!=node) *out++ = *j;
    degrees[node] = out-buffer.data();
    if(degrees[node]!=before){
      list.nodes.assign(buffer.data(), out);
      list.sorted = list.nodes.size();
    }
    return degrees[node]-before;
  }

  //Chooses how to store the neighbours, before a change to the graph
  void adapt(){
    if(!dense){
      if(num_nodes*num_nodes<=dense_bits*num_edges) make_dense();
    }
    else if(row_index.size()>256&&num_nodes<row_index.size()/4*3) make_dense();
  }

  //Builds the matrix of the present nodes, from the lists or a larger matrix
  void make_dense(){
    std::vector<index_t> new_rows(ids.size(), no_node), new_row_index;
    new_row_index.reserve(num_nodes);
    for(index_t n=0;n<ids.size();n++)
      if(present[n]){
        new_rows[n] = new_row_index.size();
        new_row_index.push_back(n);
      }
    BitMatrix new_matrix(num_nodes);
    for(index_t n:new_row_index){
      for_each_neighbour(n, [&](index_t m){ new_matrix.set(new_rows[n], new_rows[m]); });
      if(!dense) lists[n] = neighbour_list();
    }
    std::vector<neighbour_list>().swap(lists);
    matrix = std::move(new_matrix);
    rows.swap(new_rows);
    row_index.swap(new_row_index);
    dense = true;
  }

  void make_sparse(){
    std::vector<neighbour_list> new_lists(ids.size());
    for(index_t n:row_index){
      if(!present[n]) continue;
      new_lists[n].nodes.reserve(degrees[n]);
      for_each_neighbour(n, [&](index_t m){ new_lists[n].nodes.push_back(m); });
      new_lists[n].sorted = new_lists[n].nodes.size();
    }
    lists.swap(new_lists);
    matrix = BitMatrix();
    std::vector<index_t>().swap(rows);
    std::vector<index_t>().swap(row_index);
    dense = false;
  }

  void mark_extended(index_t a, index_t b){
    extended.resize(ids.size(), clock);
    extended[a] = extended[b] = ++clock;
  }

  //Calls f for each node having a larger index and at least k common neighbours
  //with the given one; counts has a 0 for each index, before and after
  template<class F>
  void for_each_similar(index_t node, unsigned long k,\
                        std::vector<index_t>& counts, F f) const{
    if(degrees[node]<k) return;
    std::vector<index_t> seen;
    for_each_neighbour(node, [&](index_t middle){
      for_each_neighbour(middle, [&](index_t other){
        if(other>node&&degrees[other]>=k&&counts[other]++==0) seen.push_back(other);
      });
    });
    std::sort(seen.begin(), seen.end());
    for(index_t other:seen) if(counts[other]<k) counts[other] = 0;
    for(index_t other:seen)
      if(counts[other]!=0){
        counts[other] = 0;
        f(other);
      }
  }

public:

  void add_edge(unsigned long src, unsigned long tgt){
    if(src==tgt) return;
    index_t a = get_or_add(src);
    index_t b = get_or_add(tgt);
    if(!adjacent(a, b)) link(a, b);
  }

  //Adds many edges, in any order and possibly repeated. Faster than one by one,
  //and each list takes only the memory it needs
  void add_edges(const std::vector<std::pair<unsigned long, unsigned long>>& edges){
    if(num_edges>0||tracking||!extended.empty()){
      for(const auto& edge:edges) add_edge(edge.first, edge.second);
      return;
    }
    if(dense) make_sparse();
    for(index_t n=0;n<ids.size();n++) clean(n);
    for(const auto& edge:edges)
      if(edge.first!=edge.second){
        degrees[get_or_add(edge.first)]++;
        degrees[get_or_add(edge.second)]++;
      }
    for(index_t n=0;n<ids.size();n++) lists[n].nodes.reserve(degrees[n]);
    for(const auto& edge:edges)
      if(edge.first!=edge.second){
        index_t a = index.find(edge.first)->second;
        index_t b = index.find(edge.second)->second;
        lists[a].nodes.push_back(b);
        lists[b].nodes.push_back(a);
      }
    unsigned long total = 0;
    for(index_t n=0;n<ids.size();n++){
      std::vector<index_t>& nodes = lists[n].nodes;
      if(!std::is_sorted(nodes.begin(), nodes.end()))
        std::sort(nodes.begin(), nodes.end());
      nodes.erase(std::unique(nodes.begin(), nodes.end()), nodes.end());
      lists[n].sorted = degrees[n] = nodes.size();
      total += nodes.size();
    }
    num_edges = total/2;
  }

  void add_node(unsigned long node){
    get_or_add(node);
  }

  //Removes a node, and returns its neighbours
  NodeList remove_node(unsigned long node){
    NodeList neighbours;
    remove(index_of(node), neighbours);
    return neighbours;
  }

  //Removes a node, adds the missing edges between its neighbours, and returns
  //them. Same as remove_node() and fill(), but the list returned is only valid
  //until the next call
  const NodeList& eliminate(unsigned long node){
    adapt();
    index_t i = index_of(node);
    bool complete = degrees[i]+1==clique_sizes[i]||(tracking&&fill_in(i)==0);
    remove(i, eliminated);
    if(!complete) fill_indices(eliminated.indices);
    for(index_t n:eliminated.indices) clique_sizes[n] = eliminated.size();
    return eliminated;
  }

  //Adds the missing edges between nodes of the graph
  template<class Nodes>
  void fill(const Nodes& nodes){
    std::vector<index_t> indices;
    for(unsigned long node:nodes) indices.push_back(index_of(node));
    std::sort(indices.begin(), indices.end());
    fill_indices(indices);
  }

  void contract_edge(unsigned long src, unsigned long tgt){
    adapt();
    index_t a = index_of(src);
    remove(index_of(tgt), eliminated);
    for(index_t n:eliminated.indices) if(n!=a&&!adjacent(a, n)) link(a, n);
  }

  bool has_neighbours(unsigned long node) const{
    return degree(node)>0;
  }

  bool has_node(unsigned long node) const{
    return index_of(node)!=no_node;
  }

  bool has_edge(unsigned long src, unsigned long tgt) const{
    index_t a = index_of(src);
    index_t b = index_of(tgt);
    return a!=no_node&&b!=no_node&&adjacent(a, b);
  }

  unsigned long degree(unsigned long node) const{
    index_t i = index_of(node);
    return i==no_node?0:degrees[i];
  }

  unsigned long common_neighbours(unsigned long n1, unsigned long n2){
    return count_common(index_of(n1), index_of(n2));
  }

  NodeView get_neighbours(unsigned long node) const{
    assert(has_node(node));
    return NodeView(this, index_of(node));
  }

  //A copy of the neighbours of a node, for when the graph changes
  NodeList copy_neighbours(unsigned long node) const{
    NodeList neighbours;
    for_each_neighbour(index_of(node), [&](index_t n){
      neighbours.ids.push_back(ids[n]);
      neighbours.indices.push_back(n);
    });
    return neighbours;
  }

  NodeView get_nodes() const{
    return NodeView(this, all_nodes);
  }

  unsigned long number_nodes() const{
    return num_nodes;
  }

  unsigned long number_edges() const{
    return num_edges;
  }

  //Access by index, for the data that the algorithms keep for each node

  //Index of a node of the graph, or index_t(-1) if it is not in the graph
  index_t index_of(unsigned long node) const{
    auto it = index.find(node);
    return it==index.end()||!present[it->second]?no_node:it->second;
  }
  //All the indices are lower than this, also those of the removed nodes
  index_t number_indices() const{ return ids.size(); }
  //The id for each index
  const std::vector<unsigned long>& get_ids() const{ return ids; }
  bool has_index(index_t i) const{ return present[i]; }
  unsigned long degree_at(index_t i) const{ return degrees[i]; }
  //Calls f with the index of each neighbour of a node, which is given by its id
  template<class F>
  void for_each_neighbour_index(unsigned long node, F f) const{
    for_each_neighbour(index_of(node), f);
  }

  //Fill in: the number of missing edges between the neighbours of a node

  //Starts maintaining the fill in of all nodes at each change to the graph,
  //which only looks at the nodes for which it changes
  void track_fill_in(){
    if(tracking) return;
    triangles.assign(ids.size(), 0);
    is_touched.assign(ids.size(), 0);
    touched.clear();
    if(!dense) for(index_t a=0;a<ids.size();a++) clean(a);
    for(index_t a=0;a<ids.size();a++){
      if(!present[a]) continue;
      //each triangle is found from its smallest edge
      for_each_neighbour(a, [&](index_t b){
        if(a>b) return;
        for_each_common(a, b, [&](index_t c){
          if(c<b) return;
          triangles[a]++;
          triangles[b]++;
          triangles[c]++;
        });
      });
    }
    tracking = true;
  }

  //Fill in of a node by index; it has to be tracked
  unsigned long fill_in(index_t i) const{
    unsigned long degree = degrees[i];
    return degree==0?0:degree*(degree-1)/2-triangles[i];
  }

  //Calls f with the index of each node whose fill in or degree may have changed
  //since the last call
  template<class F>
  void take_touched(F f){
    for(index_t n:touched){
      is_touched[n] = 0;
      if(present[n]) f(n);
    }
    touched.clear();
  }

  //Improvement: a graph of treewidth lower than k keeps it when an edge is added
  //between two nodes having k common neighbours

  //Adds to target the edges between nodes having k common neighbours here
  void improve(Graph& target, unsigned long k) const{
    std::vector<index_t> counts(ids.size(), 0);
    for(index_t n=0;n<ids.size();n++)
      if(present[n])
        for_each_similar(n, k, counts, [&](index_t other){
          target.add_edge(ids[n], ids[other]);
        });
  }

  //Same, but adds the edges to this graph. The nodes are taken one after the
  //other, and each one is skipped if it has no new neighbour at distance 2 since
  //the last call: k must not decrease from one call to the next
  void improve(unsigned long k){
    assert(k>=improved_k);
    improved_k = k;
    if(extended.empty()) extended.assign(ids.size(), ++clock);
    extended.resize(ids.size(), clock);
    checked.resize(ids.size(), 0);
    std::vector<index_t> counts(ids.size(), 0);
    std::vector<index_t> found;
    for(index_t n=0;n<ids.size();n++){
      if(!present[n]||degrees[n]<k) continue;
      unsigned long last = extended[n];
      for_each_neighbour(n, [&](index_t m){ last = std::max(last, extended[m]); });
      if(last<=checked[n]) continue;
      checked[n] = clock;
      found.clear();
      for_each_similar(n, k, counts, [&](index_t other){
        if(!adjacent(n, other)) found.push_back(other);
      });
      for(index_t other:found) link(n, other);
    }
  }
};


#endif /* Graph_h */
