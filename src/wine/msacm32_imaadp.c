/*
 * msacm32_imaadp.c - IMA ADPCM inside MSACM32.DLL (Wine's IMAADP32.ACM)
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#define NDEBUG
#define ADPCM_DriverProc rxa_imaadpcm_proc
#include "imaadp32.acm/imaadp32.c"
