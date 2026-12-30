#include "mini.h"
#undef assert
#define assert(x) ((x)?(void)0:mini_assert(#x,__FILE__,__LINE__))
