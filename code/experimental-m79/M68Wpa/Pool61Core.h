#pragma once
#include <stdint.h>
#include <stddef.h>
namespace Pool61 {
// No raw SDK accesses here. Reader supplied by the target or host fixture.
static constexpr unsigned N=8, STRIDE=40, NEXT=32;
static constexpr uint8_t ALL=0xff;
static constexpr uint8_t BAD_PTR=1, CYCLE=2, UNSTABLE=4, BAD_LAYOUT=8;
struct List { uint32_t first=0, order=0; uint8_t mask=0, flags=0; };
// Decode only the verified LX106 L32R sites from the pinned SDK305 object.
// Instructions may straddle a word: all physical reads remain aligned.
// L32R displacement is a negative, 4-byte-scaled 16-bit immediate.
template<class Reader> static bool literalSite(uintptr_t fn,unsigned off,uint8_t op,Reader rd,uintptr_t& addr){
  if(fn<0x40200020U||fn>0x402fff00U||(fn&3U)||off>0x40U)return false;
  const uintptr_t pc=fn+off, w=pc&~uintptr_t(3);
  const unsigned shift=unsigned(pc&3U)*8;
  uint32_t ins=rd(w)>>shift;
  if(shift>8)ins|=rd(w+4)<<(32-shift);
  if(uint8_t(ins)!=op)return false;
  const int32_t delta=(int32_t((ins>>8)&0xffffU)-65536)*4;
  const uintptr_t lit=((pc+3)&~uintptr_t(3))+delta;
  if(lit<fn-32||lit>fn-4||(lit&3U))return false;
  addr=lit;return true;
}
struct Layout {
  uintptr_t head=0, base=0;
  bool valid() const {
    // These are exact NONOS SDK305 object-layout offsets, NOT old linked
    // addresses. Before flashing verify the new ELF literals and .bss range.
    return head>=0x3ffe8000U && head<=0x3fffffffU-0xaa4U &&
      (head&3U)==0 && base==head+0x20U;
  }
  int index(uintptr_t p) const {
    if(p<base || p-base>=N*STRIDE || (p-base)%STRIDE) return -1;
    return int((p-base)/STRIDE);
  }
  template<class Reader> List once(Reader rd) const {
    List l{};if(!valid()){l.flags=BAD_LAYOUT;return l;}
    uintptr_t p=rd(head);l.first=uint32_t(p);
    for(unsigned i=0;p && i<N;++i){
      const int j=index(p);if(j<0){l.flags=BAD_PTR;return l;}
      const uint8_t bit=uint8_t(1U<<j);if(l.mask&bit){l.flags=CYCLE;return l;}
      l.mask|=bit;l.order|=uint32_t(j)<<(3*i);p=rd(p+NEXT);
    }
    if(p)l.flags=index(p)<0?BAD_PTR:CYCLE;
    return l;
  }
  template<class Reader> List snapshot(Reader rd) const {
    List a=once(rd),b=once(rd);
    if(a.first!=b.first||a.mask!=b.mask||a.order!=b.order||a.flags!=b.flags)a.flags|=UNSTABLE;
    return a;
  }
};
// Times in micros(), modulo 2^32. Age is unknown for slots already held at
// initial snapshot. No assumptions about ownership from a missing wrapper.
struct Slot {
  uint32_t allocUs=0, recycleUs=0, allocPc=0, recyclePc=0;
  uint32_t allocN=0, recycleN=0, lastAge=0, maxAge=0, synId=0;
};
struct Counts {
  uint32_t a=0,r=0,f=0,invalid=0,dupA=0,dupR=0,wrongType=0;
  uint32_t checks=0,snapBad=0,mismatch=0,peak=0,unknownAge=0;
  uint32_t captured=0,dropped=0,printed=0,writeErr=0;
  uint32_t synCaptured=0,synDropped=0,empty=0,removed=0,uncertain=0,highPb=0,stallSamples=0;
};
struct Failure {
  uint32_t id=0,us=0,pc=0,synId=0,preHead=0,input=0;
  uint8_t classification=0;
  List actual{};uint8_t busy=0,ageKnown=0;
  Slot slots[N]{};
};
struct Recovery { uint32_t us=0,pc=0,age=0;uint8_t known=0,type=0,changed=0; };
// Full intervals are from observed successful wrapper transitions, not RF time.
struct FullStats {
  uint32_t entered=0, exited=0, start=0, longest=0, total=0;
  bool active=false;
  void enter(uint32_t us){if(!active){active=true;start=us;++entered;}}
  void leave(uint32_t us){if(active){const uint32_t d=us-start;total+=d;if(d>longest)longest=d;active=false;++exited;}}
  uint32_t current(uint32_t us) const{return active?us-start:0;}
};
struct Suspect {
  uint32_t id=0,us=0,pc=0,sid=0,pre=0,input=0;
  uint8_t free=0,busy=0,flags=0,cls=0;
};
struct Recorder {
  static constexpr unsigned CAP=4, MAX_CAPTURE=4;
  Layout layout{};bool enabled=false;
  uint8_t busy=0,ageKnown=0;
  Slot slots[N]{};Counts c{};List initial{};
  FullStats full{}; Suspect suspect[2]{}; uint8_t suspectPending=0;
  Failure queue[CAP]{};uint32_t head=0,tail=0;
  bool prevBusyValid=false;uint32_t prevReturns=0;
  uint8_t prevBusy=0;
  // First refusal only: first observed recycle per missing slot. If a slot
  // is allocated again before its recycle is seen, mark generation changed.
  uint8_t recoveryWait=0,recoveryReady=0,recoveryChanged=0,recoverySent=0,recoveryErr=0;
  Recovery recovery[N]{};
  static unsigned pop(uint8_t v){unsigned n=0;for(;v;v=uint8_t(v&(v-1U)))++n;return n;}
  template<class Reader> bool begin(Layout l,Reader rd){
    layout=l;initial=l.snapshot(rd);
    if(initial.flags)return false;
    busy=uint8_t(~initial.mask);c.peak=pop(busy);enabled=true;return true;
  }
  void check(List s){++c.checks;if(s.flags){++c.snapBad;return;}if(uint8_t(~s.mask)!=busy)++c.mismatch;}
  // Periodic passive progress observation, not a proof of a stuck descriptor.
  void progress(List s){
    const bool valid=!s.flags&&uint8_t(~s.mask)==busy;
    if(valid&&busy&&prevBusyValid&&prevBusy==busy&&prevReturns==c.r)++c.stallSamples;
    prevBusyValid=valid&&busy;prevBusy=busy;prevReturns=c.r;
  }
  template<class Reader> void alloc(uintptr_t p,uint32_t us,uint32_t pc,uint32_t synId,Reader rd,uint32_t preHead=0,uint32_t input=0){
    if(!enabled)return;
    ++c.a;
    if(!p){++c.f;List s=layout.snapshot(rd);check(s);
      if(c.f==1)recoveryWait=s.flags?busy:uint8_t(~s.mask);
      // Distinct observations, never a proof of the branch taken inside the SDK.
      uint8_t cls=3;
      if(!s.flags && !preHead && !s.mask) {cls=1;++c.empty;}
      else if(!s.flags && layout.index(preHead)>=0 && !(s.mask&(1U<<layout.index(preHead))) && !(busy&(1U<<layout.index(preHead)))) {cls=2;++c.removed;}
      else ++c.uncertain;
      if(input>0x40000000U)++c.highPb;
      // Independent, first-only evidence: cannot be consumed by startup NULLs.
      for(unsigned k=0;k<2;++k){
        if(suspect[k].id || !(k==0 ? cls==2 : input>0x40000000U))continue;
        Suspect& e=suspect[k];e.id=c.f;e.us=us;e.pc=pc;e.sid=synId;e.pre=preHead;e.input=input;
        e.free=s.mask;e.busy=busy;e.flags=s.flags;e.cls=cls;suspectPending|=uint8_t(1U<<k);
      }
      // Reserve two queue slots and a separate per-boot budget for matched SYNACKs.
      if(synId ? (c.synCaptured>=MAX_CAPTURE||head-tail>=CAP) : (c.captured-c.synCaptured>=MAX_CAPTURE||head-tail>=CAP-2)){
        ++c.dropped;if(synId)++c.synDropped;return;
      }
      Failure& f=queue[head%CAP];f.id=c.f;f.us=us;f.pc=pc;f.synId=synId;f.actual=s;f.busy=busy;f.ageKnown=ageKnown;f.preHead=preHead;f.input=input;f.classification=cls;
      for(unsigned j=0;j<N;++j)f.slots[j]=slots[j];
      ++head;++c.captured;if(synId)++c.synCaptured;return;
    }
    const int j=layout.index(p);if(j<0){++c.invalid;return;}
    const uint8_t bit=uint8_t(1U<<j);if(busy&bit)++c.dupA;
    const bool wasFull=busy==ALL;
    if(recoveryWait&bit)recoveryChanged|=bit;
    busy|=bit;ageKnown|=bit;Slot& s=slots[j];++s.allocN;s.allocUs=us;s.allocPc=pc;s.synId=synId;
    const unsigned n=pop(busy);if(n>c.peak)c.peak=n;
    if(!wasFull&&busy==ALL)full.enter(us);
  }
  void recycle(uintptr_t p,uint32_t type,uint32_t us,uint32_t pc){
    if(!enabled)return;
    const int j=layout.index(p);
    // SDK recycle kinds 1 and 2 use the SAME list head. Other kinds should
    // not receive a type-1 slot; count anomalies without changing shadow.
    if(type!=1&&type!=2){if(j>=0)++c.wrongType;return;}
    ++c.r;if(j<0){++c.invalid;return;}
    const uint8_t bit=uint8_t(1U<<j);Slot& s=slots[j];
    if(!(busy&bit))++c.dupR;
    if(recoveryWait&bit){Recovery& r=recovery[j];r.us=us;r.pc=pc;r.known=(ageKnown&bit)!=0;r.age=r.known?uint32_t(us-s.allocUs):0;r.type=uint8_t(type);r.changed=(recoveryChanged&bit)!=0;recoveryWait&=uint8_t(~bit);recoveryReady|=bit;}
    if(ageKnown&bit){s.lastAge=uint32_t(us-s.allocUs);if(s.lastAge>s.maxAge)s.maxAge=s.lastAge;}
    else ++c.unknownAge;
    if(busy==ALL&&(busy&bit))full.leave(us);
    busy&=uint8_t(~bit);ageKnown&=uint8_t(~bit);++s.recycleN;s.recycleUs=us;s.recyclePc=pc;
  }
};
}
