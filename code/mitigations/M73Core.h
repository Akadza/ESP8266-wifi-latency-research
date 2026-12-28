#pragma once
#include <stdint.h>
namespace M73 {
static inline bool boundary(uint16_t sc){return (sc>>4)<=3 || (sc>>4)>=4092;}
static inline bool newer(uint16_t cur,uint16_t prev){const uint16_t d=uint16_t(cur-prev);return d!=0 && d<0x8000u;}
static inline bool stockReject(uint16_t cur,uint16_t prev,bool retry){return retry && cur<=prev;}
}
