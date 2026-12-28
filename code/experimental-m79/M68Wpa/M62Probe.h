#pragma once
#include <Arduino.h>
#include <lwip/err.h>
#include <lwip/pbuf.h>
#include <lwip/netif.h>
#include "Syn59Trace.h"
#include "Tx60Probe.h"
#include "M72Probe.h"
extern "C" {
err_t __real_ethernet_input_LWIP2(struct pbuf*,struct netif*);
err_t __real_ip4_input(struct pbuf*,struct netif*);
int __real_glue2esp_linkoutput(int,void*,void*,size_t);
}
namespace M62 {
static bool begin(){
  Pool61::begin(Tx60::taskContext());
  if(!Pool61::ready())return false;
  Tx60::begin();Syn59Probe::begin();return true;
}
static void drain(){if(Tx60::taskContext()){Syn59Probe::drain();Tx60::drain();Pool61::drain();}}
}
extern "C" err_t __wrap_ethernet_input_LWIP2(struct pbuf* p,struct netif* n){
  if(Tx60::taskContext()){
    Syn59Probe::Packet q{}; uint8_t prefix[94];
    if(p&&Syn59Probe::enabled){const uint16_t total=p->tot_len,n=total<sizeof(prefix)?total:sizeof(prefix);
      if(n&&pbuf_copy_partial(p,prefix,n,0)==n){
        if(Syn59Probe::parse(prefix,n,total,true,false,q)){
          M72::syn(q.port,q.seq); Syn59Probe::record(Syn59Probe::ETH,q); M67::sample(4,q.seq);
        }else if(M72::enabled){
          M75::Packet seg{};if(M75::parse(prefix,n,total,seg))M72::segment(seg);
        }
      }
    }
  }
  return __real_ethernet_input_LWIP2(p,n);
}
extern "C" err_t __wrap_ip4_input(struct pbuf* p,struct netif* n){
  if(Tx60::taskContext())Syn59Probe::inspect(Syn59Probe::IP4,p);
  return __real_ip4_input(p,n);
}
extern "C" int __wrap_glue2esp_linkoutput(int iface,void* ref,void* data,size_t len){
  if(!Tx60::taskContext())return __real_glue2esp_linkoutput(iface,ref,data,len);
  Syn59Probe::Packet syn{};
  const bool match=Syn59Probe::txIn(iface,data,len,syn);
  Tx60::Context tx{};
  const bool track=match||Tx60::rec.active;
  auto* prior=track?Tx60::rec.enter(tx,match,syn):nullptr;
  if(match)M67::sample(1,tx.s.id);
  const int rc=__real_glue2esp_linkoutput(iface,ref,data,len);
  if(match)M67::sample(2,tx.s.id);
  if(track)Tx60::rec.leave(tx,prior,match,rc);
  if(match)Syn59Probe::record(Syn59Probe::GLUE_OUT,syn,iface,rc);
  return rc;
}
