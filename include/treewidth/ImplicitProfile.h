#ifndef ImplicitProfile_h
#define ImplicitProfile_h

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <ostream>
#include <stdexcept>
#include <utility>
#include <vector>

//The size of the core of the partial decomposition of every width, for the
//minimum degree, like EliminationProfile, but without storing the fill edges:
//the memory stays close to the size of the graph, even if the core has billions
//of edges. The degrees and the numbers of edges are exact.
//
//Eliminating a node makes a clique of its neighbours. Instead of its edges, only
//the list of its nodes is kept. The cliques containing an eliminated node are
//merged into the new one, so the lists do not take more space than the graph.
//This is the quotient graph of the orderings of sparse matrices (Amestoy, Davis,
//Duff. An Approximate Minimum Degree Ordering Algorithm. SIAM J. Matrix Anal.
//Appl. 17(4) 1996), but with exact degrees.
//
//The elimination has two stages:
// - up to the width stored_width, the fill edges are stored, which is faster as
//   long as they are few;
// - then, the graph is a set of edges and cliques. The degree of a neighbour u of
//   the eliminated node changes by the number of the other neighbours u was not
//   adjacent to, minus 1. They are counted for 256 nodes at a time.
//The first clique of more than giant_size nodes, the giant, ends up containing
//most of the core. Its nodes are only marked, and their degrees are kept without
//counting the nodes of the giant.
class ImplicitProfile{
public:
  struct Point{
    unsigned long width;
    //edges of the core, including the fill edges added by the elimination
    unsigned long core_edges;
    unsigned long core_nodes;
  };
  typedef std::vector<std::pair<unsigned long, unsigned long>> edge_list;
  static constexpr size_t default_giant = 1000;
  //called before each elimination, with the node, its degree and the number of
  //edges of the graph (fill included)
  typedef std::function<void(unsigned long, unsigned long, unsigned long)>\
    observer;

private:
  typedef uint32_t index_t;
  typedef std::vector<index_t> index_list;
  static constexpr index_t none = ~index_t(0);

  //A set of 256 consecutive positions
  struct Block{
    static constexpr size_t size = 256;
    uint64_t words[4] = {0, 0, 0, 0};
    void set(size_t i){ words[i>>6] |= uint64_t(1)<<(i&63); }
    void reset(size_t i){ words[i>>6] &= ~(uint64_t(1)<<(i&63)); }
    void add(const Block& other){
      for(int i=0;i<4;i++) words[i] |= other.words[i];
    }
    bool any() const{ return words[0]|words[1]|words[2]|words[3]; }
    int64_t count() const{
      int64_t total = 0;
      for(int i=0;i<4;i++) total += __builtin_popcountll(words[i]);
      return total;
    }
    template<class F>
    void for_each(F f) const{
      for(int i=0;i<4;i++)
        for(uint64_t w=words[i];w!=0;w&=w-1) f(64*i+__builtin_ctzll(w));
    }
  };

  //The nodes in lists, one for each degree; the last one added is the first
  class DegreeLists{
  private:
    index_list heads, next, previous;
    size_t lowest = 0, count = 0;
  public:
    void init(size_t size){
      heads.assign(size+1, none);
      next.assign(size, none);
      previous.assign(size, none);
      lowest = size;
      count = 0;
    }
    bool empty() const{ return count==0; }
    void add(index_t node, size_t degree){
      index_t head = heads[degree];
      next[node] = head;
      previous[node] = none;
      if(head!=none) previous[head] = node;
      heads[degree] = node;
      lowest = std::min(lowest, degree);
      count++;
    }
    void remove(index_t node, size_t degree){
      if(previous[node]!=none) next[previous[node]] = next[node];
      else heads[degree] = next[node];
      if(next[node]!=none) previous[next[node]] = previous[node];
      count--;
    }
    //these two need a node in the lists
    size_t min_degree(){
      while(heads[lowest]==none) lowest++;
      return lowest;
    }
    index_t first(){ return heads[min_degree()]; }
  };

