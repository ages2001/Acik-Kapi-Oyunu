/*
 * rxt.h - RetroExtender guest probes: checks, a report file, functions by name
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     PROBE.EXE OUT [DLL]     the functions come from the DLL named (REXSHIM.DLL)
 *                             or, without one, from the system's own DLLs (for a
 *                             comparison on a later Windows or under Wine)
 *
 * One line for each check that went wrong and a sum at the end:
 *     "<name>: 57 checks, 0 wrong"
 */
#ifndef RXT_H
#define RXT_H
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

static FILE *t_out; static HMODULE t_dll; static int t_n, t_bad, t_missing;

static int t_check(int ok, const char *file, int line, const char *fmt, ...)
{
    va_list a; char b[1024];
    t_n++;
    if (ok) return 1;
    t_bad++;
    va_start(a, fmt); vsprintf(b, fmt, a); va_end(a);
    fprintf(t_out, "WRONG %s:%d %s\n", file, line, b); fflush(t_out);
    return 0;
}
static void t_say(const char *fmt, ...)
{
    va_list a; va_start(a, fmt); vfprintf(t_out, fmt, a); va_end(a); fprintf(t_out, "\n"); fflush(t_out);
}
static const char *t_file(const char *f) { const char *b = f; for (; *f; f++) if (*f == '/' || *f == '\\') b = f + 1; return b; }
#define OK1(c, f)                 t_check(!!(c), t_file(__FILE__), __LINE__, f)
#define OK2(c, f, a)              t_check(!!(c), t_file(__FILE__), __LINE__, f, a)
#define OK3(c, f, a, b)           t_check(!!(c), t_file(__FILE__), __LINE__, f, a, b)
#define OK4(c, f, a, b, d)        t_check(!!(c), t_file(__FILE__), __LINE__, f, a, b, d)

static FARPROC t_fn(const char *name)
{
    static const char *const sys[] = { "KERNEL32.DLL", "KERNELBASE.DLL", "NTDLL.DLL", "ADVAPI32.DLL", "USER32.DLL", "GDI32.DLL", "OLE32.DLL", "OLEAUT32.DLL", "COMBASE.DLL",
                                       "SHELL32.DLL", "SHLWAPI.DLL", "SHCORE.DLL", "PROPSYS.DLL", "VERSION.DLL", "NORMALIZ.DLL", "UXTHEME.DLL", "DWMAPI.DLL", "SETUPAPI.DLL", "POWRPROF.DLL", "BCRYPTPRIMITIVES.DLL", "MSVCRT.DLL" };
    FARPROC p = NULL; int i;
    if (t_dll) p = GetProcAddress(t_dll, name);
    else for (i = 0; !p && i < (int)(sizeof sys / sizeof sys[0]); i++) { HMODULE m = LoadLibraryA(sys[i]); if (m) p = GetProcAddress(m, name); }
    if (!p) { t_missing++; t_say("MISSING %s", name); }
    return p;
}
/* t_begin(argc, argv): 0 = go on */
static int t_begin(int argc, char **argv)
{
    t_out = argc > 1 ? fopen(argv[1], "w") : stdout;
    if (!t_out) return 2;
    if (argc > 2) {
        char d[MAX_PATH]; char *s;
        /* REXSHIM's own imports are looked for beside it */
        lstrcpyA(d, argv[2]); for (s = d + strlen(d); s > d && *s != '\\' && *s != '/'; s--) ; *s = 0;
        if (d[0]) SetCurrentDirectoryA(d);
        t_dll = LoadLibraryA(argv[2]);
        if (!t_dll) { fprintf(t_out, "cannot load %s: %lu\n", argv[2], GetLastError()); return 2; }
    }
    return 0;
}
static int t_end(const char *name)
{
    fprintf(t_out, "%s: %d checks, %d wrong%s", name, t_n, t_bad, t_missing ? "" : "\n");
    if (t_missing) fprintf(t_out, ", %d functions missing\n", t_missing);
    if (t_out != stdout) fclose(t_out);
    return t_bad != 0 || t_missing != 0;
}
#endif
