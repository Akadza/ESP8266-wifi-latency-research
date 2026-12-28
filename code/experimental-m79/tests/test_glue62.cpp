#define TX60_HOST_TEST
#include "M62Probe.h"
#include <cassert>
#include <iostream>
uint32_t hostMillis=0;
FakeSerial Serial;
namespace Tx60 {uintptr_t hostCaller=0x401051bf;bool hostTask=true;uintptr_t hostOutputBase=0x4021c650;}
namespace Pool61 {uintptr_t hostHead=0x3ffeca40,hostBase=hostHead+0x20;uint32_t h=0,next[8]{};uint32_t hostRead32(uintptr_t p){if(p==hostHead)return h;auto d=p-hostBase-NEXT;assert(d%STRIDE==0&&d/STRIDE<N);return next[d/STRIDE];}}
static uint8_t rx[54]{},tx[54]{};static pbuf input{54,rx};static netif nif;static int rc=0;static unsigned inCalls=0,outCalls=0;
static void make(uint8_t* b,bool out){b[12]=8;b[14]=0x45;b[16]=0;b[17]=40;b[23]=6;b[26]=192;b[27]=168;b[28]=4;b[29]=out?1:2;b[30]=192;b[31]=168;b[32]=4;b[33]=out?2:1;b[34]=out?0:0xc0;b[35]=out?80:0x01;b[36]=out?0xc0:0;b[37]=out?0x01:80;b[46]=0x50;b[47]=out?0x12:2;b[41]=out?55:33;b[45]=out?34:0;}
extern "C" err_t __real_ethernet_input_LWIP2(pbuf* p,netif* n){assert(p==&input&&n==&nif);++inCalls;pbuf ip{40,rx+14};return __wrap_ip4_input(&ip,n);}
extern "C" err_t __real_ip4_input(pbuf* p,netif* n){assert(p->tot_len==40&&n==&nif);return -3;}
extern "C" void* __real_esf_buf_alloc(uintptr_t p,uint32_t t,uintptr_t a3){assert(p==reinterpret_cast<uintptr_t>(&input)&&t==1&&a3==0);auto v=Pool61::h;if(v)Pool61::h=Pool61::next[(v-Pool61::hostBase)/40];return reinterpret_cast<void*>(uintptr_t(v));}
extern "C" uintptr_t __real_esf_buf_recycle(void* p,uint32_t t){assert(t==1);auto i=(reinterpret_cast<uintptr_t>(p)-Pool61::hostBase)/40;assert(i<8);Pool61::next[i]=Pool61::h;Pool61::h=uint32_t(reinterpret_cast<uintptr_t>(p));return 0xabcdef01;}
extern "C" int32_t __real_ppTxPkt(void* p){assert(p);return 0;}
extern "C" int32_t __real_ieee80211_output_pbuf(void* n,void* p){assert(n==&nif&&p==&input);Tx60::hostCaller=Tx60::hostOutputBase+0x9b;void* eb=__wrap_esf_buf_alloc(reinterpret_cast<uintptr_t>(p),1,0);if(!eb)return 1;Tx60::hostCaller=Tx60::hostOutputBase+0x23f;auto r=__wrap_ppTxPkt(eb);__wrap_esf_buf_recycle(eb,1);return r;}
extern "C" int __real_glue2esp_linkoutput(int iface,void* ref,void* d,size_t n){assert(iface==1&&ref==&input&&d==tx&&n==54);++outCalls;Tx60::hostCaller=0x401051bf;rc=__wrap_ieee80211_output_pbuf(&nif,&input);return rc?-13:0;}
int main(){using namespace Pool61;make(rx,false);make(tx,true);h=hostBase;for(unsigned i=0;i<8;i++)next[i]=i<7?hostBase+(i+1)*40:0;assert(M62::begin());assert(__wrap_ethernet_input_LWIP2(&input,&nif)==-3);assert(__wrap_glue2esp_linkoutput(1,&input,tx,54)==0);assert(Syn59Probe::counts[0]==1&&Syn59Probe::counts[1]==1&&Syn59Probe::counts[2]==1&&Syn59Probe::counts[3]==1);assert(Tx60::rec.c.g==1&&Tx60::rec.c.a==1&&Tx60::rec.c.p==1&&rec.c.r==1&&rec.busy==0);for(unsigned i=0;i<8;i++){Tx60::hostCaller=0x4021c6eb;assert(__wrap_esf_buf_alloc(reinterpret_cast<uintptr_t>(&input),1,0));}assert(__wrap_glue2esp_linkoutput(1,&input,tx,54)==-13);assert(Tx60::rec.c.ge==1&&rec.c.f==1&&rec.c.synCaptured==1&&rec.queue[0].synId==2);assert(rec.c.empty==1);Tx60::hostTask=false;assert(__wrap_glue2esp_linkoutput(1,&input,tx,54)==-13);assert(Tx60::rec.c.g==2&&rec.c.f==1);Tx60::hostTask=true;for(int i=0;i<20;i++)M62::drain();assert(Syn59Probe::tail==Syn59Probe::head&&rec.c.printed==1);assert(inCalls==1&&outCalls==3);// Emulate the synchronous active callback context, not a radio or SDK call.
M72::enabled=true;M72::Scope scope{};scope.match=true;scope.stamp.start=123;scope.stamp.end=130;scope.sdk=145;scope.stamp.mac={0x1230,9,16,true};M72::active=&scope;
rx[47]=0x10;hostMillis=1;assert(__wrap_ethernet_input_LWIP2(&input,&nif)==-3);
assert(M72::tcpJournal.ack==1&&M72::tcpJournal.matched==1);
auto ev=M72::tcpJournal.front();assert(ev&&ev->status==2&&ev->mac.sc==0x1230&&ev->host==123&&ev->sdk==145&&ev->eth==1000);
Serial.space=0;M72::drainSegments();assert(M72::tcpJournal.tail==0);
Serial.space=127;M72::drainSegments();assert(M72::tcpJournal.sent==1&&Serial.log.find("[M75RX] 2 c001")!=std::string::npos);
M72::active=nullptr;assert(__wrap_ethernet_input_LWIP2(&input,&nif)==-3);assert(M72::tcpJournal.missing==1&&M72::tcpJournal.front()->status==0);
Serial.shortWrite=true;M72::drainSegments();assert(M72::tcpJournal.errors==1);Serial.shortWrite=false;
std::cout<<"PASS M62 ingress/glue/alloc/output/PP/recycle chain, match, masked bypass and drain\n";}
