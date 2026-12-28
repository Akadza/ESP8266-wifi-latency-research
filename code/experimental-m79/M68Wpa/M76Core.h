#pragma once
#include "M65Core.h"
namespace M76 {
// Only checked DRAM; non-pool links are not followed. An incomplete chain
// is an unknown suffix, not evidence that an EB is absent.
struct View {
 bool valid=false; uint8_t queued=0,current=0,done=0,state[8]{},incomplete=0,doneIncomplete=0;
 uint8_t queueIndex[8]{},currentIndex[8]{},bcnStart=0,bcnCount=0;
 bool same(const View& b)const{
  if(valid!=b.valid||queued!=b.queued||current!=b.current||done!=b.done||incomplete!=b.incomplete||doneIncomplete!=b.doneIncomplete||bcnStart!=b.bcnStart||bcnCount!=b.bcnCount)return false;
  for(unsigned i=0;i<8;i++)if(state[i]!=b.state[i]||queueIndex[i]!=b.queueIndex[i]||currentIndex[i]!=b.currentIndex[i])return false;
  return true;
 }
};
struct Layout {
 uintptr_t root=0,instances=0,beacon=0;
 bool valid()const{return !(root&3)&&!(instances&3)&&!(beacon&3)&&M65::dram(root,4)&&M65::dram(instances,0x120)&&(!beacon||M65::dram(beacon,4));}
 template<class R> static uint8_t chain(uint32_t p,Pool61::Layout pool,R rd,bool& complete){
  uint8_t mask=0;complete=false;
  for(unsigned i=0;p&&i<8;i++){
   const int k=pool.index(p);if(k<0||(mask&(1u<<k)))return mask;
   mask|=uint8_t(1u<<k);p=rd(p+32);
  }
  complete=!p;return mask;
 }
 template<class R> View once(Pool61::Layout pool,R rd)const{
  View v{};if(!valid()||!pool.valid())return v;
  const uintptr_t ctx=rd(root);if((ctx&3)||!M65::dram(ctx,0x16c))return v;
  for(unsigned q=0;q<8;q++){
   // ppFetchTxQFirstAvail: ctx+q*32+24; lmacTxFrame: instance+q*36.
   bool complete=false;uint8_t mask=chain(rd(ctx+32*q+24),pool,rd,complete);
   if(!complete)v.incomplete|=uint8_t(1u<<q);
   v.queued|=mask;
   for(unsigned k=0;k<8;k++)if(mask&(1u<<k))v.queueIndex[k]|=uint8_t(1u<<q);
   v.state[q]=uint8_t(rd(instances+36*q+16)>>8);
   const int k=pool.index(rd(instances+36*q));
   // SDK lmacIsIdle returns true exactly for state 0; pointer may be stale
   // while idle. Nonzero state is association, not proof RF is transmitting.
   if(k>=0&&v.state[q]){v.current|=uint8_t(1u<<k);v.currentIndex[k]|=uint8_t(1u<<q);}
  }
  bool complete=false;v.done=chain(rd(ctx+0x128),pool,rd,complete);v.doneIncomplete=!complete;
  if(beacon){uint32_t b=rd(beacon);v.bcnStart=uint8_t(b>>8);v.bcnCount=uint8_t(b>>16);}
  v.valid=rd(root)==ctx;return v;
 }
 template<class R> View snapshot(Pool61::Layout pool,R rd)const{
  View a=once(pool,rd),b=once(pool,rd);if(!a.valid||!a.same(b))a.valid=false;return a;
 }
};
struct Life {
 uint32_t gen=0,startUs=0,returnUs=0,lastSample=0,first[3]{},last[3]{},gap=0;
 uint16_t samples=0,invalid=0,count[3]{};
 uint8_t observed=0,qmask=0,lmask=0,incomplete=0,doneIncomplete=0,flags=0,bcnChanges=0,bcnStart=0,bcnCount=0;
 bool active=false,returned=false,sampled=false;
 int32_t rc=0;
};
struct Event {Life life{};uint32_t finishUs=0,age=0,pc=0;uint8_t slot=0,type=0;};
struct Recorder {
 static constexpr unsigned CAP=8;Life live[8]{};Event events[CAP]{};
 uint32_t head=0,tail=0,lost=0,mismatch=0,started=0,completed=0,invalid=0,overwrites=0;
 uint8_t activeMask=0;
 void start(unsigned k,uint32_t gen,uint32_t us){
  if(k>=8)return;
  auto& l=live[k];if(l.active&&l.gen==gen)return;
  if(l.active)++overwrites;
  l={};l.active=true;l.gen=gen;l.startUs=us;activeMask|=uint8_t(1u<<k);++started;
 }
 void returned(unsigned k,uint32_t gen,uint32_t us,int32_t rc){
  if(k>=8||!live[k].active||live[k].gen!=gen)return;
  auto& l=live[k];if(!l.returned){l.returned=true;l.returnUs=us;l.rc=rc;}
 }
 static void inc(uint16_t& n){if(n!=65535)++n;}
 void observe(View v,uint32_t us,uint8_t known){
  if(!v.valid)++invalid;
  for(unsigned k=0;k<8;k++)if((known&activeMask)&(1u<<k)){
   auto& l=live[k];if(!l.active)continue;
   uint32_t gap=us-(l.sampled?l.lastSample:l.startUs);if(gap>l.gap)l.gap=gap;
   l.lastSample=us;l.sampled=true;inc(l.samples);
   if(!v.valid){inc(l.invalid);continue;}
   l.incomplete|=v.incomplete;l.doneIncomplete|=v.doneIncomplete;
   l.qmask|=v.queueIndex[k];l.lmask|=v.currentIndex[k];
   if(l.samples>1&&(l.bcnStart!=v.bcnStart||l.bcnCount!=v.bcnCount)&&l.bcnChanges!=255)++l.bcnChanges;
   l.bcnStart=v.bcnStart;l.bcnCount=v.bcnCount;
   const uint8_t masks[]={v.queued,v.current,v.done};
   for(unsigned j=0;j<3;j++)if(masks[j]&(1u<<k)){
    if(!(l.observed&(1u<<j)))l.first[j]=us;
    l.observed|=uint8_t(1u<<j);l.last[j]=us;inc(l.count[j]);
   }
  }
 }
 void finish(unsigned k,uint32_t gen,uint32_t us,uint32_t age,uint8_t type,uint32_t pc){
  if(k>=8||!live[k].active)return;
  auto& l=live[k];if(l.gen!=gen){++mismatch;return;}
  const uint32_t gap=us-(l.sampled?l.lastSample:l.startUs);if(gap>l.gap)l.gap=gap;
  ++completed;
  if(age>=20000){if(head-tail>=CAP)++lost;else{events[head%CAP]={l,us,age,pc,uint8_t(k),type};++head;}}
  l.active=false;activeMask&=uint8_t(~(1u<<k));
 }
};
}
