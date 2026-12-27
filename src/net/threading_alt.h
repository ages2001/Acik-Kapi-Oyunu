/*
 * threading_alt.h - REXNET.DLL: mbed TLS's mutexes are critical sections
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#ifndef RN_THREADING_ALT_H
#define RN_THREADING_ALT_H
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
typedef struct { CRITICAL_SECTION cs; int ok; } mbedtls_threading_mutex_t;
#endif