  //A hash set of edges
  class EdgeSet{
  private:
    std::vector<uint64_t> table;
    size_t mask = 0, used = 0;
    void resize(size_t size){
      table.assign(size, 0);
      mask = size-1;
      used = 0;
    }
    bool put(uint64_t key){
      uint64_t hash = key^(key>>32);
      hash *= 0x9E3779B97F4A7C15ull;
      size_t i = (hash^(hash>>29))&mask;
      while(table[i]!=0){
        if(table[i]==key) return false;
        i = (i+1)&mask;
      }
      table[i] = key;
      used++;
      return true;
    }
  public:
    explicit EdgeSet(size_t expected){
      size_t size = 1024;
      while(size<2*expected) size *= 2;
      resize(size);
    }
    //returns false if the edge is already there
    bool insert(index_t a, index_t b){
      if(a>b) std::swap(a, b);
      if(2*used>table.size()){
        std::vector<uint64_t> old;
        old.swap(table);
        resize(2*old.size());
        for(uint64_t key:old) if(key!=0) put(key);
      }
      return put((uint64_t(a)<<32|b)+1);
    }
  };

  const int64_t stored_width;
  const size_t giant_size;
  //the original node of each index
  std::vector<unsigned long> ids;
  std::vector<std::pair<index_t, index_t>> edges;
  unsigned long original_edges = 0, original_nodes = 0;
  std::vector<Point> points;
  observer observe;

  //State of the elimination. The degree of a node of the giant does not count
  //the other nodes of the giant
  index_t size = 0;
  int64_t num_edges = 0, left = 0, width = 0;
  std::vector<index_list> neighbours;
  std::vector<int64_t> degrees;
  std::vector<char> alive;
  DegreeLists outside, inside;

  //The cliques, having the index of the node whose elimination made them: the
  //cliques of each node, the nodes of each clique, and the merged ones. A clique
  //inside the giant is of no use, and is also considered as merged
  std::vector<index_list> cliques, members;
  std::vector<char> merged;
  std::vector<char> in_giant;
  int64_t giant = 0;
  //the number of nodes of each clique being in the giant
  index_list giant_members;

  //Neighbours of the eliminated node: those having the current mark
  index_list marks;
  index_t mark = 0;
  //those of its largest clique, then the others (called new, since they are not
  //yet in that clique, or in the giant)
  index_list around, new_nodes;
  index_list position;
  //Reused by the counts
  std::vector<Block> clique_blocks, node_blocks;
  index_list uses, touched_cliques, touched_nodes;
  std::vector<int64_t> known, known_giant;

  static void check(bool condition){
    if(!condition) throw std::logic_error("ImplicitProfile: wrong count");
  }

  static void release(index_list& list){ index_list().swap(list); }

  void set_degree(index_t node, int64_t degree){
    if(degree==degrees[node]) return;
    check(degree>=0&&degree<int64_t(size));
    DegreeLists& lists = in_giant[node]?inside:outside;
    lists.remove(node, degrees[node]);
    degrees[node] = degree;
    lists.add(node, degree);
  }

  //Starts from the list of edges, which is emptied
  void init_nodes(index_t number){
    size = number;
    neighbours.assign(size, index_list());
    degrees.assign(size, 0);
    for(const auto& e:edges){
      degrees[e.first]++;
      degrees[e.second]++;
    }
    for(index_t i=0;i<size;i++) neighbours[i].reserve(degrees[i]);
    for(const auto& e:edges){
      neighbours[e.first].push_back(e.second);
      neighbours[e.second].push_back(e.first);
    }
    std::vector<std::pair<index_t, index_t>>().swap(edges);
    alive.assign(size, 1);
    in_giant.assign(size, 0);
    outside.init(size);
    for(index_t i=0;i<size;i++) outside.add(i, degrees[i]);
  }

  //To be called before each elimination
  void record(index_t node, int64_t degree){
    if(degree>width){
      add_point();
      width = degree;
    }
    if(observe) observe(ids[node], degree, num_edges);
  }

  void add_point(){
    points.push_back({(unsigned long)width, (unsigned long)num_edges,\
      (unsigned long)left});
  }

  //First stage: the fill edges are stored
  void eliminate_stored(EdgeSet& all_edges){
    index_list around;
    while(width<left){
      const index_t node = outside.first();
      const int64_t degree = outside.min_degree();
      if(degree>stored_width) break;
      record(node, degree);
      outside.remove(node, degree);
      alive[node] = 0;
      left--;
      around.clear();
      for(index_t u:neighbours[node]) if(alive[u]) around.push_back(u);
      check(int64_t(around.size())==degree);
      release(neighbours[node]);
      num_edges -= degree;
      for(index_t u:around) set_degree(u, degrees[u]-1);
      for(size_t i=0;i<around.size();i++)
        for(size_t j=0;j<i;j++){
          const index_t u = around[i], v = around[j];
          if(!all_edges.insert(u, v)) continue;
          neighbours[u].push_back(v);
          neighbours[v].push_back(u);
          set_degree(u, degrees[u]+1);
          set_degree(v, degrees[v]+1);
          num_edges++;
        }
    }
  }

