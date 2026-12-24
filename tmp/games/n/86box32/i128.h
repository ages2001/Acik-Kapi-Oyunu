/* 32-bit build of 86Box: clang has no __int128 there, but _BitInt(128) */
#define __SIZEOF_INT128__ 16
#define __int128 _BitInt(128)
#define __uint128_t unsigned _BitInt(128)
