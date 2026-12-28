#include <stdint.h>
#define MEMAT 0x21000000u
typedef struct { uint64_t r[16], fl, x[32], mem[16]; } ST;
typedef struct { uint32_t form, undef, len, sig; uint8_t insn[16]; ST in, out; } VEC;