  //Leaves out the eliminated nodes; the lists of neighbours are then sorted
  void renumber(){
    index_list new_index(size, none);
    std::vector<unsigned long> new_ids;
    for(index_t i=0;i<size;i++)
      if(alive[i]){
        new_index[i] = new_ids.size();
        new_ids.push_back(ids[i]);
      }
    edges.reserve(num_edges);
    for(index_t i=0;i<size;i++){
      if(alive[i])
        for(index_t u:neighbours[i])
          if(alive[u]&&i<u) edges.emplace_back(new_index[i], new_index[u]);
      release(neighbours[i]);
    }
    ids.swap(new_ids);
    check(int64_t(edges.size())==num_edges&&int64_t(ids.size())==left);
    std::sort(edges.begin(), edges.end());
    init_nodes(ids.size());
    for(auto& list:neighbours) std::sort(list.begin(), list.end());
  }

  void merge(index_t clique){
    merged[clique] = 1;
    release(members[clique]);
  }

  //Removes the merged cliques from those of a node
  void clean(index_t node){
    index_list& list = cliques[node];
    list.erase(std::remove_if(list.begin(), list.end(),\
      [&](index_t c){ return merged[c]!=0; }), list.end());
  }

  //Second stage: the fill edges are implicit
  void eliminate_implicit(){
    cliques.assign(size, index_list());
    members.assign(size, index_list());
    merged.assign(size, 0);
    giant_members.assign(size, 0);
    marks.assign(size, 0);
    position.assign(size, 0);
    uses.assign(size, 0);
    clique_blocks.assign(size, Block());
    node_blocks.assign(size, Block());
    inside.init(size);
    while(width<left){
      const bool from_giant = !inside.empty()&&(outside.empty()||\
        int64_t(inside.min_degree())+giant-1<=int64_t(outside.min_degree()));
      DegreeLists& lists = from_giant?inside:outside;
      const index_t node = lists.first();
      const int64_t degree = degrees[node]+(from_giant?giant-1:0);
      record(node, degree);
      lists.remove(node, degrees[node]);
      alive[node] = 0;
      left--;
      num_edges -= degree;
      mark++;
      clean(node);
      if(from_giant) eliminate_from_giant(node, degree);
      else eliminate_outside(node, degree);
      release(neighbours[node]);
      release(cliques[node]);
    }
  }

  void add_new_node(index_t u, bool from_giant){
    if(!alive[u]||marks[u]==mark||(from_giant&&in_giant[u])) return;
    marks[u] = mark;
    new_nodes.push_back(u);
  }

  void mark_node(index_t u){
    if(!node_blocks[u].any()) touched_nodes.push_back(u);
  }

  //The node is in the giant: its other neighbours, the new nodes, join it
  void eliminate_from_giant(index_t node, int64_t degree){
    new_nodes.clear();
    for(index_t u:neighbours[node]) add_new_node(u, true);
    for(index_t c:cliques[node])
      for(index_t u:members[c]) add_new_node(u, true);
    const int64_t count = new_nodes.size();
    check(count+giant-1==degree);
    for(index_t u:new_nodes) clean(u);
    //the neighbours each new node already had, among the new nodes and in the
    //giant, and the numbers of such pairs (counted twice among the new nodes)
    known.assign(count, 0);
    known_giant.assign(count, 0);
    int64_t pairs = 0, pairs_giant = 0;
    for(int64_t start=0;start<count;start+=Block::size){
      const int64_t end = std::min<int64_t>(count, start+Block::size);
      touched_cliques.clear();
      touched_nodes.clear();
      for(int64_t i=start;i<end;i++){
        for(index_t c:cliques[new_nodes[i]]){
          if(!clique_blocks[c].any()) touched_cliques.push_back(c);
          clique_blocks[c].set(i-start);
        }
        //the edges to the giant will not be needed any more
        index_list& list = neighbours[new_nodes[i]];
        size_t kept = 0;
        for(index_t u:list){
          if(!alive[u]) continue;
          if(in_giant[u]||marks[u]==mark){
            mark_node(u);
            node_blocks[u].set(i-start);
          }
          if(!in_giant[u]) list[kept++] = u;
        }
        list.resize(kept);
      }
      for(index_t c:touched_cliques){
        const Block block = clique_blocks[c];
        clique_blocks[c] = Block();
        for(index_t u:members[c])
          if(in_giant[u]||marks[u]==mark){
            mark_node(u);
            node_blocks[u].add(block);
          }
      }
      for(index_t u:touched_nodes){
        const Block block = node_blocks[u];
        node_blocks[u] = Block();
        if(!alive[u]) continue;
        if(in_giant[u]){
          const int64_t joined = block.count();
          pairs_giant += joined;
          block.for_each([&](int i){ known_giant[start+i]++; });
          //these neighbours are not outside the giant any more
          set_degree(u, degrees[u]-joined);
        }
        else block.for_each([&](int i){
          if(new_nodes[start+i]==u) return;
          known[start+i]++;
          pairs++;
        });
      }
    }
    num_edges += count*(giant-1)-pairs_giant+(count*(count-1)-pairs)/2;
    for(index_t c:cliques[node]) merge(c);
    for(int64_t i=0;i<count;i++){
      const index_t u = new_nodes[i];
      outside.remove(u, degrees[u]);
      in_giant[u] = 1;
      degrees[u] -= 1+known_giant[i]+known[i];
      check(degrees[u]>=0);
      inside.add(u, degrees[u]);
      for(index_t c:cliques[u])
        if(!merged[c]&&++giant_members[c]==members[c].size()) merge(c);
      clean(u);
      if(neighbours[u].capacity()>2*neighbours[u].size())
        neighbours[u].shrink_to_fit();
    }
    giant += count-1;
  }

