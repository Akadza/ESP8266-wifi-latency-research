#include "../code/mitigations/M73Core.h"
#include <cassert>
int main() {
    assert(M73::newer(0x0000,0xfff0));
    assert(M73::newer(0x0010,0xfff0));
    assert(!M73::newer(0xfff0,0x0000));
    assert(!M73::newer(0x0000,0x0000));
    assert(!M73::newer(0x8000,0x0000));
    for(unsigned prev=0;prev<65536;prev++) {
        assert(M73::newer(uint16_t(prev+16),uint16_t(prev)));
        assert(!M73::newer(uint16_t(prev-16),uint16_t(prev)));
    }
}
