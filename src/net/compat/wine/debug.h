/*
 * wine/debug.h - REXNET.DLL: Wine's debug channels, written to RetroExtender's trace
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine's TRACE / WARN / FIXME / ERR go to ntdll's debug output, which exists
 * only in Wine.  In REXNET they go where REXCORE's and REXSHIM's lines go:
 * the file REX_TRACE names.
 *
 *   REX_TRACE=<file>                    ERR, FIXME, WARN (one line each)
 *   ... and REX_NETTRACE=1              TRACE as well (a DLL built with -DRN_TRACE)
 *
 * Without REX_TRACE nothing is formatted: each macro is one comparison.
 */
#ifndef RN_WINE_DEBUG_H
#define RN_WINE_DEBUG_H
#include <stdarg.h>
#ifdef REX_WINEDLL                  /* (tools/mkwine.sh; Wine's own header brings it as well: swprintf) */
#include <stdio.h>
#endif
#include <windef.h>
#include <winbase.h>
#include <guiddef.h>

#ifndef __WINE_PRINTF_ATTR
#define __WINE_PRINTF_ATTR(fmt, args) __attribute__((format(printf, fmt, args)))
#endif
extern int rn_dbg_level;           /* 0 off, 1 problems, 2 every call: rnmain.c */
int rn_dbg_printf(int cls, const char *chan, const char *func, const char *fmt, ...);
const char *rn_dbg_sprintf(const char *fmt, ...);
const char *rn_dbgstr_an(const char *s, int n);
const char *rn_dbgstr_wn(const WCHAR *s, int n);
const char *rn_dbgstr_guid(const GUID *g);

#define WINE_DEFAULT_DEBUG_CHANNEL(ch) static const char rn_dbch[] __attribute__((unused)) = #ch
#define WINE_DECLARE_DEBUG_CHANNEL(ch) static const char rn_dbch_##ch[] __attribute__((unused)) = #ch
#ifdef RN_TRACE
#define TRACE(...)        do { if (rn_dbg_level >= 2) rn_dbg_printf(0, rn_dbch, __func__, __VA_ARGS__); } while (0)
#define TRACE_ON(ch)      (rn_dbg_level >= 2)
#define RN_TRACE_(ch, ...) do { if (rn_dbg_level >= 2) rn_dbg_printf(0, #ch, __func__, __VA_ARGS__); } while (0)
#define TRACE_(ch)        TRACE
#else
#define TRACE(...)        do { if (0) rn_dbg_printf(0, rn_dbch, __func__, __VA_ARGS__); } while (0)
#define TRACE_ON(ch)      0
#define TRACE_(ch)        TRACE
#endif
#define WARN(...)         do { if (rn_dbg_level >= 1) rn_dbg_printf(1, rn_dbch, __func__, __VA_ARGS__); } while (0)
#define FIXME(...)        do { if (rn_dbg_level >= 1) rn_dbg_printf(2, rn_dbch, __func__, __VA_ARGS__); } while (0)
#define ERR(...)          do { if (rn_dbg_level >= 1) rn_dbg_printf(3, rn_dbch, __func__, __VA_ARGS__); } while (0)
#define WARN_(ch)         WARN
#define FIXME_(ch)        FIXME
#define ERR_(ch)          ERR
#define MESSAGE(...)      do { if (rn_dbg_level >= 1) rn_dbg_printf(3, "", __func__, __VA_ARGS__); } while (0)      /* (needs no channel) */
#define WINE_MESSAGE      MESSAGE
#define WINE_TRACE        TRACE
#define WINE_WARN         WARN
#define WINE_FIXME        FIXME
#define WINE_ERR          ERR
#define WARN_ON(ch)       (rn_dbg_level >= 1)
#define FIXME_ON(ch)      (rn_dbg_level >= 1)
#define ERR_ON(ch)        (rn_dbg_level >= 1)
#define wine_dbg_sprintf  rn_dbg_sprintf
#define wine_dbg_printf(...) rn_dbg_printf(0, "", "", __VA_ARGS__)
#define __wine_dbg_strdup(s) rn_dbg_sprintf("%s", s)
enum __wine_debug_class { __WINE_DBCL_TRACE, __WINE_DBCL_WARN, __WINE_DBCL_FIXME, __WINE_DBCL_ERR };      /* (our numbers) */
#define wine_dbg_log(cls, ch, func, ...) do { if (rn_dbg_level >= ((cls) ? 1 : 2)) rn_dbg_printf(cls, "", func, __VA_ARGS__); } while (0)
static inline const char *debugstr_a(const char *s) { return rn_dbgstr_an(s, -1); }
static inline const char *debugstr_an(const char *s, int n) { return rn_dbgstr_an(s, n); }
static inline const char *debugstr_w(const WCHAR *s) { return rn_dbgstr_wn(s, -1); }
static inline const char *debugstr_wn(const WCHAR *s, int n) { return rn_dbgstr_wn(s, n); }
static inline const char *debugstr_guid(const struct _GUID *g) { return rn_dbgstr_guid((const GUID *)g); }
static inline const char *wine_dbgstr_guid(const GUID *g) { return rn_dbgstr_guid(g); }
static inline const char *wine_dbgstr_w(const WCHAR *s) { return rn_dbgstr_wn(s, -1); }
static inline const char *wine_dbgstr_wn(const WCHAR *s, int n) { return rn_dbgstr_wn(s, n); }
static inline const char *wine_dbgstr_a(const char *s) { return rn_dbgstr_an(s, -1); }
static inline const char *wine_dbgstr_an(const char *s, int n) { return rn_dbgstr_an(s, n); }
static inline const char *wine_dbgstr_longlong(ULONGLONG v) { return rn_dbg_sprintf("%08x%08x", (unsigned)(v >> 32), (unsigned)v); }
static inline const char *wine_dbgstr_rect(const RECT *r)
{ return r ? rn_dbg_sprintf("(%d,%d)-(%d,%d)", (int)r->left, (int)r->top, (int)r->right, (int)r->bottom) : "(null)"; }
#define wine_dbgstr_point(p) "(point)"
#define wine_dbgstr_variant(v) "(variant)"
#define debugstr_variant(v) "(variant)"
struct HSTRING__;
extern const unsigned short *__stdcall WindowsGetStringRawBuffer(struct HSTRING__ *, unsigned *);
static inline const char *debugstr_hstring(struct HSTRING__ *h)
{ unsigned n = 0; const unsigned short *w = WindowsGetStringRawBuffer(h, &n); return h ? debugstr_wn((const void *)w, (int)n) : "(null)"; }
#define wine_dbgstr_hstring debugstr_hstring
static inline const char *debugstr_vt(int vt) { return rn_dbg_sprintf("VT %#x", vt); }
#define wine_dbgstr_vt debugstr_vt
static inline const char *debugstr_fourcc(unsigned int cc)
{ return cc >= 0x20202020 ? rn_dbg_sprintf("'%c%c%c%c'", (char)cc, (char)(cc >> 8), (char)(cc >> 16), (char)(cc >> 24)) : rn_dbg_sprintf("%#x", cc); }
#define wine_dbgstr_fourcc debugstr_fourcc
#endif