  //The node is not in the giant: its largest clique is extended with its other
  //neighbours, the new nodes
  void eliminate_outside(index_t node, int64_t degree){
    index_t largest = none;
    for(index_t c:cliques[node])
      if(largest==none||members[c].size()>members[largest].size()) largest = c;
    around.clear();
    new_nodes.clear();
    if(largest!=none)
      for(index_t u:members[largest]){
        if(u==node) continue;
        marks[u] = mark;
        position[u] = around.size();
        around.push_back(u);
      }
    const size_t old = around.size();
    for(index_t u:neighbours[node]) add_new_node(u, false);
    for(index_t c:cliques[node])
      if(c!=largest) for(index_t u:members[c]) add_new_node(u, false);
    check(int64_t(old+new_nodes.size())==degree);
    for(index_t u:new_nodes){
      clean(u);
      position[u] = around.size();
      around.push_back(u);
    }
    for(size_t i=0;i<old;i++) clean(around[i]);
    const size_t count = around.size();
    count_known(old);
    int64_t added = 0;
    for(size_t i=0;i<count;i++){
      const int64_t missing = int64_t(count)-1-known[i];
      check(missing>=0);
      added += missing;
      set_degree(around[i], degrees[around[i]]+missing-1);
    }
    num_edges += added/2;
    for(index_t c:cliques[node]) if(c!=largest) merge(c);
    //cliques inside the new one
    for(index_t c:touched_cliques){
      if(c!=largest&&!merged[c]&&uses[c]==members[c].size()) merge(c);
      uses[c] = 0;
    }
    if(largest==none) largest = node;
    for(index_t u:around) clean(u);
    for(index_t u:new_nodes) cliques[u].push_back(largest);
    members[largest] = around;
    if(giant!=0){
      index_t common = 0;
      for(index_t u:around) common += in_giant[u];
      giant_members[largest] = common;
      if(common==count) merge(largest);
    }
    else if(count>giant_size) make_giant(largest);
  }

  //Sets known to the number of neighbours that each neighbour of the eliminated
  //node has among the others, the first old ones being a clique. The cliques of
  //all of them are left in touched_cliques, with their number of uses
  void count_known(size_t old){
    const size_t count = around.size();
    known.assign(count, 0);
    //counting only from the new nodes is enough, if they are few
    const bool full = count<=Block::size||new_nodes.size()*4>count;
    touched_cliques.clear();
    for(index_t u:around)
      for(index_t c:cliques[u]) if(uses[c]++==0) touched_cliques.push_back(c);
    index_list block_cliques;
    for(size_t start=full?0:old;start<count;start+=Block::size){
      const size_t end = std::min(count, start+Block::size);
      Block giant_block;
      block_cliques.clear();
      for(size_t i=start;i<end;i++){
        const index_t v = around[i];
        if(in_giant[v]) giant_block.set(i-start);
        for(index_t c:cliques[v]){
          if(uses[c]<=1) continue;
          if(!clique_blocks[c].any()) block_cliques.push_back(c);
          clique_blocks[c].set(i-start);
        }
        index_list& list = neighbours[v];
        if(list.size()<=16*count){
          //the edges inside the old clique are not needed
          size_t kept = 0;
          for(index_t u:list){
            if(!alive[u]) continue;
            if(marks[u]==mark){
              node_blocks[u].set(i-start);
              if(i<old&&position[u]<old) continue;
            }
            list[kept++] = u;
          }
          list.resize(kept);
        }
        else for(index_t u:around)
          if(std::binary_search(list.begin(), list.end(), u))
            node_blocks[u].set(i-start);
      }
      for(size_t j=0;j<count;j++){
        const index_t u = around[j];
        Block block = node_blocks[u];
        node_blocks[u] = Block();
        for(index_t c:cliques[u]) block.add(clique_blocks[c]);
        if(in_giant[u]) block.add(giant_block);
        if(j>=start&&j<end) block.reset(j-start);
        known[j] += block.count();
        if(!full&&j<old) block.for_each([&](int i){ known[start+i]++; });
      }
      for(index_t c:block_cliques) clique_blocks[c] = Block();
    }
    if(!full) for(size_t j=0;j<old;j++) known[j] += old-1;
  }

