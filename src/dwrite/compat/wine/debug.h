/*
 * wine/debug.h - RetroExtender DirectWrite (REXDW): Wine's debug channels, written to the REXDW trace file
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine's TRACE/WARN/FIXME/ERR go to ntdll's debug output, which does not
 * exist outside Wine.  In REXDW they go to the file named by the environment
 * variable REXDW_TRACE (rexdw.c):
 *
 *   REXDW_TRACE=<file>                 WARN, FIXME, ERR, failed FreeType calls, exceptions
 *   ... and REXDW_TRACE_API=1          also TRACE: every DirectWrite call with its
 *                                      arguments, and every glyph FreeType loads
 *
 * Without REXDW_TRACE nothing is formatted and nothing is written: each
 * macro is one comparison of rexdw_dbg_level.
 */
#ifndef REXDW_DEBUG_H
#define REXDW_DEBUG_H
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <guiddef.h>

extern int rexdw_dbg_level;        /* 0 off, 1 problems, 2 every call; set when the DLL is loaded */
int rexdw_dbg_printf(int cls, const char *func, const char *fmt, ...) __attribute__((format(gnu_printf, 3, 4)));
const char *rexdw_dbg_sprintf(const char *fmt, ...) __attribute__((format(gnu_printf, 1, 2)));
const char *rexdw_dbgstr_an(const char *s, int n);
const char *rexdw_dbgstr_wn(const WCHAR *s, int n);
const char *rexdw_dbgstr_guid(const GUID *g);
const char *rexdw_dbgstr_fourcc(unsigned int v);

#define WINE_DEFAULT_DEBUG_CHANNEL(ch) typedef int rexdw_dbgch_##ch
#define WINE_DECLARE_DEBUG_CHANNEL(ch) typedef int rexdw_dbgch2_##ch
#define TRACE(...)        do { if (rexdw_dbg_level >= 2) rexdw_dbg_printf(0, __func__, __VA_ARGS__); } while (0)
#define WARN(...)         do { if (rexdw_dbg_level >= 1) rexdw_dbg_printf(1, __func__, __VA_ARGS__); } while (0)
#define FIXME(...)        do { if (rexdw_dbg_level >= 1) rexdw_dbg_printf(2, __func__, __VA_ARGS__); } while (0)
#define ERR(...)          do { if (rexdw_dbg_level >= 1) rexdw_dbg_printf(3, __func__, __VA_ARGS__); } while (0)
#define TRACE_(ch)        TRACE
#define WARN_(ch)         WARN
#define FIXME_(ch)        FIXME
#define ERR_(ch)          ERR
#define WINE_MESSAGE(...) do { if (rexdw_dbg_level >= 1) rexdw_dbg_printf(3, __func__, __VA_ARGS__); } while (0)
#define MESSAGE           WINE_MESSAGE
#define TRACE_ON(ch)      (rexdw_dbg_level >= 2)
#define WARN_ON(ch)       (rexdw_dbg_level >= 1)
#define FIXME_ON(ch)      (rexdw_dbg_level >= 1)
#define ERR_ON(ch)        (rexdw_dbg_level >= 1)
#define wine_dbg_sprintf  rexdw_dbg_sprintf
static inline const char *debugstr_a(const char *s) { return rexdw_dbgstr_an(s, -1); }
static inline const char *debugstr_an(const char *s, int n) { return rexdw_dbgstr_an(s, n); }
static inline const char *debugstr_w(const WCHAR *s) { return rexdw_dbgstr_wn(s, -1); }
static inline const char *debugstr_wn(const WCHAR *s, int n) { return rexdw_dbgstr_wn(s, n); }
static inline const char *debugstr_guid(const GUID *g) { return rexdw_dbgstr_guid(g); }
static inline const char *wine_dbgstr_guid(const GUID *g) { return rexdw_dbgstr_guid(g); }
static inline const char *wine_dbgstr_rect(const RECT *r)
{ return r ? rexdw_dbg_sprintf("(%d,%d)-(%d,%d)", (int)r->left, (int)r->top, (int)r->right, (int)r->bottom) : "(null)"; }
static inline const char *wine_dbgstr_point(const POINT *p)
{ return p ? rexdw_dbg_sprintf("(%d,%d)", (int)p->x, (int)p->y) : "(null)"; }
static inline const char *wine_dbgstr_longlong(ULONGLONG v) { return rexdw_dbg_sprintf("%I64x", v); }
static inline const char *wine_dbgstr_w(const WCHAR *s) { return rexdw_dbgstr_wn(s, -1); }
static inline const char *wine_dbgstr_a(const char *s) { return rexdw_dbgstr_an(s, -1); }
static inline const char *debugstr_fourcc(unsigned int v) { return rexdw_dbgstr_fourcc(v); }
#endif
