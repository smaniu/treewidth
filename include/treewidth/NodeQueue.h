#ifndef NodeQueue_h
#define NodeQueue_h

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <vector>

//Priority queue of nodes, the smallest value first and then the smallest id.
//It is a heap stored in one array, where each entry has 4 children; the position
//of each node is kept, by its index in the graph, to change its value
class NodeQueue{
public:
  typedef std::uint32_t index_t;
  struct entry{
    unsigned long val;
    unsigned long id;
    index_t index;
    bool operator<(const entry& a) const{
      return val!=a.val?val<a.val:id<a.id;
    }
  };
private:
  static constexpr index_t absent = ~index_t(0);
  std::vector<entry> heap;
  std::vector<index_t> position;

  void place(std::size_t i, const entry& e){
    heap[i] = e;
    position[e.index] = i;
  }

  void move_up(std::size_t i, entry e){
    while(i>0){
      std::size_t parent = (i-1)/4;
      if(!(e<heap[parent])) break;
      place(i, heap[parent]);
      i = parent;
    }
    place(i, e);
  }

  void move_down(std::size_t i, entry e){
    while(true){
      std::size_t child = 4*i+1;
      if(child>=heap.size()) break;
      std::size_t last = std::min(child+4, heap.size());
      for(std::size_t c=child+1;c<last;c++) if(heap[c]<heap[child]) child = c;
      if(!(heap[child]<e)) break;
      place(i, heap[child]);
      i = child;
    }
    place(i, e);
  }

  entry remove(std::size_t i){
    entry removed = heap[i];
    entry last = heap.back();
    heap.pop_back();
    position[removed.index] = absent;
    if(i<heap.size()){
      if(last<removed) move_up(i, last);
      else move_down(i, last);
    }
    return removed;
  }

  std::size_t second() const{
    assert(heap.size()>1);
    std::size_t last = std::min<std::size_t>(5, heap.size());
    return std::min_element(heap.begin()+1, heap.begin()+last)-heap.begin();
  }

public:
  void clear(){
    heap.clear();
    position.clear();
  }

  //Replaces the content of the queue
  void assign(std::vector<entry>&& entries){
    heap = std::move(entries);
    index_t size = 0;
    for(const entry& e:heap) size = std::max(size, e.index+1);
    position.assign(size, absent);
    for(std::size_t i=0;i<heap.size();i++) position[heap[i].index] = i;
    if(heap.size()>1)
      for(std::size_t i=(heap.size()-2)/4+1;i-->0;) move_down(i, heap[i]);
  }

  bool contains(index_t index) const{
    return index<position.size()&&position[index]!=absent;
  }

  unsigned long value(index_t index) const{
    return heap[position[index]].val;
  }

  void update(index_t index, unsigned long val){
    std::size_t i = position[index];
    entry e = heap[i];
    if(val==e.val) return;
    bool smaller = val<e.val;
    e.val = val;
    if(smaller) move_up(i, e);
    else move_down(i, e);
  }

  std::size_t size() const{ return heap.size(); }
  unsigned long top() const{ return heap[0].id; }
  unsigned long pop(){ return remove(0).id; }
  //The node after the first one
  unsigned long top_second() const{ return heap[second()].id; }
  unsigned long pop_second(){ return remove(second()).id; }
};

#endif /* NodeQueue_h */
