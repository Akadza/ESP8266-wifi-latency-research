#pragma once
#include <stdint.h>
namespace M78 {
enum Boundary : unsigned { Fetch=0, Lmac=1, Enable=2, Done=3, Stages=4 };
struct Stage { uint32_t first,last,count,context; };
struct Live { uint32_t active,gen,base,us; Stage stage[Stages]; };
struct Event {
 uint32_t gen,us,span,first[Stages],lastEnable,count[Stages],context;
 uint8_t slot,valid;
};
static inline __attribute__((always_inline)) void mark(volatile Stage& s,uint32_t delta,uint32_t ps){
 if(!s.count)s.first=delta;
 s.last=delta;
 if(s.count<255)++s.count;
 s.context|=(ps&0x1fU)?2U:1U;
}
inline bool plausible(const Event& e,uint32_t elapsed){
 if(elapsed>10000000U||e.span>800000000U)return false;
 const uint32_t cycleUs=e.span/80U;
 if(cycleUs>elapsed+2000U||elapsed>cycleUs+2000U)return false;
 for(unsigned i=0;i<Stages;i++)if(e.count[i]&&e.first[i]>e.span)return false;
 return !e.count[Enable]||(e.lastEnable>=e.first[Enable]&&e.lastEnable<=e.span);
}
struct Journal {
 static constexpr unsigned CAP=16;
 Event events[CAP]{};uint32_t head=0,tail=0,lost=0;
 bool push(const Event& e){if(head-tail>=CAP){++lost;return false;}events[head++%CAP]=e;return true;}
};
}
