#include "Pool61Core.h"
#include <cassert>
#include <iostream>
using namespace Pool61;
int main(){FullStats x;x.enter(0xfffffff0U);x.leave(0x20U);assert(x.entered==1&&x.exited==1&&x.total==48&&x.longest==48&&!x.active);x.enter(100);assert(x.current(130)==30);x.leave(200);assert(x.total==148&&x.longest==100);
  constexpr uintptr_t H=0x3ffe9000,B=H+0x20;uint32_t h=B,n[N]{};for(unsigned j=0;j<N;++j)n[j]=j+1<N?B+(j+1)*STRIDE:0;
  auto rd=[&](uintptr_t a)->uint32_t{if(a==H)return h;return n[(a-B-NEXT)/STRIDE];};
  Recorder r;Layout l;l.head=H;l.base=B;assert(r.begin(l,rd));for(unsigned j=0;j<N;++j){auto a=h;h=n[j];r.alloc(a,100+j,1,0,rd,a,0x3ffe9000);}assert(r.full.active&&r.full.entered==1&&r.full.current(117)==10);
  for(unsigned j=0;j<20;++j)r.alloc(0,120+j,1,0,rd,0,0x3ffe9000);assert(r.c.dropped>0&&!r.suspectPending);
  n[0]=h;h=B;r.recycle(B,1,307,2);assert(r.full.exited==1&&r.full.longest==200&&r.slots[0].maxAge==207);
  auto pre=h;h=n[0];r.alloc(0,400,1,0,rd,pre,0x40000001);assert(r.c.removed==1&&r.c.highPb==1&&r.suspectPending==3&&r.suspect[0].id==21&&r.suspect[1].id==21);r.alloc(0,401,1,0,rd,0,0x40000002);assert(r.suspect[1].id==21);
  std::cout<<"PASS full intervals, micros rollover, per-slot max, independent first suspects despite exhausted queue\n";
}
