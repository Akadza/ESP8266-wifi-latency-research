#include "M75Core.h"
#include <cassert>
#include <cstdio>
static void pkt(uint8_t* b,unsigned ip=20,unsigned tcp=20,unsigned data=0){
  for(unsigned i=0;i<128;++i)b[i]=0;
  b[12]=8;b[14]=uint8_t(0x40|ip/4);unsigned len=ip+tcp+data;
  b[16]=uint8_t(len>>8);b[17]=uint8_t(len);b[18]=0x12;b[19]=0x34;b[23]=6;
  b[26]=192;b[27]=168;b[28]=4;b[29]=2;b[30]=192;b[31]=168;b[32]=4;b[33]=1;
  auto t=b+14+ip;t[0]=0xc0;t[1]=1;t[3]=80;t[7]=3;t[11]=4;t[12]=uint8_t(tcp/4<<4);t[13]=data?0x18:0x10;
}
int main(){uint8_t b[128];M75::Packet p;pkt(b);
  assert(M75::parse(b,54,54,p)&&p.port==49153&&p.seq==3&&p.ack==4&&p.ipId==0x1234&&p.payload==0&&p.flags==0x10);
  pkt(b,20,20,75);assert(M75::parse(b,54,129,p)&&p.payload==75&&p.flags==0x18);
  pkt(b,60,24,4);assert(M75::parse(b,94,102,p)&&p.payload==4);
  assert(!M75::parse(b,93,102,p));assert(!M75::parse(b,94,101,p));
  pkt(b);b[47]=2;assert(!M75::parse(b,54,54,p));b[47]=0x11;assert(!M75::parse(b,54,54,p));b[47]=0x14;assert(!M75::parse(b,54,54,p));
  pkt(b);b[20]=0x20;assert(!M75::parse(b,54,54,p));pkt(b);b[37]=81;assert(!M75::parse(b,54,54,p));pkt(b);b[33]=3;assert(!M75::parse(b,54,54,p));
  pkt(b);b[46]=0x40;assert(!M75::parse(b,54,54,p));pkt(b);b[47]=0x18;assert(!M75::parse(b,54,54,p));
  assert(!M75::parse(nullptr,54,54,p));assert(!M75::parse(b,55,54,p));assert(!M75::parse(b,53,54,p));
  M75::Journal j;M75::Event e{};e.pkt.payload=0;e.status=2;
  for(unsigned i=0;i<32;++i){e.pkt.seq=i;j.add(e);}
  assert(j.peak==32&&j.matched==32&&j.front()->pkt.seq==0);
  e.pkt.payload=75;e.status=0;j.add(e);
  assert(j.lost==1&&j.data==1&&j.missing==1&&j.ack==32);
  for(unsigned i=0;i<32;++i){assert(j.front()->pkt.seq==i);j.pop(i!=0);}
  assert(!j.front()&&j.sent==31&&j.errors==1);
  j.head=j.tail=0xffffffffU;e.status=1;j.add(e);
  assert(j.head==0&&j.front()&&j.macMissing==1);j.pop(true);assert(!j.front());
  assert(j.ack+j.data==j.sent+j.errors+j.lost+j.head-j.tail);
  std::puts("PASS M75 ACK/data bounded parse, IP options, invalid lengths/flags/port/direction, bounded journal and rollover");
}
