/*
 * mp3dmod_late.c - MP3DMOD.DLL: what its MPEG audio decoder (libmpg123) wants of the C library
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#include <stdio.h>

/* its messages go to the standard error stream of a console; a DLL has none here */
FILE *__cdecl __acrt_iob_func(unsigned i) { return NULL; }
