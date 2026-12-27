/*
 * rexcpl.h - what stands at the end of a Control Panel stand-in
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * file:  the DLL | REXCPL_HEAD | REXCPL_ITEM ... | REXCPL_TAIL
 * Written by REXRUND /CPLINFO, read by src/cpl/rexcpl.c and REXLDR.
 */
#ifndef REXCPL_H
#define REXCPL_H
#define REXCPL_MAGIC 0x31504352UL       /* "RCP1" */
typedef struct { DWORD count; DWORD depth; char ldr[MAX_PATH], real[MAX_PATH]; } REXCPL_HEAD;      /* depth: bits per pixel of the display the icons were made for */
typedef struct { DWORD size; char name[64], info[128]; DWORD cbicon; BYTE icon[1]; } REXCPL_ITEM;  /* size: of this one, a multiple of 4; icon: as in an RT_ICON resource */
typedef struct { DWORD magic, size; } REXCPL_TAIL;                                                 /* size: head and items */
#endif
