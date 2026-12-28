#pragma once
#include <stdint.h>
#include <cstring>
struct pbuf { uint16_t tot_len; const uint8_t* payload; };
inline uint16_t pbuf_copy_partial(pbuf* p, void* dst, uint16_t n, uint16_t off){if(off>p->tot_len||n>p->tot_len-off)return 0;std::memcpy(dst,p->payload+off,n);return n;}
