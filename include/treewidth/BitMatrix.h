#ifndef BitMatrix_h
#define BitMatrix_h

#include <cstddef>
#include <cstdint>
#include <vector>

//Operations on rows of bits. Counting bits needs an instruction that generic
//x86-64 builds cannot assume; it is looked for when the program runs, so that
//the same executable works everywhere
namespace bits{

typedef std::uint64_t word;

inline unsigned count(word w){ return __builtin_popcountll(w); }
inline unsigned lowest(word w){ return __builtin_ctzll(w); }

//Adds the bits of src to dst, and returns how many were not already there
__attribute__((always_inline))
inline std::size_t merge_loop(word* dst, const word* src, std::size_t words){
  std::size_t added = 0;
  for(std::size_t i=0;i<words;i++){
    added += __builtin_popcountll(src[i]&~dst[i]);
    dst[i] |= src[i];
  }
  return added;
}

//Returns the number of bits present in both a and b
__attribute__((always_inline))
inline std::size_t common_loop(const word* a, const word* b, std::size_t words){
  std::size_t common = 0;
  for(std::size_t i=0;i<words;i++) common += __builtin_popcountll(a[i]&b[i]);
  return common;
}

#if defined(__x86_64__) && !defined(__POPCNT__)
__attribute__((target("popcnt")))
inline std::size_t merge_popcnt(word* dst, const word* src, std::size_t words){
  return merge_loop(dst, src, words);
}

__attribute__((target("popcnt")))
inline std::size_t common_popcnt(const word* a, const word* b, std::size_t words){
  return common_loop(a, b, words);
}

inline bool has_popcnt(){
  static const bool available = __builtin_cpu_supports("popcnt");
  return available;
}

inline std::size_t merge(word* dst, const word* src, std::size_t words){
  return has_popcnt()?merge_popcnt(dst, src, words):merge_loop(dst, src, words);
}

inline std::size_t common(const word* a, const word* b, std::size_t words){
  return has_popcnt()?common_popcnt(a, b, words):common_loop(a, b, words);
}
#else
inline std::size_t merge(word* dst, const word* src, std::size_t words){
  return merge_loop(dst, src, words);
}

inline std::size_t common(const word* a, const word* b, std::size_t words){
  return common_loop(a, b, words);
}
#endif

}

//Square matrix of bits, all of them 0 at the start
class BitMatrix{
private:
  std::size_t row_words = 0;
  std::vector<bits::word> data;
public:
  BitMatrix() {}
  explicit BitMatrix(std::size_t size):\
    row_words((size+63)/64), data(row_words*size) {}

  std::size_t words() const{ return row_words; }
  bits::word* row(std::size_t i){ return data.data()+i*row_words; }
  const bits::word* row(std::size_t i) const{ return data.data()+i*row_words; }

  bool get(std::size_t i, std::size_t j) const{
    return (row(i)[j/64]>>(j%64))&1;
  }
  void set(std::size_t i, std::size_t j){
    row(i)[j/64] |= bits::word(1)<<(j%64);
  }
  void reset(std::size_t i, std::size_t j){
    row(i)[j/64] &= ~(bits::word(1)<<(j%64));
  }

  //Calls f(j) for each bit j set in both rows, in increasing order
  template<class F>
  static void for_each_common(const bits::word* a, const bits::word* b,\
                              std::size_t words, F f){
    for(std::size_t i=0;i<words;i++)
      for(bits::word w=a[i]&b[i];w!=0;w&=w-1) f(i*64+bits::lowest(w));
  }

  template<class F>
  void for_each(std::size_t i, F f) const{
    for_each_common(row(i), row(i), row_words, f);
  }

  //Position of the first bit set in row i, starting at j; the number of bits of
  //the row if there is none
  std::size_t next(std::size_t i, std::size_t j) const{
    std::size_t k = j/64;
    if(k>=row_words) return row_words*64;
    bits::word w = row(i)[k]&(~bits::word(0)<<(j%64));
    while(w==0)
      if(++k==row_words) return row_words*64;
      else w = row(i)[k];
    return k*64+bits::lowest(w);
  }
};

//Counts, for each position, how many of the rows added have their bit set. The
//counts are kept as bits as well: plane p has bit p of all the counts, so that
//adding a row is done on 64 counts at a time. Rows are added by 8, first between
//themselves, as most of the work is then on the lowest planes
class BitCounter{
private:
  std::size_t row_words;
  std::size_t pending = 0;
  std::vector<bits::word> rows;
  std::vector<std::vector<bits::word>> planes;

  //Adds three bits: sum has the lowest bit of the result, carry the highest one
  static void add(bits::word& sum, bits::word& carry, bits::word a,\
                  bits::word b, bits::word c){
    bits::word partial = a^b;
    carry = (a&b)|(partial&c);
    sum = partial^c;
  }

  void add_plane(std::size_t p, const bits::word* values){
    std::vector<bits::word> carries(values, values+row_words);
    for(;;p++){
      if(p==planes.size()) planes.emplace_back(row_words, 0);
      bits::word* plane = planes[p].data();
      bits::word left = 0;
      for(std::size_t i=0;i<row_words;i++){
        bits::word carry = plane[i]&carries[i];
        plane[i] ^= carries[i];
        carries[i] = carry;
        left |= carry;
      }
      if(left==0) break;
    }
  }

  void add_rows(){
    const bits::word* r[8];
    for(std::size_t i=0;i<8;i++) r[i] = rows.data()+i*row_words;
    while(planes.size()<3) planes.emplace_back(row_words, 0);
    bits::word* ones = planes[0].data();
    bits::word* twos = planes[1].data();
    bits::word* fours = planes[2].data();
    std::vector<bits::word> eights(row_words);
    for(std::size_t i=0;i<row_words;i++){
      bits::word two[4], four[2];
      add(ones[i], two[0], ones[i], r[0][i], r[1][i]);
      add(ones[i], two[1], ones[i], r[2][i], r[3][i]);
      add(ones[i], two[2], ones[i], r[4][i], r[5][i]);
      add(ones[i], two[3], ones[i], r[6][i], r[7][i]);
      add(twos[i], four[0], twos[i], two[0], two[1]);
      add(twos[i], four[1], twos[i], two[2], two[3]);
      add(fours[i], eights[i], fours[i], four[0], four[1]);
    }
    add_plane(3, eights.data());
    pending = 0;
  }

public:
  explicit BitCounter(std::size_t row_words) :\
    row_words(row_words), rows(8*row_words) {}

  //Adds the row of the bits set in both a and b, and returns their number
  std::size_t add_common(const bits::word* a, const bits::word* b){
    bits::word* row = rows.data()+pending*row_words;
    for(std::size_t i=0;i<row_words;i++) row[i] = a[i]&b[i];
    if(++pending==8) add_rows();
    return bits::common(a, b, row_words);
  }

  //Calls f(j, n) with numbers n whose sum is the count of position j, for each
  //position having a count, and sets the counts to 0
  template<class F>
  void take(F f){
    for(std::size_t i=0;i<pending;i++) add_plane(0, rows.data()+i*row_words);
    pending = 0;
    for(std::size_t p=0;p<planes.size();p++){
      BitMatrix::for_each_common(planes[p].data(), planes[p].data(), row_words,\
        [&](std::size_t j){ f(j, 1ul<<p); });
      planes[p].assign(row_words, 0);
    }
  }
};

#endif /* BitMatrix_h */
