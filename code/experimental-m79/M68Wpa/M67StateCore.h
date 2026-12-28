#pragma once
#include "M65Core.h"
namespace M67 {
// SDK305 verified M66 offsets. Never retain or follow an arbitrary EB.
// A task-context, double-read sample, not a locked snapshot or PM IRQ trace.
struct Node {
  uint32_t ptr=0, depth=0, limit=0, drops=0, aux=0, head=0, tail=0;
  uint16_t aid=0;
  uint8_t pm=0,mask=0,complete=0,tim=0;
  bool operator==(const Node& b)const{
    return ptr==b.ptr&&depth==b.depth&&limit==b.limit&&drops==b.drops&&aux==b.aux&&head==b.head&&tail==b.tail&&aid==b.aid&&pm==b.pm&&mask==b.mask&&complete==b.complete&&tim==b.tim;
  }
};
struct View {
  Node node[2]{};
  uint32_t rxHead=0,rxTail=0,waitHead=0,waitTail=0;
  uint8_t waitMask=0,waitComplete=0,bcnStart=0,bcnCount=0;
  bool valid=false;
  bool operator==(const View& b) const {
    return valid==b.valid&&node[0]==b.node[0]&&node[1]==b.node[1]&&rxHead==b.rxHead&&rxTail==b.rxTail&&waitHead==b.waitHead&&waitTail==b.waitTail&&waitMask==b.waitMask&&waitComplete==b.waitComplete;
  }
};
static bool aligned(uintptr_t p,unsigned n){return !(p&3)&&M65::dram(p,n);}
template<class R> static uint8_t chain(uint32_t p,Pool61::Layout pool,R rd,uint8_t& complete,unsigned& count){
  uint8_t mask=0;count=0;complete=0;
  while(p&&count<8){
    const int k=pool.index(p);if(k<0||(mask&(1U<<k)))return mask;
    mask|=uint8_t(1U<<k);++count;p=rd(p+32);
  }
  complete=!p;return mask;
}
struct Layout {
  uintptr_t ic=0,rxRoot=0;
  bool valid()const{return aligned(ic,0x6b4)&&aligned(rxRoot,4);}
  template<class R> View once(Pool61::Layout pool,R rd)const{
    View v{};if(!valid()||!pool.valid())return v;
    const auto vap=rd(ic+20),rx=rd(rxRoot);
    if(!aligned(vap,164)||!aligned(rx,0x138))return v;
    v.rxHead=rd(rx+0x130);v.rxTail=rd(rx+0x134);
    v.waitHead=rd(ic+0x1cc);v.waitTail=rd(ic+0x1d0);
    if((v.rxHead&&!aligned(v.rxHead,40))||!aligned(v.rxTail,4)||
       (v.waitHead&&!aligned(v.waitHead,40))||!aligned(v.waitTail,4))return v;
    unsigned n=0;v.waitMask=chain(v.waitHead,pool,rd,v.waitComplete,n);
    // Single-client AP can use slot 1 or 2; slot 0 is not a station.
    for(unsigned k=0;k<2;++k){
      Node& a=v.node[k];a.ptr=rd(vap+156+4*k);
      if(!a.ptr)continue;
      if(!aligned(a.ptr,0x138))return v;
      a.pm=(rd(a.ptr+8)>>4)&1; a.aid=(rd(a.ptr+24)>>16)&0x3fff;
      a.depth=rd(a.ptr+224);a.limit=rd(a.ptr+228);a.drops=rd(a.ptr+232);
      a.head=rd(a.ptr+236);a.tail=rd(a.ptr+240);a.aux=rd(a.ptr+244);
      if(a.depth>10||a.limit>10||a.depth>a.limit||
         (a.head&&!aligned(a.head,40))||(a.tail&&!aligned(a.tail,40)))return v;
      if(bool(a.head)!=bool(a.depth)||bool(a.tail)!=bool(a.depth))return v;
      a.mask=chain(a.head,pool,rd,a.complete,n);
      if(a.complete&&n!=a.depth)return v;
      // Only meaningful for AID 1..7; raw TIM byte for this range.
      a.tim=a.aid>=1&&a.aid<=7?uint8_t((rd(ic+0x1dc)>>a.aid)&1):2;
    }
    // Never use a cached heap pointer across calls. Root changes invalidate.
    if(vap!=rd(ic+20)||rx!=rd(rxRoot))return v;
    v.valid=true;return v;
  }
  template<class R> View snapshot(Pool61::Layout pool,R rd)const{
    View a=once(pool,rd),b=once(pool,rd);
    if(!a.valid||!(a==b))a.valid=false;
    return a;
  }
};
// Emit on changed observations, not each 1ms poll. Ignore raw queue pointer
// turnover when occupancy/membership is unchanged (pointer changes are not PM).
static bool sameState(const View& a,const View& b){
  if(!a.valid||!b.valid)return false;
  if(bool(a.rxHead)!=bool(b.rxHead)||bool(a.waitHead)!=bool(b.waitHead)||
     a.waitMask!=b.waitMask||a.waitComplete!=b.waitComplete)return false;
  for(unsigned k=0;k<2;++k)if(!(a.node[k]==b.node[k]))return false;
  return true;
}
struct Event {View view{};uint32_t us=0,sid=0;uint8_t reason=0,busy=0,known=0;bool compact=false;};
struct Recorder{
  static constexpr unsigned CAP=16;
  Event ring[CAP]{};View prev{};
  uint32_t head=0,tail=0,observed=0,invalid=0,lost=0,printed=0,err=0,last=0,maxGap=0;
  bool have=false;
  void sample(View v,uint32_t us,uint8_t reason,uint32_t sid,uint8_t busy,uint8_t known){
    ++observed;if(!v.valid)++invalid;
    const bool changed=v.valid&&(!have||!sameState(prev,v));
    if(!changed&&!reason)return;
    if(changed){have=true;prev=v;}
    if(head-tail>=CAP){++lost;return;}
    ring[head%CAP]={v,us,sid,reason,busy,known,!changed};++head;
  }
};
}
