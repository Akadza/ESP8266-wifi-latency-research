#include "M76Core.h"
#include <cassert>
#include <map>
#include <iostream>
int main(){
 using namespace M76;
 Pool61::Layout pool{0x3ffe9000,0x3ffe9020};
 const uintptr_t root=0x3ffe8000,ctx=0x3ffe8100,instances=0x3ffe8400;
 std::map<uintptr_t,uint32_t> mem;
 auto rd=[&](uintptr_t a){assert(!(a&3));return mem[a];};
 Layout l{root,instances};mem[root]=ctx;
 mem[ctx+24]=pool.base;mem[pool.base+32]=pool.base+40;
 mem[instances+36]=pool.base;mem[instances+36+16]=0x100;
 mem[ctx+0x128]=pool.base+80;
 auto v=l.snapshot(pool,rd);
 assert(v.valid&&v.queued==3&&v.current==1&&v.done==4);
 assert(v.state[1]==1);
 mem[pool.base+40+32]=pool.base;v=l.snapshot(pool,rd);
 assert(v.valid&&v.incomplete!=0); // bounded cycle, not claimed absent
 mem[pool.base+40+32]=0;
 Recorder r; r.start(0,7,1000);r.returned(0,7,1100,0);
 v=l.snapshot(pool,rd);r.observe(v,2000,1);mem[ctx+24]=0;mem[instances+36]=0;mem[ctx+0x128]=pool.base;
 v=l.snapshot(pool,rd);r.observe(v,30000,1);
 r.finish(0,7,31000,30500,1,0x1234);
 assert(r.head==1&&r.events[0].life.first[0]==2000&&r.events[0].life.first[1]==2000&&r.events[0].life.first[2]==30000);
 assert(r.events[0].life.gap==28000&&r.events[0].life.returnUs==1100);
 r.start(0,8,0xfffffff0);r.finish(0,8,20,20,1,0);assert(r.head==1);
 r.start(0,9,100);r.finish(0,8,40000,40000,1,0);assert(r.mismatch==1&&r.live[0].gen==9);
 for(unsigned i=0;i<Recorder::CAP+1;i++){r.start(1,100+i,1000);r.finish(1,100+i,30000,29000,1,0);}
 assert(r.head==Recorder::CAP&&r.lost==2);
 std::cout<<"PASS M76 bounded queue membership, current/done, wrap, generation, overflow\n";
}
