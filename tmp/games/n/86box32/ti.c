/* 128 bits to double: compiler-rt's function, which 32-bit libraries lack; the number comes as four words */
#include <stdint.h>
double __floattidf(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
    int neg = (int32_t) a3 < 0;
    double d;
    if (neg) {
        uint64_t lo = ((uint64_t) a1 << 32) | a0, hi = ((uint64_t) a3 << 32) | a2;
        lo = ~lo + 1; hi = ~hi + (lo == 0);
        a0 = (uint32_t) lo; a1 = (uint32_t) (lo >> 32); a2 = (uint32_t) hi; a3 = (uint32_t) (hi >> 32);
    }
    d = (((double) a3 * 4294967296.0 + a2) * 4294967296.0 + a1) * 4294967296.0 + a0;
    return neg ? -d : d;
}
