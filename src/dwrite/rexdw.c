/*
 * rexdw.c - RetroExtender DirectWrite (REXDW.DLL): glue between Wine's dwrite and a static FreeType
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REXDW.DLL is DirectWrite for the Windows versions that have none (every
 * target of RetroExtender: DirectWrite arrived with Windows 7).  It is
 * Wine's dwrite (LGPL 2.1 or later) with its font back-end - FreeType -
 * linked into the same PE file.  Wine keeps that back-end in a separate Unix
 * library and looks the FreeType functions up with dlopen()/dlsym(); this
 * file answers those look-ups from a table.
 *
 * Built by tools/mkdwrite.sh; see docs/DIRECTWRITE.md.
 */
#include <string.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_GLYPH_H
#include FT_OUTLINE_H
#include FT_TRUETYPE_TABLES_H
#include FT_SIZES_H
#include "compat/dlfcn.h"

/* ---- REXDW_TRACE=<file>: what went wrong, or everything ----------------
 * Level 1 (REXDW_TRACE=<file>): every FreeType call that fails (which font,
 * which glyph, which size), exceptions inside the font back-end, and Wine's
 * own WARN/FIXME/ERR lines - for "this text is missing on that system"
 * reports.  Level 2 (also REXDW_TRACE_API=1): every DirectWrite call with
 * its arguments (Wine's TRACE lines) and every glyph FreeType loads.
 * REXDW_TRACE_MAX=<kB> limits the file (default 16384).  Without
 * REXDW_TRACE nothing is written and nothing is slower. */
