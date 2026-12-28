#pragma once
#include <stdint.h>
#include "M75Core.h"
namespace M72 {
// Only the confirmed original callback may be replaced. The caller validates
// the live SDK interface, address range, and task context before calling.
static inline bool installCallback(volatile uintptr_t* slot,uintptr_t original,uintptr_t hook,
                                   uintptr_t& before,uintptr_t& after){
  before=after=0;
  if(!slot||!original||!hook||original==hook)return false;
  before=after=*slot;
  if(before!=original&&before!=hook)return false;
  if(before==original){
    *slot=hook;
#if defined(__XTENSA__)
    __asm__ __volatile__("memw" ::: "memory");
#endif
  }
  after=*slot;
  return after==hook;
}
static constexpr uint32_t MAX_AGE=2000000;
struct Stamp { uintptr_t eb=0; uint32_t start=0,end=0; bool finished=false; bool boundary=false; M75::Mac mac{}; };
struct Book {
  static constexpr unsigned N=32;
  Stamp slots[N]{};
  uint32_t entered=0, replaced=0, evicted=0, found=0, absent=0, stale=0;
  unsigned enter(uintptr_t eb,uint32_t now) {
    ++entered; unsigned free=N,old=0;
    for(unsigned i=0;i<N;++i){
      if(slots[i].eb==eb){++replaced;slots[i]={eb,now,0,false};return i;}
      if(!slots[i].eb && free==N)free=i;
      if(uint32_t(now-slots[i].start)>uint32_t(now-slots[old].start))old=i;
    }
    if(free==N){free=old;++evicted;}
    slots[free]={eb,now,0,false};return free;
  }
  void finish(unsigned i,uintptr_t eb,uint32_t start,uint32_t now){
    if(i<N&&slots[i].eb==eb&&slots[i].start==start){slots[i].end=now;slots[i].finished=true;}
  }
  bool take(uintptr_t eb,uint32_t now,Stamp& out){
    for(auto& s:slots)if(s.eb==eb&&eb){
      out=s;s={};
      if(!out.finished||uint32_t(now-out.start)>MAX_AGE||uint32_t(out.end-out.start)>uint32_t(now-out.start)){++stale;return false;}
      ++found;return true;
    }
    ++absent;return false;
  }
};
static bool dram(uintptr_t p,unsigned n){return n&&p>=0x3ffe8000U&&p<=0x3fffffffU-(n-1)&&!(p&3);}
}
