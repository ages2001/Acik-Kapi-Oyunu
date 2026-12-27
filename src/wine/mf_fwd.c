/*
 * mf_fwd.c - MF.DLL's MFCreateSourceResolver, which is MFPLAT.DLL's: a jump,
 *            for Windows NT 3.1's loader follows no forwarders
 * by the Retro Driver Consortium (initial development: ages2001)
 */
__asm__(".globl _MF_CreateSourceResolver@4\n_MF_CreateSourceResolver@4:\n\tjmp *__imp__MFCreateSourceResolver@4\n");