#include <windows.h>
#include <stdarg.h>
int rexdw_vsnprintf(char *buf, size_t cap, const char *fmt, va_list ap);       /* rexdwcrt.c */
int rexdw_dbg_level = 0;
static char g_trace[MAX_PATH];
static HANDLE g_th = INVALID_HANDLE_VALUE; static volatile long g_tlock; static DWORD g_tbytes, g_tmax = 16384u * 1024u;
#define g_trace_on (rexdw_dbg_level > 0)
void rexdw_dbg_init(void)                       /* once, when the DLL is loaded (rexdwsys.c) */
{
    char v[16]; DWORD k = 0; int i;
    if (!GetEnvironmentVariableA("REXDW_TRACE", g_trace, sizeof g_trace) || !g_trace[0]) return;
    rexdw_dbg_level = 1;
    if (GetEnvironmentVariableA("REXDW_TRACE_API", v, sizeof v) && v[0] && v[0] != '0') rexdw_dbg_level = 2;
    if (GetEnvironmentVariableA("REXDW_TRACE_MAX", v, sizeof v)) {
        for (i = 0; v[i] >= '0' && v[i] <= '9'; i++) k = k * 10 + (DWORD)(v[i] - '0');
        if (k) g_tmax = k > 2000000u ? 2000000u * 1024u : k * 1024u;
    }
}
static void rexdw_log(const char *text)         /* one line */
{
    char line[900]; DWORD n; int k, i;
    if (!g_trace_on) return;
    k = wsprintfA(line, "[tid %lu] ", (unsigned long)GetCurrentThreadId());
    for (i = 0; text[i] && text[i] != '\r' && text[i] != '\n' && k < (int)sizeof line - 3; i++) line[k++] = text[i];
    line[k++] = '\r'; line[k++] = '\n';
    while (__sync_lock_test_and_set(&g_tlock, 1)) Sleep(0);
    if (g_th == INVALID_HANDLE_VALUE)
        g_th = CreateFileA(g_trace, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL);
    if (g_th != INVALID_HANDLE_VALUE && g_tbytes < g_tmax) {
        SetFilePointer(g_th, 0, NULL, FILE_END);            /* (other processes append to the same file) */
        WriteFile(g_th, line, (DWORD)k, &n, NULL);
        g_tbytes += (DWORD)k;
        if (g_tbytes >= g_tmax) WriteFile(g_th, "REXDW_TRACE_MAX reached, trace ends here\r\n", 42, &n, NULL);
    }
    __sync_lock_release(&g_tlock);
}
static void rexdw_trace(const char *what, FT_Face face, unsigned long a, unsigned long b, int err)
{
    char line[320];
    if (!g_trace_on) return;
    wsprintfA(line, "%s %s%s%s a=%lu b=%lu error=%d", what,
              face && face->family_name ? face->family_name : "?", face && face->style_name ? " " : "",
              face && face->style_name ? face->style_name : "", a, b, err);
    rexdw_log(line);
}
/* Wine's TRACE / WARN / FIXME / ERR (compat/wine/debug.h) */
int rexdw_dbg_printf(int cls, const char *func, const char *fmt, ...)
{
    static const char *const names[4] = { "trace", "warn", "fixme", "err" };
    char line[800]; va_list ap; int k;
    if (!g_trace_on) return 0;
    k = wsprintfA(line, "%s:%.60s ", names[cls & 3], func);
    va_start(ap, fmt);
    rexdw_vsnprintf(line + k, sizeof line - (size_t)k, fmt, ap);
    va_end(ap);
    rexdw_log(line);
    return 0;
}
/* short-lived strings for the arguments of those lines: a ring of buffers, as in Wine */
static char g_ring[32][200]; static volatile long g_ringpos;
static char *ring_next(void) { return g_ring[(unsigned long)__sync_add_and_fetch(&g_ringpos, 1) % 32]; }
const char *rexdw_dbg_sprintf(const char *fmt, ...)
{
    char *b = ring_next(); va_list ap;
    va_start(ap, fmt); rexdw_vsnprintf(b, sizeof g_ring[0], fmt, ap); va_end(ap);
    return b;
}
const char *rexdw_dbgstr_an(const char *s, int n)
{
    char *b; int i, k = 0;
    if (!s) return "(null)";
    if (!((ULONG_PTR)s >> 16)) return rexdw_dbg_sprintf("#%04x", (unsigned)(ULONG_PTR)s);
    b = ring_next(); b[k++] = '"';
    for (i = 0; (n < 0 ? s[i] != 0 : i < n) && k < (int)sizeof g_ring[0] - 6; i++) b[k++] = (unsigned char)s[i] >= 32 && (unsigned char)s[i] < 127 ? s[i] : '?';
    if (n < 0 ? s[i] != 0 : i < n) { b[k++] = '.'; b[k++] = '.'; b[k++] = '.'; }
    b[k++] = '"'; b[k] = 0;
    return b;
}
const char *rexdw_dbgstr_wn(const WCHAR *s, int n)
{
    char *b; int i, k = 0; static const char hx[] = "0123456789abcdef";
    if (!s) return "(null)";
    if (!((ULONG_PTR)s >> 16)) return rexdw_dbg_sprintf("#%04x", (unsigned)(ULONG_PTR)s);
    b = ring_next(); b[k++] = 'L'; b[k++] = '"';
    for (i = 0; (n < 0 ? s[i] != 0 : i < n) && k < (int)sizeof g_ring[0] - 12; i++) {
        if (s[i] >= 32 && s[i] < 127) b[k++] = (char)s[i];
        else { b[k++] = '\\'; b[k++] = 'x'; b[k++] = hx[s[i] >> 12]; b[k++] = hx[(s[i] >> 8) & 15]; b[k++] = hx[(s[i] >> 4) & 15]; b[k++] = hx[s[i] & 15]; }
    }
    if (n < 0 ? s[i] != 0 : i < n) { b[k++] = '.'; b[k++] = '.'; b[k++] = '.'; }
    b[k++] = '"'; b[k] = 0;
    return b;
}
const char *rexdw_dbgstr_guid(const GUID *g)
{
    if (!g) return "(null)";
    return rexdw_dbg_sprintf("{%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}", (unsigned)g->Data1, g->Data2, g->Data3,
                             g->Data4[0], g->Data4[1], g->Data4[2], g->Data4[3], g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]);
}
const char *rexdw_dbgstr_fourcc(unsigned int v)
{
    char *b = ring_next(); int i;
    for (i = 0; i < 4; i++) { unsigned char c = (unsigned char)(v >> (8 * i)); b[i] = c >= 32 && c < 127 ? (char)c : '?'; }
    b[4] = 0;
    return b;
}
static FT_Error t_Load_Glyph(FT_Face face, FT_UInt glyph, FT_Int32 flags)
{
    FT_Error e = FT_Load_Glyph(face, glyph, flags);
    if (rexdw_dbg_level >= 2) {
        char what[64];
        wsprintfA(what, "FT_Load_Glyph ppem %u adv26.6 %ld", face->size ? (unsigned)face->size->metrics.x_ppem : 0, e ? -1L : (long)face->glyph->advance.x);
        rexdw_trace(what, face, glyph, (unsigned long)flags, e);
    } else
    if (e) rexdw_trace("FT_Load_Glyph", face, glyph, (unsigned long)flags, e);
    return e;
}
static FT_Error t_Set_Pixel_Sizes(FT_Face face, FT_UInt w, FT_UInt h)
{
    FT_Error e = FT_Set_Pixel_Sizes(face, w, h);
    if (e) rexdw_trace("FT_Set_Pixel_Sizes", face, w, h, e);
    return e;
}
static FT_Error t_New_Memory_Face(FT_Library lib, const FT_Byte *data, FT_Long size, FT_Long index, FT_Face *face)
{
    FT_Error e = FT_New_Memory_Face(lib, data, size, index, face);
    if (e) rexdw_trace("FT_New_Memory_Face", NULL, (unsigned long)size, (unsigned long)index, e);
    else if (g_trace_on) rexdw_trace("FT_New_Memory_Face ok", *face, (unsigned long)size, (unsigned long)(*face)->num_glyphs, 0);
    return e;
}
static FT_Error t_Outline_Get_Bitmap(FT_Library lib, FT_Outline *outline, const FT_Bitmap *bitmap)
{
    FT_Error e = FT_Outline_Get_Bitmap(lib, outline, bitmap);
    if (e) rexdw_trace("FT_Outline_Get_Bitmap", NULL, bitmap ? bitmap->width : 0, bitmap ? bitmap->rows : 0, e);
    return e;
}
static FT_Error t_Get_Glyph(FT_GlyphSlot slot, FT_Glyph *glyph)
{
    FT_Error e = FT_Get_Glyph(slot, glyph);
    if (e) rexdw_trace("FT_Get_Glyph", slot ? slot->face : NULL, 0, 0, e);
    return e;
}
static FT_Error t_New_Size(FT_Face face, FT_Size *size)
{
    FT_Error e = FT_New_Size(face, size);
    if (e) rexdw_trace("FT_New_Size", face, 0, 0, e);
    return e;
}

