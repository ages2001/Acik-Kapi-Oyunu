/*
 * rexdw_pre.h - RetroExtender DirectWrite (REXDW): included before every Wine source file
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine's dwrite is written against Wine's own Windows headers; REXDW is
 * built with the mingw-w64 ones.  The few names that differ are supplied here.
 */
#ifndef REXDW_PRE_H
#define REXDW_PRE_H
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <windef.h>
#include <winbase.h>
#include <winerror.h>
#include <winnls.h>
#include <d2dbasetypes.h>      /* D2D_RECT_F, which dwrite_3.h uses */
#include <dcommon.h>

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
#endif
#ifndef E_NOT_VALID_STATE
#define E_NOT_VALID_STATE HRESULT_FROM_WIN32(ERROR_INVALID_STATE)
#endif
/* ntdll exports these only from Windows XP on (and as fastcall) */
#define RtlUshortByteSwap(x) ((USHORT)__builtin_bswap16((USHORT)(x)))
#define RtlUlongByteSwap(x)  ((ULONG)__builtin_bswap32((ULONG)(x)))
/* REXDW brings its own small C library (rexdwcrt.c, rexdwsys.c) */
wchar_t *rexdw_wcstok_s(wchar_t *str, const wchar_t *delim, wchar_t **ctx);
#define wcstok_s rexdw_wcstok_s
int rexdw_swprintf(wchar_t *buf, size_t cap, const wchar_t *fmt, ...);
#undef swprintf
#define swprintf rexdw_swprintf
#ifndef C_ASSERT
#define C_ASSERT(e) typedef char rexdw_c_assert_[(e) ? 1 : -1]
#endif
#endif
