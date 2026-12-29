#ifndef EliminationDegrees_h
#define EliminationDegrees_h

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

//Computes the degree that each node has when it is eliminated, from the graph
//and the elimination order alone, without eliminating anything. It is used to
//check the other algorithms.
//
//In terms of sparse matrices, it is the number of non-zeros below the diagonal in
//each column of the Cholesky factor. The algorithm is the one of Gilbert, Ng,
//Peyton. An Efficient Algorithm to Compute Row and Column Counts for Sparse
//Cholesky Factorization. SIAM J. Matrix Anal. Appl. 15(4) 1994. Its time is
//almost linear in the size of the graph, and does not depend on the fill.
//
//The nodes are 0..size-1, numbered in the order of their elimination.
inline std::vector<int64_t> elimination_degrees(size_t size,\
                      const std::vector<std::pair<uint32_t, uint32_t>>& edges){
  typedef uint32_t index_t;
  constexpr index_t none = ~index_t(0);
  //neighbours eliminated before each node, and after it
  auto neighbours = [&](bool before, std::vector<size_t>& starts){
    starts.assign(size+1, 0);
    std::vector<index_t> result(edges.size());
    for(const auto& e:edges)
      starts[(before?std::max(e.first, e.second):std::min(e.first, e.second))+1]++;
    for(size_t i=0;i<size;i++) starts[i+1] += starts[i];
    std::vector<size_t> next(starts.begin(), starts.end()-1);
    for(const auto& e:edges){
      const index_t low = std::min(e.first, e.second);
      const index_t high = std::max(e.first, e.second);
      result[next[before?high:low]++] = before?low:high;
    }
    return result;
  };

  //The elimination tree: the parent of a node is the first of its neighbours to
  //be eliminated after it, fill included
  std::vector<index_t> parent(size, none), ancestor(size, none);
  {
    std::vector<size_t> starts;
    const std::vector<index_t> earlier = neighbours(true, starts);
    for(index_t node=0;node<size;node++)
      for(size_t n=starts[node];n<starts[node+1];n++)
        for(index_t i=earlier[n];i!=none&&i<node;){
          const index_t next = ancestor[i];
          ancestor[i] = node;
          if(next==none) parent[i] = node;
          i = next;
        }
  }

  //Its nodes, children first
  std::vector<index_t> postorder;
  {
    std::vector<index_t> child(size, none), sibling(size, none), stack;
    for(index_t i=size;i-->0;)
      if(parent[i]!=none){
        sibling[i] = child[parent[i]];
        child[parent[i]] = i;
      }
    postorder.reserve(size);
    for(index_t root=0;root<size;root++){
      if(parent[root]!=none) continue;
      stack.push_back(root);
      while(!stack.empty()){
        const index_t node = stack.back();
        const index_t next = child[node];
        if(next==none){
          postorder.push_back(node);
          stack.pop_back();
        }
        else{
          child[node] = sibling[next];
          stack.push_back(next);
        }
      }
    }
  }

  //The factor has an entry (i, j) if j is in the subtree of the tree made of the
  //paths from the earlier neighbours of i to i. Each subtree is counted from its
  //leaves and the common ancestors of consecutive leaves, by differences that
  //are then added up along the tree
  std::vector<int64_t> counts(size, 0);
  std::vector<index_t> first(size, none);
  for(index_t k=0;k<size;k++){
    index_t node = postorder[k];
    counts[node] = first[node]==none?1:0;
    for(;node!=none&&first[node]==none;node=parent[node]) first[node] = k;
  }
  std::vector<size_t> starts;
  const std::vector<index_t> later = neighbours(false, starts);
  std::vector<index_t> last_first(size, none), last_leaf(size, none);
  for(index_t i=0;i<size;i++) ancestor[i] = i;
  for(index_t node:postorder){
    if(parent[node]!=none) counts[parent[node]]--;
    for(size_t n=starts[node];n<starts[node+1];n++){
      const index_t i = later[n];
      if(last_first[i]!=none&&first[node]<=last_first[i]) continue;
      //the node is a leaf of the subtree of i
      last_first[i] = first[node];
      const index_t leaf = last_leaf[i];
      last_leaf[i] = node;
      counts[node]++;
      if(leaf==none) continue;
      index_t common = leaf;
      while(common!=ancestor[common]) common = ancestor[common];
      for(index_t j=leaf;j!=common;){
        const index_t next = ancestor[j];
        ancestor[j] = common;
        j = next;
      }
      counts[common]--;
    }
    if(parent[node]!=none) ancestor[node] = parent[node];
  }
  //a parent comes after its children
  for(index_t i=0;i<size;i++)
    if(parent[i]!=none) counts[parent[i]] += counts[i];
  for(auto& count:counts) count--;
  return counts;
}

#endif /* EliminationDegrees_h */
