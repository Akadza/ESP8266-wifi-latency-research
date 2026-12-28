#pragma once
#include <stdint.h>
#include <stddef.h>
namespace M77 {
struct Identity {uint32_t seq=0,ack=0;uint16_t port=0,ipid=0,payload=0;uint8_t flags=0;bool valid=false;};
struct Completion {
 Identity id{};uint32_t gen=0,start=0,finish=0,w0=0,w4=0,w12=0,w16=0;
 uint8_t slot=0,type=0;bool valid=false;
};
enum Kind:uint8_t {TX=1,RTO=2,APP=3};
struct Event {
 Kind kind=TX;Completion tx{};uint32_t a=0,b=0,c=0,d=0,e=0,f=0;
 uint16_t port=0;uint8_t tag=0;
};
struct Journal {
 static constexpr unsigned CAP=16;
 Event q[CAP]{};uint32_t head=0,tail=0,lost=0,tx=0,rto=0,app=0,unknown=0;
 bool push(const Event& v){
  if(v.kind==TX){++tx;if(!v.tx.valid)++unknown;}else if(v.kind==RTO)++rto;else ++app;
  if(head-tail>=CAP){++lost;return false;}q[head++%CAP]=v;return true;
 }
};
inline uint8_t status(uint32_t w12){return uint8_t(w12>>24);}
inline uint8_t shortFail(uint32_t w4){return uint8_t((w4>>8)&63);}
inline uint8_t longFail(uint32_t w4){return uint8_t((w4>>14)&63);}
inline bool track(const Identity& i){return i.valid&&i.port&&(i.payload||((i.flags&0x12)==0x12));}
}
