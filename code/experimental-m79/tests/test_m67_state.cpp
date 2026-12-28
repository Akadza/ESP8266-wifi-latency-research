#include "M67StateCore.h"
#include <cassert>
#include <map>
#include <iostream>
int main(){
 using namespace M67;
 const Pool61::Layout pool{0x3ffe9800,0x3ffe9820};
 Layout l{0x3ffee000,0x3ffe8048};const uint32_t vap=0x3fff0000,rx=0x3fff0200,ni=0x3fff0400;
 std::map<uintptr_t,uint32_t> m;
 auto rd=[&](uintptr_t a){assert(!(a&3));return m.at(a);};
 m[l.ic+20]=vap;m[l.rxRoot]=rx;m[rx+0x130]=0;m[rx+0x134]=rx+0x130;
 m[l.ic+0x1cc]=0;m[l.ic+0x1d0]=l.ic+0x1cc;m[l.ic+0x1dc]=0;
 m[vap+156]=ni;m[vap+160]=0;
 m[ni+8]=0;m[ni+24]=0xc0010000;m[ni+224]=0;m[ni+228]=10;m[ni+232]=0;
 m[ni+236]=0;m[ni+240]=0;m[ni+244]=0;
 auto v=l.snapshot(pool,rd);assert(v.valid&&v.node[0].aid==1&&!v.node[0].pm&&!v.rxHead);
 Recorder t;t.sample(v,1,0,0,0,0);t.sample(v,2,0,0,0,0);assert(t.head==1);
 m[ni+8]=16;m[ni+224]=1;m[ni+236]=m[ni+240]=pool.base;m[ni+244]=1;m[pool.base+32]=0;m[l.ic+0x1dc]=2;
 v=l.snapshot(pool,rd);assert(v.valid&&v.node[0].pm==1&&v.node[0].mask==1&&v.node[0].tim==1&&v.node[0].complete);
 t.sample(v,3,2,123,1,1);assert(t.head==2&&t.ring[1].sid==123);
 // Unknown queue entries are never dereferenced.
 m[ni+236]=m[ni+240]=0x3fff0600;
 v=l.snapshot(pool,rd);assert(v.valid&&!v.node[0].complete&&!v.node[0].mask);
 m[ni+236]=m[ni+240]=pool.base;
 m[pool.base+32]=pool.base;v=l.snapshot(pool,rd);assert(v.valid&&!v.node[0].complete);
 m[pool.base+32]=0;m[ni+224]=2;assert(!l.snapshot(pool,rd).valid);
 m[ni+224]=1;
 unsigned readCount=0;auto unstable=[&](uintptr_t a){uint32_t x=rd(a);if(a==ni+8&&++readCount==2)x^=16;return x;};
 assert(!l.snapshot(pool,unstable).valid);
 m[vap+156]=0x60000000;assert(!l.snapshot(pool,rd).valid);
 m[vap+156]=ni;
 for(unsigned i=0;i<20;i++){m[ni+8]=(i&1)*16;t.sample(l.snapshot(pool,rd),i+4,0,0,1,1);}
 assert(t.head==Recorder::CAP&&t.lost>0);
 M65::Tracker tx;tx.alloc(0,1,5,{},0x100,42);tx.pp(0,1,6,96,0x200);tx.ppResult(0,1,0);tx.pp(0,1,7,96,0x300);tx.recycle(0,1,10,1,0x400);
 assert(tx.head==1&&tx.events[0].life.synId==42&&tx.events[0].life.ppN==2&&tx.events[0].life.lastPc==0x300);
 std::cout<<"PASS M67 state: node PM/TIM, bounded queues, invalid/unstable, backpressure, SYN lifecycle\n";
}