  void make_giant(index_t clique){
    giant = around.size();
    for(index_t u:around){
      outside.remove(u, degrees[u]);
      degrees[u] -= giant-1;
      in_giant[u] = 1;
      inside.add(u, degrees[u]);
    }
    merge(clique);
    for(index_t u:around){
      clean(u);
      for(index_t c:cliques[u]) giant_members[c]++;
    }
    for(index_t u:around)
      for(index_t c:cliques[u])
        if(!merged[c]&&giant_members[c]==members[c].size()) merge(c);
  }

public:
  //Edges may repeat and must join distinct nodes. Pass IDs of nodes without
  //edges in isolated. stored is the maximum degree for explicit fill.
  //A clique larger than giant_threshold can become the giant clique.
  explicit ImplicitProfile(edge_list graph, unsigned long stored=20,\
                           size_t giant_threshold=default_giant,\
                           const std::vector<unsigned long>& isolated={}):\
    stored_width(std::min<unsigned long>(stored, none)),\
    giant_size(giant_threshold){
    ids.reserve(isolated.size()+2*graph.size());
    ids = isolated;
    for(const auto& e:graph){
      ids.push_back(e.first);
      ids.push_back(e.second);
    }
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    ids.shrink_to_fit();
    if(ids.size()>=none) throw std::length_error("too many nodes");
    auto index = [&](unsigned long id){
      return index_t(std::lower_bound(ids.begin(), ids.end(), id)-ids.begin());
    };
    edges.reserve(graph.size());
    for(const auto& e:graph) edges.emplace_back(index(e.first), index(e.second));
  }

  //Run once. Stop when the remaining nodes fit in one bag of the current
  //width and return the upper bound on treewidth.
  unsigned long compute(observer on_elimination=observer()){
    observe = std::move(on_elimination);
    {
      EdgeSet all_edges(edges.size());
      edges.erase(std::remove_if(edges.begin(), edges.end(),\
        [&](const std::pair<index_t, index_t>& e){
          return !all_edges.insert(e.first, e.second);
        }), edges.end());
      original_edges = num_edges = edges.size();
      original_nodes = left = ids.size();
      init_nodes(ids.size());
      eliminate_stored(all_edges);
    }
    if(width<left){
      renumber();
      eliminate_implicit();
    }
    //what remains fits in one bag
    points.push_back({(unsigned long)width, 0, 0});
    return width;
  }

  //Original graph counts after compute(), with repeated edges counted once.
  unsigned long number_nodes() const{ return original_nodes; }

  unsigned long number_edges() const{ return original_edges; }

  //As in EliminationProfile: a width between two points has the core of the
  //smaller one, and the last core is empty
  const std::vector<Point>& get_points() const{ return points; }

  friend std::ostream& operator<<(std::ostream& out,\
                                  const ImplicitProfile& profile){
    //A ratio with an empty original count is reported as zero.
    auto ratio = [](unsigned long part, unsigned long whole){
      return whole==0?0:(double)part/whole;
    };
    out << "width\tcore_edges\tcore_edges_ratio\tcore_nodes\tcore_nodes_ratio\n";
    for(const auto& p:profile.points)
      out << p.width << "\t" << p.core_edges << "\t"\
        << ratio(p.core_edges, profile.original_edges) << "\t" << p.core_nodes\
        << "\t" << ratio(p.core_nodes, profile.original_nodes) << "\n";
    return out;
  }
};

#endif /* ImplicitProfile_h */
