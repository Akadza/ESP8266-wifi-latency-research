#include "Pool61Core.h"
#include <cassert>
#include <iostream>
using namespace Pool61;
static constexpr uintptr_t H=0x3ffeca40,B=H+0x20;
struct Mem {uint32_t h=0,next[8]{};unsigned reads=0;uint32_t rd(uintptr_t p){++reads;if(p==H)return h;assert(p>=B+NEXT);auto d=p-B-NEXT;assert(d%STRIDE==0&&d/STRIDE<N);return next[d/STRIDE];} void full(){h=B;for(unsigned i=0;i<N;++i)next[i]=i+1<N?B+(i+1)*STRIDE:0;} uint32_t pop(){auto x=h;if(x)h=next[(x-B)/STRIDE];return x;} void push(unsigned i){next[i]=h;h=B+i*STRIDE;}};
int main(){Layout l;l.head=H;l.base=B;Mem m;m.full();auto rd=[&](uintptr_t a){return m.rd(a);};assert(l.valid()&&l.snapshot(rd).mask==255&&m.reads==18);Layout wrong=l;wrong.base+=4;m.reads=0;assert(wrong.snapshot(rd).flags==BAD_LAYOUT&&m.reads==0);m.next[7]=B;assert(l.snapshot(rd).flags==CYCLE);m.full();m.next[0]=0x60000000;assert(l.snapshot(rd).flags==BAD_PTR);m.full();
  Recorder r;assert(r.begin(l,rd));for(unsigned i=0;i<8;i++){auto h=m.h;auto eb=m.pop();r.alloc(eb,i+100,1,0,rd,h,0x3ffe9000);}assert(r.busy==255&&r.c.peak==8);
  for(unsigned i=0;i<6;i++)r.alloc(0,200+i,1,0,rd,0,0x3ffe9000);assert(r.c.captured==2&&r.c.dropped==4&&r.c.empty==6);
  r.alloc(0,210,1,99,rd,0,0x3ffe9000);r.alloc(0,211,1,100,rd,0,0x3ffe9000);r.alloc(0,212,1,101,rd,0,0x3ffe9000);assert(r.c.synCaptured==2&&r.c.synDropped==1&&r.head==4&&r.queue[2].synId==99&&r.queue[2].classification==1);r.tail=r.head;
  for(unsigned i=0;i<4;i++)r.alloc(0,300+i,1,0,rd,0,0x3ffe9000);assert(r.c.captured-r.c.synCaptured==4);r.tail=r.head;r.alloc(0,310,1,103,rd,0,0x3ffe9000);r.alloc(0,311,1,104,rd,0,0x3ffe9000);r.alloc(0,312,1,105,rd,0,0x3ffe9000);assert(r.c.synCaptured==4&&r.c.synDropped==2);
  r.progress(l.snapshot(rd));assert(!r.c.stallSamples);r.progress(l.snapshot(rd));assert(r.c.stallSamples==1);m.push(0);r.recycle(B,1,400,2);r.progress(l.snapshot(rd));assert(r.c.stallSamples==1);assert(r.recoveryReady==1&&r.recovery[0].age==300);for(unsigned i=1;i<8;i++){m.push(i);r.recycle(B+i*40,2,500,2);}assert(!r.busy&&r.c.r==8&&r.recoveryReady==255);r.progress(l.snapshot(rd));r.progress(l.snapshot(rd));assert(r.c.stallSamples==1);
  Recorder v;assert(v.begin(l,rd));auto before=m.h;m.pop();v.alloc(0,50,1,1,rd,before,0x40000001);assert(v.c.removed==1&&v.c.highPb==1&&v.c.mismatch==1&&v.queue[0].classification==2&&v.queue[0].preHead==before&&v.queue[0].input==0x40000001);v.alloc(0,51,1,0,rd,m.h,0x3ffe9000);assert(v.c.uncertain==1&&v.queue[1].classification==3);v.alloc(0,52,1,0,rd,0,0x3ffe9000);assert(v.c.uncertain==2);assert(v.c.empty+v.c.removed+v.c.uncertain==v.c.f);
  std::cout<<"PASS POOL62 bounded list, reserved SYN budget, progress, distinct failure observations and complete recovery\n";
}
