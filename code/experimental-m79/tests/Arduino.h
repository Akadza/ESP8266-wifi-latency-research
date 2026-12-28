#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>
#define INPUT 0x00
#define OUTPUT 0x01
#define LOW 0x0
#define HIGH 0x1
#define RISING 0x01
#define FALLING 0x02
#define CHANGE 0x03
extern uint32_t hostMillis;
inline uint32_t millis(){return hostMillis;}
inline uint32_t micros(){return hostMillis*1000u;}
struct FakeSerial {
  int space=127;bool shortWrite=false;std::string log;
  int availableForWrite(){return space;}
  size_t write(const uint8_t* b,size_t n){if(shortWrite&&n)--n;log.append(reinterpret_cast<const char*>(b),n);return n;}
  void println(const char* s){log+=s;log+='\n';}
};
extern FakeSerial Serial;
