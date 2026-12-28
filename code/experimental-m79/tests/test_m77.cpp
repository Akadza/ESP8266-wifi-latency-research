#include "M77Core.h"
#include "M66TraceCore.h"
#include <cassert>
#include <iostream>
using namespace M77;
int main(){
 uint8_t b[96]{};b[12]=8;b[14]=0x45;b[16]=0x04;b[17]=0x58;b[18]=0x24;b[19]=0xcc;b[23]=6;b[34]=0;b[35]=80;b[36]=0xc3;b[37]=0xf1;b[38]=0x12;b[41]=0x34;b[42]=0x56;b[45]=0x78;b[46]=0x50;b[47]=0x18;
 auto m=M66::parse(b,54,1126);assert(m.valid&M66::TcpIdentity);assert(m.tcpPayload==1072&&m.tcpSeq==0x12000034&&m.tcpAck==0x56000078&&m.destPort==0xc3f1&&m.ipId==0x24cc);
 auto bad=M66::parse(b,53,1126);assert(!(bad.valid&M66::TcpIdentity));
 b[20]=0x20;assert(!(M66::parse(b,54,1126).valid&M66::TcpIdentity));b[20]=0;
 b[46]=0x40;assert(!(M66::parse(b,54,1126).valid&M66::TcpIdentity));b[46]=0x60;assert(!(M66::parse(b,54,1126).valid&M66::TcpIdentity));assert(M66::parse(b,58,1126).tcpPayload==1068);
 Identity i{1,2,50000,10,1072,0x18,true};assert(track(i));i.payload=0;assert(!track(i));i.flags=0x12;assert(track(i));i.valid=false;assert(!track(i));
 assert(status(0x0200038a)==2&&status(0x0100038a)==1);
 assert(shortFail((63u<<8)|(23u<<14))==63&&longFail((63u<<8)|(23u<<14))==23);
 Journal j;j.head=j.tail=0xfffffff8u;Event e{};e.kind=TX;e.tx.valid=true;e.tx.gen=42;for(unsigned n=0;n<Journal::CAP;n++){e.tx.gen=n;assert(j.push(e));}assert(j.head-j.tail==Journal::CAP);assert(!j.push(e)&&j.lost==1&&j.tx==17);for(unsigned n=0;n<Journal::CAP;n++){assert(j.q[j.tail%Journal::CAP].tx.gen==n);++j.tail;}e.kind=APP;assert(j.push(e)&&j.app==1);e.kind=RTO;assert(j.push(e)&&j.rto==1);e.kind=TX;e.tx.valid=false;assert(j.push(e)&&j.unknown==1);
 std::cout<<"PASS M77 exact TX identity, bounded IPv4/TCP header, fragments/options, status bits, queue wrap and overflow\n";
}
