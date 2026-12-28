#pragma once
#include "M77Core.h"
#include "M76Probe.h"
#ifndef TX60_HOST_TEST
extern "C" {
#include <lwip/tcp.h>
}
#endif
namespace M77 {
static Journal j;
static bool enabled=false;
static uint32_t lastReport=0,sent=0,err=0,skipped=0;
static void begin(){enabled=true;lastReport=millis();Serial.println("[M77READY] v=1");}
static void recycle(uintptr_t p,M65::PpToken t,uint32_t type,uint32_t pc){
 if(!enabled||t.slot<0||t.slot>=8)return;
 const auto& m=M66::journal.live[t.slot];
 if(!m.present||m.generation!=t.gen||m.meta.group!=M66::Individual||m.meta.protocol!=6||m.meta.sourcePort!=80)return;
 Identity id{m.meta.tcpSeq,m.meta.tcpAck,m.meta.destPort,m.meta.ipId,m.meta.tcpPayload,m.meta.tcpFlags,bool(m.meta.valid&M66::TcpIdentity)};
 if(!id.valid){++skipped;return;}if(!track(id))return;
 const auto& l=M76::rec.live[t.slot];
 const auto& raw=M68::live[t.slot];
 Completion c{};c.id=id;c.slot=uint8_t(t.slot);c.gen=t.gen;c.type=uint8_t(type);c.finish=micros();
 if(l.active&&l.gen==t.gen)c.start=l.startUs;
#ifndef TX60_HOST_TEST
 if(pc==reinterpret_cast<uintptr_t>(&__real_ppTxPkt)+M68::completionDelta&&raw.gen==t.gen&&raw.pre.valid){
  const auto post=M68::read(p,Pool61::readWord);
  if(post.valid&&post.ptr==raw.pre.ptr){c.valid=true;c.w0=post.w0;c.w4=post.w4;c.w12=post.w12;c.w16=post.w16;}
 }
#else
 (void)p;(void)pc;(void)raw;
#endif
 Event e{};e.kind=TX;e.tx=c;j.push(e);
}
// Capture application boundaries after return; no changes to timeouts or calls.
static void app(uint16_t port,uint32_t writeStart,uint32_t writeEnd,uint32_t stopStart,uint32_t stopEnd,uint32_t bytes,bool closed){
 if(!enabled)return;
 // All calls recorded; normally one small line per flow.
 Event e{};e.kind=APP;e.port=port;e.a=writeStart;e.b=writeEnd;e.c=stopStart;e.d=stopEnd;e.e=bytes;e.tag=closed;j.push(e);
}
#ifndef TX60_HOST_TEST
// Validate struct against actual SDK305 lwIP archive layout, as independently
// inspected in tcp_slowtmr/tcp_rexmit_rto_prepare/commit.
static_assert(offsetof(tcp_pcb,rtime)==68 && offsetof(tcp_pcb,rto)==84 &&
 offsetof(tcp_pcb,nrtx)==86 && offsetof(tcp_pcb,unsent)==128 &&
 offsetof(tcp_pcb,unacked)==132,"M77 lwIP PCB layout mismatch");
static void rto(tcp_pcb* p,uint8_t kind){
 if(!enabled)return;
 if(!p||!M65::dram(reinterpret_cast<uintptr_t>(p),sizeof(tcp_pcb))||(reinterpret_cast<uintptr_t>(p)&3)){++skipped;return;}
 if(p->local_port!=80)return;
 Event e{};e.kind=RTO;e.port=p->remote_port;e.tag=kind;e.a=micros();e.b=uint32_t(p->rto);
 e.c=uint32_t(int32_t(p->rtime));e.d=p->nrtx;e.e=p->lastack;e.f=p->snd_nxt;
 // capture list presence, not a dereference of segments, before original call
 e.tx.type=uint8_t((p->unsent?1:0)|(p->unacked?2:0));j.push(e);
}
#endif
static void drain(){
 if(!enabled)return;char b[128];int n=0;
 if(j.tail!=j.head){
  auto& v=j.q[j.tail%Journal::CAP];
  if(v.kind==TX){const auto& c=v.tx;const auto& i=c.id;
   n=snprintf(b,sizeof(b),"[M77TX] %u %08lx %04x %04x %08lx %08lx %u %02x %08lx %08lx %u %u %08lx %08lx %08lx\n",
    unsigned(c.slot),(unsigned long)c.gen,unsigned(i.port),unsigned(i.ipid),(unsigned long)i.seq,(unsigned long)i.ack,unsigned(i.payload),unsigned(i.flags),(unsigned long)c.start,(unsigned long)c.finish,unsigned(c.type),unsigned(c.valid),(unsigned long)c.w0,(unsigned long)c.w4,(unsigned long)c.w12);
  }else if(v.kind==APP)n=snprintf(b,sizeof(b),"[M77APP] %04x %08lx %08lx %08lx %08lx %lu %u\n",unsigned(v.port),(unsigned long)v.a,(unsigned long)v.b,(unsigned long)v.c,(unsigned long)v.d,(unsigned long)v.e,unsigned(v.tag));
  else n=snprintf(b,sizeof(b),"[M77RTO] %04x %u %08lx %lu %ld %lu %08lx %08lx %u\n",unsigned(v.port),unsigned(v.tag),(unsigned long)v.a,(unsigned long)v.b,(long)int32_t(v.c),(unsigned long)v.d,(unsigned long)v.e,(unsigned long)v.f,unsigned(v.tx.type));
  auto rc=Pool61::send(b,n,sizeof(b));if(rc==Pool61::WAIT)return;++j.tail;if(rc==Pool61::SENT)++sent;else ++err;return;
 }
 if(uint32_t(millis()-lastReport)<5000)return;
 n=snprintf(b,sizeof(b),"[M77STAT] tx=%lu rto=%lu app=%lu sent=%lu lost=%lu err=%lu unk=%lu skip=%lu q=%lu\n",(unsigned long)j.tx,(unsigned long)j.rto,(unsigned long)j.app,(unsigned long)sent,(unsigned long)j.lost,(unsigned long)err,(unsigned long)j.unknown,(unsigned long)skipped,(unsigned long)(j.head-j.tail));
 auto rc=Pool61::send(b,n,sizeof(b));if(rc!=Pool61::WAIT){lastReport=millis();if(rc==Pool61::WRITE_ERROR)++err;}
}
}
