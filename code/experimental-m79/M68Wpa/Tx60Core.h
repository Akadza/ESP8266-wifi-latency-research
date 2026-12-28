#pragma once
#include <stdint.h>
#include <stddef.h>
#include "Syn59Probe.h"

// Only synchronous network-task context. No SDK memory dereferences, locks,
// allocation, logging or yield. Counters are not global SDK statistics.
namespace Tx60 {
enum Flag : uint8_t { MULTI=1, NESTED=2, CALLER=4, TX60_INPUT_MISMATCH=8, MISSING=16, INCONSISTENT=32 };
struct Sample {
  uint32_t id, seq, ack;
  int32_t glueRc, outputRc, ppRc;
  uint32_t outputCaller;
  uint16_t port, allocDelta, ppDelta;
  uint8_t outputN, allocN, allocNull, ppN, sameEb, flags;
};
struct Context {
  Sample s{};
  bool insideOutput=false;
  uintptr_t input=0, eb=0;
};
struct Counts {
  uint32_t g=0,ge=0,o=0,oe=0,a=0,an=0,p=0,pe=0,no=0,np=0,bad=0;
  uint32_t lost=0,printed=0,err=0,details=0,detailErr=0;
};
struct Recorder {
  static constexpr uint32_t CAP=16;
  Context* active=nullptr;
  bool allDetails=false;
  Counts c{};
  Sample queue[CAP]{};
  uint32_t head=0,tail=0;
  Context* enter(Context& x,bool match,const Syn59Probe::Packet& key) {
    Context* old=active;
    if(old) old->s.flags|=NESTED;
    if(match){x.s.id=++c.g;x.s.port=key.port;x.s.seq=key.seq;x.s.ack=key.ack;active=&x;}
    else active=nullptr;
    return old;
  }
  static void bump(uint8_t& n,Sample& s) {if(n!=255) ++n;if(n>1) s.flags|=MULTI;}
  Context* outputEnter(uintptr_t caller,uintptr_t input) {
    Context* x=active;
    if(!x)return nullptr;
    if(x->insideOutput){x->s.flags|=NESTED;return nullptr;}
    // M59 low_level_output is IRAM. Exact two callers checked in M60 ELF.
    if(caller<0x40100000U||caller>=0x40108000U){x->s.flags|=CALLER;return nullptr;}
    bump(x->s.outputN,x->s);++c.o;
    x->s.outputCaller=uint32_t(caller);x->input=input;x->eb=0;x->insideOutput=true;
    return x;
  }
  void outputLeave(Context* x,int32_t rc) {
    if(!x||active!=x)return;
    x->s.outputRc=rc;if(rc)++c.oe;
    x->insideOutput=false;x->input=0;x->eb=0;
  }
  // Direct call sites must lie inside the real output function. M59 size 0x271.
  // Verify new size and both actual return PCs before Upload; do not infer from misses.
  static bool outputCaller(uintptr_t caller,uintptr_t base) {return caller>=base&&caller-base<0x271U;}
  Context* allocEnter(uintptr_t caller,uintptr_t base,uintptr_t input,uint32_t type) {
    Context* x=active;
    if(!x||!x->insideOutput||!outputCaller(caller,base))return nullptr;
    if(type!=1||!input||input!=x->input){x->s.flags|=TX60_INPUT_MISMATCH;return nullptr;}
    bump(x->s.allocN,x->s);++c.a;x->s.allocDelta=uint16_t(caller-base);return x;
  }
  void allocLeave(Context* x,uintptr_t eb) {
    if(!x||active!=x)return;
    x->eb=eb;if(!eb){if(x->s.allocNull!=255)++x->s.allocNull;++c.an;}
  }
  Context* ppEnter(uintptr_t caller,uintptr_t base,uintptr_t eb) {
    Context* x=active;
    if(!x||!x->insideOutput||!outputCaller(caller,base))return nullptr;
    bump(x->s.ppN,x->s);++c.p;x->s.ppDelta=uint16_t(caller-base);
    x->s.sameEb=uint8_t(eb!=0&&eb==x->eb);return x;
  }
  void ppLeave(Context* x,int32_t rc) {
    if(!x||active!=x)return;
    x->s.ppRc=rc;if(rc)++c.pe;
  }
  void leave(Context& x,Context* old,bool match,int32_t rc) {
    active=old;
    if(!match)return;
    Sample& s=x.s;s.glueRc=rc;if(rc)++c.ge;
    if(!s.outputN){++c.no;s.flags|=MISSING;}
    if(!s.ppN)++c.np;
    if((s.ppN&&(!s.allocN||s.allocNull))||(!rc&&s.outputN&&s.outputRc)||
       (!rc&&s.outputN&&!s.outputRc&&!s.allocN)||(s.ppN&&s.ppRc&&!s.outputRc)||
       (rc&&s.outputN&&!s.outputRc))s.flags|=INCONSISTENT;
    if(s.flags)++c.bad;
    // One first-call record proves runtime coverage; subsequent successful calls
    // contribute only counters.
    if(!allDetails&&s.id!=1&&!rc&&!s.outputRc&&!s.allocNull&&!s.ppRc&&!s.flags)return;
    ++c.details;
    if(head-tail>=CAP){++c.lost;return;}
    queue[head&(CAP-1)]=s;++head;
  }
};
}
