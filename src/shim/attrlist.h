/*
 * attrlist.h - the attribute list of STARTUPINFOEX and CreateRemoteThreadEx
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * As later systems lay it out (Wine's process test looks at it).
 */
#ifndef REX_ATTRLIST_H
#define REX_ATTRLIST_H
typedef struct { DWORD_PTR attr; SIZE_T size; PVOID value; } RXAL_ITEM;
typedef struct { DWORD mask, size, count, pad; DWORD_PTR unk; RXAL_ITEM a[1]; } RXAL;
#define RXAL_HEAD ((SIZE_T)(ULONG_PTR)((RXAL *)0)->a)
#endif
