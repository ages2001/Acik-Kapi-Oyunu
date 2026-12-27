/*
 * rexcxx.cpp - RetroExtender OpenGL: the four C++ runtime functions Mesa's
 *              shader compiler needs, so that the C++ library (and with it a
 *              thread library) stays out of the DLL
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#include <stdlib.h>
void *operator new(size_t n) { return malloc(n ? n : 1); }
void *operator new[](size_t n) { return malloc(n ? n : 1); }
void operator delete(void *p) { free(p); }
void operator delete[](void *p) { free(p); }
extern "C" void __cxa_pure_virtual(void) { abort(); }
