#include "M73Core.h"
#include <cassert>
int main(){assert(M73::boundary(0)&&M73::boundary(65520)&&!M73::boundary(64));assert(M73::stockReject(0,65520,true));assert(M73::newer(0,65520));assert(M73::newer(16,65520));assert(!M73::newer(16,16));assert(!M73::newer(65520,0));assert(!M73::stockReject(0,65520,false));}
