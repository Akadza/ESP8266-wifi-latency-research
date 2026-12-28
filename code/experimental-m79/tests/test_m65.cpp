#include "M65Core.h"
#include <cassert>
#include <map>
#include <iostream>
int main(){
 using namespace M65;
 const Pool61::Layout pool{0x3ffe9800,0x3ffe9820};
 const QueueLayout q{0x3ffea45c,0x3ffea630,0x3ffee4d0};
 std::map<uintptr_t,uint32_t> mem;
 auto rd=[&](uintptr_t a){assert((a&3)==0);return mem.at(a);};
 mem[q.control]=8|(3<<8)|(1<<16);mem[q.beacon]=0x00020100;
 mem[q.array+32]=pool.base;mem[q.array+36]=0x3fff0000;mem[q.array]=pool.base+40;
 auto s=q.snapshot(pool,rd);assert(s.valid&&s.mask==3&&s.other==1&&s.count==3&&s.start==1&&s.bcn==2);
 mem[q.control]=8|(3<<8)|(2<<16);assert(!q.snapshot(pool,rd).valid);
 mem[q.control]=8|(3<<8)|(1<<16);mem[q.array]=pool.base;assert(!q.snapshot(pool,rd).valid);
 mem[q.array]=pool.base+40;
 unsigned reads=0;auto unstable=[&](uintptr_t a){auto x=rd(a);if(a==q.control&&++reads==2)return x^0x100;return x;};assert(!q.snapshot(pool,unstable).valid);
 // New allocation generation; queue membership survives missed PP requeue.
 Tracker t;Meta m{0x0800,64,2,17};t.alloc(0,1,100,m,0x1234);t.pp(0,1,110,80,0x5678);t.ppResult(0,1,0);
 uint32_t gens[8]={1,1};t.observe(s,gens,1,1000);t.observe(s,gens,1,200000);
 t.recycle(0,1,200900,1,0x6789);assert(t.head==1&&t.events[0].life.generation==1&&t.events[0].life.qSamples==2&&t.events[0].age==200900&&t.events[0].life.meta.ether==0x0800);
 t.alloc(0,2,202000,{},0);t.ppResult(0,1,-1);t.recycle(0,2,200,2,0);assert(t.head==1); // no stale membership
 t.alloc(1,1,0xfffffff0,{},0);t.recycle(1,1,60000,1,0);assert(t.events[1].age==60000);
 t.alloc(2,1,0,{},0);t.recycle(2,2,100000,1,0);assert(t.bad==1);
 for(unsigned i=0;i<Tracker::CAP+2;i++){t.alloc(3,i+1,0,{},0);t.recycle(3,i+1,60000,1,0);}assert(t.head==Tracker::CAP&&t.dropped==4);
 // Ethernet classification is read-only and refuses split/invalid headers.
 uintptr_t pb=0x3ffe9000,payload=0x3ffe9100;mem[pb+4]=payload;mem[pb+8]=64|(64<<16);
 mem[payload]=0xffffffff;mem[payload+4]=0x0102ffff;mem[payload+8]=0;mem[payload+12]=0x00450008;mem[payload+16]=0;mem[payload+20]=0x11000000;
 auto md=metadata(pb,rd);assert(md.ether==0x0800&&md.len==64&&md.group==2);mem[pb+8]=64|(10<<16);assert(metadata(pb,rd).ether==0);
 std::cout<<"PASS M65 active-ring bounds, stable snapshots, generation, long-hold records, overflow and metadata\n";
}