/* The call from dwrite into its font back-end (Wine's "Unix call").  With the
 * trace on, 32-bit builds put a structured-exception frame around it that
 * writes the exception code and where it happened (as an offset into
 * REXDW.DLL, for REXDW.MAP) and passes the exception on: programs wrap
 * their DirectWrite calls in handlers of their own (Firefox does, and then
 * silently drops the font), so a fault in here is otherwise never seen. */
typedef LONG (*rexdw_entry_t)(void *args);
extern const rexdw_entry_t __wine_unix_call_funcs[];
extern IMAGE_DOS_HEADER __ImageBase;
#if defined(__i386__)
typedef struct { void *prev; void *handler; } rexdw_sehrec;
static unsigned int g_call_code;
static int __cdecl rexdw_seh(EXCEPTION_RECORD *rec, void *frame, CONTEXT *ctx, void *disp)
{
    char what[96];
    (void)frame; (void)disp;
    wsprintfA(what, "EXCEPTION %08lx in back-end call %u at REXDW+%lx, data address",
              (unsigned long)rec->ExceptionCode, g_call_code,
              (unsigned long)((BYTE *)rec->ExceptionAddress - (BYTE *)&__ImageBase));
    rexdw_trace(what, NULL, rec->NumberParameters > 1 ? (unsigned long)rec->ExceptionInformation[1] : 0,
                ctx ? (unsigned long)ctx->Esp : 0, 0);
    return 1;                                   /* ExceptionContinueSearch */
}
#endif
LONG rexdw_backend_call(unsigned int code, void *args)
{
#if defined(__i386__)
    if (g_trace_on) {
        volatile rexdw_sehrec r; LONG st;
        r.handler = (void *)rexdw_seh;
        __asm__ volatile ("movl %%fs:0, %%eax; movl %%eax, %0" : "=m"(r.prev) : : "eax");
        __asm__ volatile ("movl %0, %%fs:0" : : "r"(&r));
        g_call_code = code;
        st = __wine_unix_call_funcs[code](args);
        __asm__ volatile ("movl %0, %%fs:0" : : "r"(r.prev));
        return st;
    }
#endif
    return __wine_unix_call_funcs[code](args);
}

static const struct { const char *name; void *fn; } rexdw_ft[] = {
#define F(f) { #f, (void *)f }
#define T(f) { "FT_" #f, (void *)t_##f }
    F(FT_Activate_Size), F(FT_Done_Face), F(FT_Done_FreeType), F(FT_Done_Glyph),
    F(FT_Done_Size), F(FT_Get_First_Char), T(Get_Glyph), F(FT_Get_Kerning),
    F(FT_Get_Sfnt_Table), F(FT_Glyph_Copy), F(FT_Glyph_Get_CBox), F(FT_Glyph_Transform),
    F(FT_Init_FreeType), F(FT_Library_Version), T(Load_Glyph), F(FT_Matrix_Multiply),
    F(FT_MulDiv), T(New_Memory_Face), T(New_Size), F(FT_Outline_Copy),
    F(FT_Outline_Decompose), F(FT_Outline_Done), F(FT_Outline_EmboldenXY),
    T(Outline_Get_Bitmap), F(FT_Outline_New), F(FT_Outline_Transform),
    F(FT_Outline_Translate), F(FT_Set_Char_Size), T(Set_Pixel_Sizes),
#undef F
#undef T
};

void *rexdw_dlopen(const char *name, int mode)
{
    (void)name; (void)mode;
    return (void *)rexdw_ft;
}

void *rexdw_dlsym(void *handle, const char *symbol)
{
    unsigned i;
    (void)handle;
    for (i = 0; i < sizeof rexdw_ft / sizeof rexdw_ft[0]; i++)
        if (!strcmp(rexdw_ft[i].name, symbol)) return rexdw_ft[i].fn;
    return NULL;
}

int rexdw_dlclose(void *handle)
{
    (void)handle;
    return 0;
}
