#pragma once
#include <stdint.h>
#include "Pool61Core.h"
namespace M65 {
// SDK305 pp.o BSS: idx_to_be_use at count-1, cur_idx at count+1.
// Linked review must verify these and beacon symbols before upload.
static bool dram(uintptr_t p,unsigned n){return p>=0x3ffe8000U&&p<0x40000000U&&n<=0x40000000U-p;}
struct QueueView {
  bool valid=false;
  uint8_t mask=0,other=0,count=0,head=0,tail=0,start=0,bcn=0;
  uint32_t ptr[10]{};
};
struct QueueLayout {
  uintptr_t control=0,array=0,beacon=0;
  bool valid()const{return !(control&3)&&!(array&3)&&!(beacon&3)&&dram(control,4)&&dram(array,40)&&dram(beacon,4);}
  template<class R> QueueView once(Pool61::Layout pool,R rd)const{
    QueueView v{};if(!valid()||!pool.valid())return v;
    const uint32_t c=rd(control),b=rd(beacon);
    v.head=uint8_t(c);v.count=uint8_t(c>>8);v.tail=uint8_t(c>>16);v.start=uint8_t(b>>8);v.bcn=uint8_t(b>>16);
    if(v.head>=10||v.tail>=10||v.count>10||(v.head+v.count)%10!=v.tail)return v;
    for(unsigned i=0;i<v.count;++i){
      const uint32_t p=rd(array+4*((v.head+i)%10));
      if((p&3)||!dram(p,40))return v;
      for(unsigned j=0;j<i;++j)if(v.ptr[j]==p)return v;
      v.ptr[i]=p;const int k=pool.index(p);if(k<0)++v.other;else v.mask|=uint8_t(1U<<k);
    }
    v.valid=true;return v;
  }
  template<class R> QueueView snapshot(Pool61::Layout pool,R rd)const{
    QueueView a=once(pool,rd),b=once(pool,rd);
    if(!b.valid||a.head!=b.head||a.tail!=b.tail||a.count!=b.count||a.start!=b.start||a.bcn!=b.bcn)a.valid=false;
    for(unsigned i=0;i<a.count&&i<10;++i)if(a.ptr[i]!=b.ptr[i])a.valid=false;
    return a;
  }
};
struct Meta {uint16_t ether=0,len=0;uint8_t group=0,proto=0;};
// Only invoked on the verified output_pbuf allocation callsite before real
// alloc. SDK pbuf header has payload+4, total/segment lengths+8/+10.
// Read at most Ethernet header and IPv4 protocol byte, never payload/keys.
template<class R> Meta metadata(uintptr_t pb,R rd){
  if((pb&3)||!dram(pb,12))return {};
  const uintptr_t p=rd(pb+4);const uint32_t n=rd(pb+8);const unsigned total=n&65535,seg=n>>16;
  if(seg<14||seg>total||total>2304||!dram(p,14))return {};
  auto byte=[&](unsigned i){const uintptr_t a=p+i;return uint8_t(rd(a&~uintptr_t(3))>>((a&3)*8));};
  // aligned reads must stay in DRAM, including trailing aligned word.
  const unsigned readLen=seg>=24?24:14;
  const uintptr_t lo=p&~uintptr_t(3),hi=(p+readLen+3)&~uintptr_t(3);
  if(!dram(lo,hi-lo))return {};
  Meta m{};m.len=uint16_t(total);m.ether=uint16_t((unsigned(byte(12))<<8)|byte(13));
  if(byte(0)&1U){bool broadcast=true;for(unsigned i=0;i<6;++i)broadcast= broadcast&&byte(i)==255;m.group=broadcast?2:1;}
  if(m.ether==0x0800&&seg>=24&&(byte(14)>>4)==4)m.proto=byte(23);
  return m;
}
struct Life {
  uint32_t generation=0,allocUs=0,allocPc=0,ppUs=0,ppPc=0,firstQ=0,lastQ=0,qSamples=0;
  uint32_t synId=0,lastPP=0,lastPc=0; uint16_t ppN=0;
  Meta meta{};uint16_t frameLen=0;uint8_t firstStart=0,firstBcn=0,lastStart=0,lastBcn=0,peakQ=0;
  bool active=false,ppSeen=false,ppDone=false;int32_t ppRc=0;
};
struct Event {Life life{};uint32_t age=0,recyclePc=0;uint8_t slot=0,type=0;};
struct Tracker {
  static constexpr unsigned CAP=32;static constexpr uint32_t MIN_AGE=50000;
  Life slots[8]{};Event events[CAP]{};
  uint32_t head=0,tail=0,dropped=0,bad=0,samples=0,invalid=0,untracked=0,completed=0;
  void alloc(unsigned k,uint32_t gen,uint32_t us,Meta m,uint32_t pc,uint32_t sid=0){if(k>=8)return;if(slots[k].active)++bad;Life& l=slots[k];l={};l.active=true;l.generation=gen;l.allocUs=us;l.meta=m;l.allocPc=pc;l.synId=sid;}
  void pp(unsigned k,uint32_t gen,uint32_t us,uint16_t len,uint32_t pc){if(k>=8)return;Life& l=slots[k];if(!l.active||l.generation!=gen)return;if(l.ppN!=65535)++l.ppN;l.lastPP=us;l.lastPc=pc;if(!l.ppSeen){l.ppSeen=true;l.ppUs=us;l.ppPc=pc;l.frameLen=len;}}
  void ppResult(unsigned k,uint32_t gen,int32_t rc){if(k>=8)return;Life& l=slots[k];if(l.active&&l.generation==gen&&l.ppSeen&&!l.ppDone){l.ppDone=true;l.ppRc=rc;}}
  void observe(const QueueView& v,const uint32_t* gen,uint8_t known,uint32_t us){
    ++samples;if(!v.valid){++invalid;return;}
    for(unsigned i=0;i<8;++i)if(v.mask&(1U<<i)){
      Life& l=slots[i];if(!(known&(1U<<i))||!l.active||l.generation!=gen[i]){++untracked;continue;}
      if(!l.qSamples){l.firstQ=us;l.firstStart=v.start;l.firstBcn=v.bcn;}
      ++l.qSamples;l.lastQ=us;l.lastStart=v.start;l.lastBcn=v.bcn;if(v.count>l.peakQ)l.peakQ=v.count;
    }
  }
  void recycle(unsigned k,uint32_t gen,uint32_t age,uint8_t type,uint32_t pc){
    if(k>=8)return;Life& l=slots[k];if(!l.active||l.generation!=gen){++bad;l.active=false;return;}
    ++completed;if(age>=MIN_AGE||l.qSamples||l.synId){if(head-tail>=CAP)++dropped;else{events[head%CAP]={l,age,pc,uint8_t(k),type};++head;}}l.active=false;
  }
};
}
