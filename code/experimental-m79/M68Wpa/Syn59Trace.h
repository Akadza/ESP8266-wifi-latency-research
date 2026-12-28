#pragma once
#include <Arduino.h>
#include <lwip/pbuf.h>
#include <stdio.h>
#include "Syn59Probe.h"
namespace Syn59Probe {
enum Stage:uint8_t {ETH,IP4,GLUE_IN,GLUE_OUT,STAGES};
struct Event {uint32_t cycle,us,seq,ack; int32_t rc; uint16_t port; uint8_t stage; int8_t iface;};
static_assert(sizeof(Event)==24,"SYN59 event layout");
static constexpr uint32_t CAP=64;
static Event ring[CAP];
static uint32_t head=0,tail=0,dropped=0,err=0,counts[STAGES]={},lastReport=0;
static bool enabled=false;
static void record(Stage s,const Packet& p,int iface=-1,int rc=0){
  if(!enabled)return;
  ++counts[s]; if(head-tail>=CAP){++dropped;return;}
  uint32_t cy;
#ifdef TX60_HOST_TEST
  cy=micros()*80U;
#else
  __asm__ __volatile__("rsr.ccount %0":"=a"(cy));
#endif
  ring[head&(CAP-1)]={cy,micros(),p.seq,p.ack,rc,p.port,uint8_t(s),int8_t(iface)};
  ++head;
}
static void inspect(Stage s,struct pbuf* p){
  if(!enabled||!p)return;
  uint8_t prefix[94];const uint16_t total=p->tot_len;
  const uint16_t n=total<sizeof(prefix)?total:sizeof(prefix);
  Packet q{};
  if(n&&pbuf_copy_partial(p,prefix,n,0)==n&&parse(prefix,n,total,s==ETH,false,q))record(s,q);
}
static bool txIn(int iface,const void* p,size_t n,Packet& q){
  if(!enabled||!parse(static_cast<const uint8_t*>(p),n,n,true,true,q))return false;
  record(GLUE_IN,q,iface);return true;
}
static void begin(){enabled=true;lastReport=millis();Serial.println("[SYN59START] v=1 stages=ETH/IP4/GLUE_IN/GLUE_OUT fields=stage,cycle,us,port,seq,ack,iface,rc");}
static void drain(){
  static const char* names[]={"ETH","IP4","GLUE_IN","GLUE_OUT"};
  for(unsigned i=0;i<4&&head!=tail;i++){
    const Event& e=ring[tail&(CAP-1)];char line[128];
    const int n=snprintf(line,sizeof(line),"[SYN59] %s %08lx %lu %u %08lx %08lx %d %ld\n",names[e.stage],(unsigned long)e.cycle,(unsigned long)e.us,unsigned(e.port),(unsigned long)e.seq,(unsigned long)e.ack,int(e.iface),(long)e.rc);
    if(n<=0||n>=int(sizeof(line))){++err;++tail;continue;}
    if(Serial.availableForWrite()<n)break;
    if(Serial.write(reinterpret_cast<const uint8_t*>(line),size_t(n))!=size_t(n))++err;
    ++tail;
  }
  const uint32_t now=millis();
  if(uint32_t(now-lastReport)>=5000){char line[128];const int n=snprintf(line,sizeof(line),"[SYN59STAT] seen=%lu/%lu/%lu/%lu lost=%lu q=%lu err=%lu\n",(unsigned long)counts[0],(unsigned long)counts[1],(unsigned long)counts[2],(unsigned long)counts[3],(unsigned long)dropped,(unsigned long)(head-tail),(unsigned long)err);
    if(n>0&&n<int(sizeof(line))&&Serial.availableForWrite()>=n){if(Serial.write(reinterpret_cast<const uint8_t*>(line),size_t(n))==size_t(n))lastReport=now;else ++err;}
  }
}
}
