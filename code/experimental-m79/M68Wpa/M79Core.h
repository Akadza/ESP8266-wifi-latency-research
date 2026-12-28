#pragma once
#include <stdint.h>
namespace M79 {
enum Kind : unsigned { Arm=1,Fetch,Lmac,Enable,Done,Idle,Start,Success,Error,AckTimeout,CtsTimeout,AllTimeout,Collision,RtsStart,RtsError,Tbtt,QueueState,End };
struct Entry { uint32_t cycle,p,a,b,states,tag; };
static constexpr unsigned CAP=64;
struct Ring {
 Entry items[CAP]; uint32_t head;
 inline __attribute__((always_inline)) void add(uint32_t c,uint32_t p,uint32_t a,uint32_t b,uint32_t states,uint32_t tag){
  volatile Entry& v=items[head&(CAP-1)];v.cycle=c;v.p=p;v.a=a;v.b=b;v.states=states;v.tag=tag;++head;
 }
};
struct Capture { Entry items[CAP];uint32_t gen,base,us,span,first,head,arm;uint8_t slot,count,flags; };
inline unsigned extent(uint32_t head,uint32_t arm,bool slow){
 const uint32_t n=head-arm; if(n>=CAP)return CAP;
 unsigned limit=unsigned(n)+ (slow?12U:4U);
 return limit>CAP?CAP:limit;
}
inline __attribute__((always_inline)) bool dram(uint32_t p,uint32_t n){return !(p&3U)&&p>=0x3ffe8000U&&p<=0x40000000U-n;}
}
