/*
 * rexldr.c - REXLDR.EXE : the RetroExtender launcher
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REXLDR <target.exe> [arguments...]
 *
 * It reads the per-application profile <target>.RXP, makes sure a patched twin
 * of the target exists under a "_REX" sub-folder (import-redirected to
 * REXSHIM.DLL, optionally force-loading REXCORE.DLL), deploys the runtime DLLs
 * beside it, then launches the twin with REX_PROFILE pointing at the profile.
 *
 * A shortcut created by REXSETUP can point straight at the patched twin, but
 * REXLDR is handy for launching anything on demand and for re-patching after
 * the user edits a profile.
 */
#include <windows.h>
#include "rexprep.h"
#include "rex.h"
#include "rexini.h"
#include "rexppid.h"
#include "rexstr.h"
#include "rexapis.h"
#include "rexuniapis.h"
#include "../core/rexpe.h"
#include "rexhost.h"
#include "rexfit.h"
#include "rexcorel.h"
#include "rexbulk.h"
#include "rexlegacy.h"
#include "rexwdir.h"
#include "rexprog.h"
#include "rexcd.h"
#include "rexosver.h"
#include "rexbat.h"
#include "rexinno.h"
#include "rexkeep.h"
#include "rexsimd.h"
#include "rexshare.h"
#include "../setup/rexshort.h"
#include "../setup/rexicon.h"
#include <string.h>
#include <stdlib.h>

static void ldr_gone(void) { rexg_end(); }
static void die(const char *msg)
{
#ifdef REX_CONSOLE                                       /* REXLDR.COM (rexldrc.c) */
    DWORD n; HANDLE h = GetStdHandle(STD_ERROR_HANDLE);
    WriteFile(h, "REXLDR: ", 8, &n, NULL); WriteFile(h, msg, (DWORD)lstrlenA(msg), &n, NULL); WriteFile(h, "\r\n", 2, &n, NULL);
#else
    ldr_gone();
    MessageBoxA(NULL, msg, REX_NAME " - REXLDR", MB_ICONERROR | MB_OK);
#endif
    ExitProcess(1);
}

/* CreateProcess failed: which program, and Windows' own words for it */
static void no_start(const char *prog)
{
    char m[MAX_PATH + 420], w[300]; DWORD e = GetLastError(), n;
    n = FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, e, 0, w, sizeof w - 1, NULL);
    while (n > 0 && (w[n - 1] == '\r' || w[n - 1] == '\n' || w[n - 1] == ' ')) n--;
    w[n] = 0;
    wsprintfA(m, "%s\ncould not be started.\n\n%s (error %lu)", prog, w, e);
    die(m);
}

/* What a program is started from has to be on the disk.  Windows NT 3.1 makes
 * an image from what lies there; FASTFAT has the cache write first what it
 * still holds of the file, but CcFlushCache does nothing at all while that
 * file's data section is being made or taken down (NT 3.1's NTOSKRNL at
 * 1C5EBh).  Seen once: clwireg.exe of .NET 3.5's setup, started 1.2 seconds
 * after it had been prepared, had a page of an older GDIPLUS.DLL where its
 * import names should be ("failed to initialize properly", c0000005 in the
 * loader), and kept it as long as the system ran; what lay on the disk and
 * what a program read from the file was right.  (Not seen again in 700 tries
 * with a test program, so this is what the code says, not a measurement.)
 * Written out before anybody can start it, there is nothing to go wrong -
 * and read back past the cache, because a flush can do nothing (above).  The
 * user met the rest of it: Falcon32.exe, 16 MB, "error 193" until Windows was
 * started again (rexfresh.h has the measurements). */
#include "../common/rexfresh.h"
#include "../common/rexboot9.h"
static void ldr_trace(const char *what, const char *path, DWORD a, DWORD b);
static void to_disk(const char *f)
{
    static int nt3 = -1; DWORD e = GetLastError();
    if (nt3 < 0) { DWORD v = GetVersion(); nt3 = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4; }
    if (nt3) {
        int n = rexfr_to_disk(f);
        if (n) ldr_trace("REXLDR: the disk had something older than the cache", f, (DWORD)n, 0);
    }
    SetLastError(e);
}
#include "rexroom.h"                                    /* copy_file, what a full drive means */

/* The window that says what is going on (rexprog.h): a big game is copied once
 * when it is prepared (376 MB took 3.5 minutes on NT 3.1 in the test machine),
 * and the first program of all waits for the runtime as well. */
static int g_nested;                     /* started by REXCORE for a program that waits */
/* a file's name as people know it: "Microsoft.VisualStudio.dll", not MICROS~1.DLL (the folder's _REXLFN.TXT on NT 3.x's FAT drives) */
static const char *shown_name(const char *file)
{
    static char nm[2][64]; static int w; char f[MAX_PATH], *b = nm[w ^= 1], *m = NULL, *p; const char *s = rex_basename(file); WIN32_FIND_DATAA d; HANDLE h; DWORD n, got = 0; int k = (int)(s - file), l = lstrlenA(s);
    rex_strlcpy(b, s, 64);
    h = FindFirstFileA(file, &d);
    if (h != INVALID_HANDLE_VALUE) { FindClose(h); if (d.cFileName[0]) rex_strlcpy(b, d.cFileName, 64); }
    for (p = b; *p && *p != '~'; p++) ;
    if (!*p || k + 12 >= MAX_PATH) return b;
    if (k > 6 && !rexl_strnicmp(file + k - 6, "\\_REX\\", 6)) k -= 5;                   /* (the original, kept there) */
    memcpy(f, file, (size_t)k); lstrcpyA(f + k, "_REXLFN.TXT");
    h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return b;
    n = GetFileSize(h, NULL);
    if (n && n < 0x400000UL && (m = (char *)malloc(n + 1)) != NULL) { ReadFile(h, m, n, &got, NULL); m[got] = 0; }
    CloseHandle(h);
    for (p = m; p && *p; ) {
        if (!rexl_strnicmp(p, s, l) && p[l] == '\t') { for (k = 0, p += l + 1; p[k] && p[k] != '\r' && p[k] != '\n' && k < 63; k++) b[k] = p[k]; b[k] = 0; break; }
        while (*p && *p != '\n') p++;
        if (*p) p++;
    }
    free(m);
    return b;
}
static void prep_window(const char *file, int own)
{
    static char l[160], nm[64];
    if (rexg.on) return;                                                /* (what the program needs: its own window says it) */
    if (g_nested) {                                                     /* never over a game that has the whole screen */
        HWND w = GetForegroundWindow(); RECT r;
        if (w && GetWindowRect(w, &r) && !(GetWindowLongA(w, GWL_STYLE) & WS_CAPTION & ~WS_BORDER) && r.left <= 0 && r.top <= 0 &&
            r.right >= GetSystemMetrics(SM_CXSCREEN) && r.bottom >= GetSystemMetrics(SM_CYSCREEN) && GetWindowThreadProcessId(w, NULL) != GetWindowThreadProcessId(GetDesktopWindow(), NULL)) {
            char c[32]; if (!GetClassNameA(w, c, sizeof c)) c[0] = 0;
            if (rex_stricmp(c, "Progman") && rex_stricmp(c, "WorkerW")) return;
        }
        rexg.quiet = 1;
    }
    rex_strlcpy(nm, own ? REX_NAME : shown_name(file), sizeof nm);
    wsprintfA(l, "Preparing %s for this version of Windows.", nm);
    rexg_begin(REX_NAME, l, "This is done only once.");
}
static void prep_progress(long done, long total)
{
    if (total >= 0x800000L) rexg_pos(done, total); else rexg_step(0);
}

/* for rexpkg.c, which unpacks packages of today's Windows */
void rexpk_begin(const char *line, const char *note) { rexg_end(); rexg_begin(REX_NAME, line, note); }
void rexpk_file(const char *n) { rexg_file(n); }
void rexpk_pos(long d, long t) { if (d < 0) rexg_step(0); else rexg_pos(d, t); }
void rexpk_end(void) { rexg_end(); }
void rexpk_die(const char *msg) { die(msg); }
int rexpkg_install(const char *self, const char *instdir, const char *path, int quiet, char *exe); int rexpkg_folder(const char *self, const char *instdir, const char *xml, char *exe); int rexpkg_remove(const char *self, const char *dir); int rexis5_run(const char *self, const char *setup, const char *args, DWORD *rc);

/* Is 'a' present and at least as new as 'b'?  A missing 'a' is never newer
 * (so the caller rebuilds it); a present 'a' with a missing 'b' counts as up
 * to date. */
static int file_newer(const char *a, const char *b)
{
    WIN32_FIND_DATAA fa, fb;
    HANDLE ha, hb; int r;
    ha = FindFirstFileA(a, &fa);
    if (ha == INVALID_HANDLE_VALUE) return 0;          /* 'a' absent -> rebuild */
    hb = FindFirstFileA(b, &fb);
    if (hb == INVALID_HANDLE_VALUE) { FindClose(ha); return 1; }
    r = CompareFileTime(&fa.ftLastWriteTime, &fb.ftLastWriteTime) >= 0;
    FindClose(ha); FindClose(hb);
    return r;
}

/* ReactOS runtime DLLs put beside a program under an alias name (deploy_rosrt) */
static char g_al[40][2][40];
static int  g_nal = 0;

/* DLLs that come with the program (same folder): an import a local DLL
 * exports stays with it - REXSHIM takes only what neither the host nor the
 * program's own DLLs have (as REXSETUP's app_lacks).  The Universal CRT's
 * API sets (api-ms-win-crt-*) are forwarders to ucrtbase.dll: with a local
 * ucrtbase they are bound to it directly, as REXSETUP does - Windows NT 3.1's
 * loader does not follow export forwarders (measured: Firefox 115's
 * AccessibleMarshal.dll from its installer, imports unbound, setup gone). */
static char g_ldir[4][MAX_PATH];       /* the file's, its original's, the program's, the package's (set_ldirs) */
/* the folder of the program that asked for a DLL in another folder (REXCORE
 * says it in REX_PROGDIR): the system's loader looks there for what the DLL
 * imports (measured on NT 3.1: Java's bin\client\jvm.dll imports
 * vcruntime140.dll, which lies as VCRUNT~1.DLL in bin beside java.exe - the
 * import kept its long name, error 126) */
static char g_pdir[MAX_PATH];
#define G_LX_MAX 96
static struct { char name[64]; char *ex; int dir; } g_lx[G_LX_MAX];
static int g_nlx;
/* deploy_rosrt: the runtime DLLs that come beside the program, all from one
 * folder - what else lies there is not the program's (measured on NT 3.1:
 * GDIPLUS.DLL kept its import of OLE32.DLL, which nobody had copied) */
static char g_rset[96][40], g_rsrc[MAX_PATH]; static int g_nrset;
/* A file with a long name on a drive that keeps 8.3 names (NT 3.1 on FAT):
 * REXSHIM (shimapi90.c) lists the names in the folder's _REXLFN.TXT, a line
 * "SHORT<tab>long".  An import of such a DLL ("webengine.dll" of ASP.NET's
 * aspnet_regiis.exe) means a file the system's loader cannot find, so it is
 * looked up here, prepared and imported by its short name.
 * 1: sh (16 bytes) is that name. */
static char g_83d[MAX_PATH], *g_83m;                    /* the list read last, and its folder */
static int lfn83(const char *dir, const char *name, char *sh)
{
    char f[MAX_PATH], *p; int b = 0, e = 0, i;
    while (name[b] && name[b] != '.') b++;
    if (name[b]) while (name[b + 1 + e] && name[b + 1 + e] != '.') e++;
    if (b <= 8 && e <= 3 && !(name[b] && name[b + 1 + e])) return 0;
    if (!g_83m || rex_stricmp(g_83d, dir)) {
        HANDLE h; DWORD n, got = 0;
        free(g_83m); g_83m = NULL;
        rex_path_join(dir, "_REXLFN.TXT", f, MAX_PATH);
        h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) return 0;
        n = GetFileSize(h, NULL);
        if (n && n < 0x400000UL && (g_83m = (char *)malloc(n + 1)) != NULL) { ReadFile(h, g_83m, n, &got, NULL); g_83m[got] = 0; }
        CloseHandle(h);
        if (!g_83m) return 0;
        rex_strlcpy(g_83d, dir, MAX_PATH);
    }
    for (p = g_83m; *p; ) {
        char *t = p, *l; int k;
        while (*p && *p != '\n') p++;
        for (l = t; l < p && *l != '\t'; l++) ;
        if (l < p && l - t >= 1 && l - t <= 12) {
            for (k = 0, l++; name[k] && l + k < p; k++) {
                char x = l[k], y = name[k];
                if (x >= 'A' && x <= 'Z') x += 32;
                if (y >= 'A' && y <= 'Z') y += 32;
                if (x != y) break;
            }
            if (!name[k] && (l + k == p || l[k] == '\r')) {
                for (i = 0; t + i < l - 1; i++) sh[i] = t[i];
                sh[i] = 0;
                rex_path_join(dir, sh, f, MAX_PATH);
                if (GetFileAttributesA(f) != 0xFFFFFFFF) return 1;
            }
        }
        if (*p) p++;
    }
    return 0;
}
/* A DLL some product put into the system folder under a long name (the C
 * runtime of .NET 4, MSVCR100_CLR0400.dll, lies there as MSVCR1~1.DLL): what
 * imports it gets a prepared copy beside it (prep_sysdll) under a name of its
 * own - with the short one the loader would find the system folder's first -
 * and _REXLFN.TXT there says which that is.  1: sys = its short name in the
 * system folder, sh = the copy's name. */
static void lfn83_none(void) { free(g_83m); g_83m = NULL; }
int rexl_name83(const char *dir, const char *name, char *sh) { lfn83_none(); return lfn83(dir, name, sh); }       /* for rexpkg.c, which has just written the list */
static int sys83(const char *name, char *sys, char *sh)
{
    char s[MAX_PATH]; DWORD h = 2166136261UL; int i;
    if (!GetSystemDirectoryA(s, MAX_PATH) || !lfn83(s, name, sys)) return 0;
    for (i = 0; name[i]; i++) { char c = name[i]; if (c >= 'a' && c <= 'z') c -= 32; h = (h ^ (BYTE)c) * 16777619UL; }
    wsprintfA(sh, "RX%06lX.DLL", (h ^ (h >> 24)) & 0xFFFFFFUL);
    return 1;
}
static struct { char as[16], sys[16], name[64]; } g_sysl[64]; static int g_nsysl;      /* the ones imported by files prepared now */
static void note83(const char *name, const char *sys, const char *as)
{
    int i;
    for (i = 0; i < g_nsysl; i++) if (!rex_stricmp(g_sysl[i].as, as)) return;
    if (i == (int)(sizeof g_sysl / sizeof g_sysl[0])) return;
    rex_strlcpy(g_sysl[i].as, as, 16); rex_strlcpy(g_sysl[i].sys, sys, 16); rex_strlcpy(g_sysl[i].name, name, 64); g_nsysl++;
}
/* one more line in the folder's list of long names */
static void add83(const char *dir, const char *sh, const char *name)
{
    char f[MAX_PATH], b[MAX_PATH + 24], have[16]; HANDLE h; DWORD n; int i;
    if (lfn83(dir, name, have) && !rex_stricmp(have, sh)) return;
    rex_path_join(dir, "_REXLFN.TXT", f, MAX_PATH);
    for (i = 0; i < 100; i++) {
        h = CreateFileA(f, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_HIDDEN, NULL);
        if (h != INVALID_HANDLE_VALUE || GetLastError() != ERROR_SHARING_VIOLATION) break;
        Sleep(50);
    }
    if (h == INVALID_HANDLE_VALUE) return;
    n = SetFilePointer(h, 0, NULL, FILE_END);
    wsprintfA(b, "%s%s\t%s\r\n", n && n != 0xFFFFFFFFUL ? "\r\n" : "", sh, name);
    WriteFile(h, b, (DWORD)lstrlenA(b), &n, NULL); CloseHandle(h);
    lfn83_none();
}
static const char *local_file(const char *dll, char *out)
{
    int d, i;
    for (d = 0; d < 4; d++) {
        if (!g_ldir[d][0]) continue;
        if (g_nrset && !rex_stricmp(g_ldir[d], g_rsrc)) {
            for (i = 0; i < g_nrset && rex_stricmp(g_rset[i], dll); i++) ;
            if (i == g_nrset) continue;
        }
        rex_path_join(g_ldir[d], dll, out, MAX_PATH);
        if (GetFileAttributesA(out) != 0xFFFFFFFF) return out;
        { char sh[16]; if (lfn83(g_ldir[d], dll, sh)) { rex_path_join(g_ldir[d], sh, out, MAX_PATH); return out; } }
    }
    return NULL;
}
static void rosrt_file(const char *rdir, const char *rini, const char *name, char *out);
static int rsrc_file(const char *name, char *out)
{
    char ini[MAX_PATH];
    rex_path_join(g_rsrc, "ROSRT.INI", ini, MAX_PATH);
    rosrt_file(g_rsrc, ini, name, out);
    return GetFileAttributesA(out) != 0xFFFFFFFF;
}
/* A "known DLL" is always the system's: a file of that name beside the program is never loaded (Windows 2000 and XP: MSVCRT.DLL.
 * AOMEI Partition Assistant 11 brings its own, XP took its old one and the program ended: "wcstok_s could not be located").  Windows NT
 * has them as sections in the directory \\KnownDlls - the list in the registry is shorter, what those DLLs need is added at the start (XP:
 * MSVCRT.DLL is not in it).  Windows 9x goes by its list. */
static int known_dll(const char *dll)
{
    int i, r = 0;
    if (!(GetVersion() & 0x80000000UL)) {
        typedef struct { USHORT n, max; WCHAR *s; } U; typedef struct { ULONG len; HANDLE root; U *name; ULONG attr; void *sd, *qos; } O; typedef LONG (WINAPI *P)(HANDLE *, ULONG, O *);
        P f = (P)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtOpenSection"); WCHAR w[MAX_PATH + 16]; static const char pre[] = "\\KnownDlls\\"; U u; O o; HANDLE h = NULL; LONG st; int n;
        if (!f || lstrlenA(dll) >= MAX_PATH) return 0;
        for (n = 0; pre[n]; n++) w[n] = (WCHAR)pre[n];
        for (i = 0; dll[i]; i++) w[n++] = (WCHAR)(BYTE)dll[i];
        w[n] = 0; u.s = w; u.n = (USHORT)(n * 2); u.max = (USHORT)(u.n + 2); memset(&o, 0, sizeof o); o.len = sizeof o; o.name = &u; o.attr = 0x40 /* OBJ_CASE_INSENSITIVE */;
        st = f(&h, 1 /* SECTION_QUERY */, &o); if (st >= 0) CloseHandle(h);
        return st >= 0 || st == (LONG)0xC0000022UL;                                          /* (access denied: it is there) */
    } else {
        HKEY l; DWORD n, c, t; char v[MAX_PATH], d[MAX_PATH];
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\SessionManager\\KnownDLLs", 0, KEY_READ, &l)) return 0;
        for (i = 0; !r; i++) { n = sizeof v; c = sizeof d - 1; if (RegEnumValueA(l, (DWORD)i, v, &n, NULL, &t, (BYTE *)d, &c)) break; d[c] = 0; if (t == REG_SZ && !rex_stricmp(d, dll)) r = 1; }
        RegCloseKey(l);
    }
    return r;
}
static const char *local_ex(const char *dll)
{
    char f[MAX_PATH]; const char *own = NULL; int i;
    /* a ReactOS DLL put beside the program under an alias (RXCOMCTL.DLL for
     * COMCTL32.DLL, deploy_rosrt): the imports of that DLL go to the copy -
     * not to REXSHIM because the system's own lacks them (measured: PuTTY on
     * NT 3.1 had no category tree; its InitCommonControlsEx went to REXSHIM,
     * which loaded the system's COMCTL32 without a tree view) */
    { const char *h = rex_set_host(dll); if (h) dll = h; }
    for (i = 0; i < g_nal; i++) if (!rex_stricmp(dll, g_al[i][0])) { own = dll; dll = g_al[i][1]; break; }
    if (rexl_strnicmp(dll, "api-ms-win-crt-", 15) == 0 && local_file("ucrtbase.dll", f)) dll = "ucrtbase.dll";
    /* the other API sets a program ships are forwarders to KERNEL32 (the
     * imports are renamed to it): what they "export" is not there on this
     * host (measured: ucrtbase's EnumSystemLocalesW, via Firefox's
     * api-ms-win-core-localization-l1-2-0.dll, unbound on NT 3.1) */
    else if (rexl_strnicmp(dll, "api-ms-", 7) == 0 || rexl_strnicmp(dll, "ext-ms-", 7) == 0) return NULL;
    for (i = 0; i < g_nlx; i++) if (!rex_stricmp(g_lx[i].name, dll)) return g_lx[i].ex;
    if (lstrlenA(dll) >= 64) return NULL;
    i = local_file(dll, f) != NULL && !known_dll(dll);
    if (!i && own && g_nrset) i = rsrc_file(own, f);        /* its copy is only made after this file: what the one in ROSRT\ has */
    if (!i) { char sy[16], as[16], sd[MAX_PATH]; if (GetSystemDirectoryA(sd, MAX_PATH) && sys83(dll, sy, as)) { rex_path_join(sd, sy, f, MAX_PATH); i = GetFileAttributesA(f) != 0xFFFFFFFFUL; } }
                                                            /* the system folder's with a long name (.NET 4's MSVCR100_CLR0400.dll): its own functions, REXSHIM's of the same names are other ones */
    if (g_nlx >= G_LX_MAX) return NULL;
    rex_strlcpy(g_lx[g_nlx].name, dll, 64);
    g_lx[g_nlx].ex = i ? rexpe_export_names(f) : NULL;      /* (a DLL that is not there too: every function imported from it asks again) */
    return g_lx[g_nlx++].ex;
}
/* a local DLL's forwarded export: there only if the system has the target
 * (and the loader follows forwarders - the NT 3.x one does not, see above) */
static int fwd_lacks(const char *fwd, void *ctx)
{
    char d[80]; int i = 0;
    if (!(GetVersion() & 0x80000000UL) && LOBYTE(LOWORD(GetVersion())) < 4) return 1;
    while (fwd[i] && fwd[i] != '.' && i < 70) { d[i] = fwd[i]; i++; }
    if (fwd[i] != '.' || fwd[i + 1] == '#') return 1;
    lstrcpyA(d + i, ".dll");
    return rexh_lacks(d, fwd + i + 1, ctx);
}
/* functions of the ReactOS COMCTL32 (RXCOMCTL.DLL) that REXSHIM wraps to
 * give Windows' behaviour (measured on NT 3.1: its ImageList_ReplaceIcon at
 * an index past the end returned the index but added nothing - Process
 * Explorer's process list had no icons; its GetWindowSubclass writes the
 * reference data through the pointer given, also when that is NULL - "is it
 * subclassed?" - and Notepad++'s Plugins Admin ended there; ImageList_Create:
 * lists of a 16-colour display's depth, shimapi11.c; ImageList_Add and
 * AddMasked: a bitmap still selected into a DC, shimapi104.c) */
static const char *const ros_over[] = { "ImageList_ReplaceIcon", "ImageList_Create", "ImageList_Add", "ImageList_AddMasked", "GetWindowSubclass", "#411", NULL };
static int ros_wrapped(const char *dll, const char *fn)
{
    int i;
    if (rexh_isos(dll, fn)) return 1;                 /* (its copy is the program's own SHLWAPI.DLL, no alias) */
    for (i = 0; i < g_nal; i++) {
        if (rex_stricmp(dll, g_al[i][0]) && rex_stricmp(dll, g_al[i][1])) continue;
        if (rex_stricmp(g_al[i][1], "RXCOMCTL.DLL")) return 0;
        for (i = 0; ros_over[i]; i++) if (!rex_stricmp(fn, ros_over[i])) return 1;
        return 0;
    }
    return 0;
}
static char g_rt_want[40];               /* REXLDR /RT: this one, whatever imports it */
/* A runtime DLL in RT\ is every program's, and many programs bring Visual C++ 6's MSVCRT.DLL along, which is the one that is
 * loaded then: OPENGL32.DLL wanted _strtoi64 of it and was not loaded into Java 1.3.  What that one has not comes from REXSHIM. */
static int crt_new(const char *dll, const char *fn)
{
    static const char *const n[] = { "_strtoi64", "_strtoui64", "_stat64", "_aligned_malloc", "_aligned_free", "_aligned_realloc", "qsort_s", "strcat_s", NULL }; int i;
    if (!g_rt_want[0] || rex_stricmp(dll, "MSVCRT.DLL")) return 0;
    for (i = 0; n[i]; i++) if (!strcmp(n[i], fn)) return 1;
    return 0;
}
static int ldr_lacks(const char *dll, const char *fn, void *ctx)
{
    const char *ex = local_ex(dll), *fwd;
    if (crt_new(dll, fn)) return 1;
    if (ex && ros_wrapped(dll, fn)) return 1;
    /* (the runtime's OLE32 knows drops of OLE programs only; REXSHIM tells it, and File Manager's drops the target as well: shimapi93.c.
     * 7-Zip took no files any more on NT 3.1 since programs get that OLE32) */
    if (ex && fn[0] != '#' && rexh_dnd(fn) && !rex_stricmp(dll, "OLE32.DLL")) return 1;
    /* type libraries of RetroExtender's web browser control (shimapi388.c): on 98 the control has the runtime's OLEAUT32, RXOLEAUT.DLL,
     * and got Internet Explorer 4's library from the registry (measured: Java 8's set-up ended in MSHTML) */
    if (ex && (!rex_stricmp(fn, "LoadRegTypeLib") || !strcmp(fn, "#162")) && (!rex_stricmp(dll, "OLEAUT32.DLL") || !rex_stricmp(dll, "RXOLEAUT.DLL")) && rexfix("LoadRegTypeLib")) return 1;
    if (!ex) return rexh_lacks(dll, fn, ctx);
    /* a prepared copy of the system's OLEAUT32 beside it loads pictures as the system's does (shimapi77.c; the pages of set-ups by Windows Installer on NT 3.51) */
    if (rexh_pic(fn) && !rex_stricmp(dll, "OLEAUT32.DLL")) return 1;
    if (!rexpe_export_find(ex, fn, &fwd)) return 1;
    return fwd ? fwd_lacks(fwd, ctx) : 0;
}

/* Patch src into dst for this host: REXCORE (force_core), REXSHIM for what
 * the host lacks (or the profile's Redirect= list), REXUNI on Windows 9x, and
 * whole-DLL renames for DLLs the host does not have.  REXUNI is deployed into
 * dstdir when used.  Returns a REXPE_* code (REXPE_ERR_NOTFOUND: nothing to do,
 * dst is not written). */
/* REX_TRACE=<file>: what REXLDR did, appended as REXCORE's lines are
 * ("REXLDR patched <file> a=<GetVersion> b=<subsystem max major.minor, lower rc, changed>") */
static void ldr_trace(const char *what, const char *detail, DWORD a, DWORD b)
{
    char f[MAX_PATH], line[MAX_PATH + 160]; DWORD e = GetLastError();
    if (!GetEnvironmentVariableA("REX_TRACE", f, MAX_PATH) || !f[0]) return;
    wsprintfA(line, "[%lu pid %lu] %s %s a=%08lx b=%08lx\r\n", GetTickCount(), GetCurrentProcessId(), what, detail ? detail : "", a, b);
    rexl_append(f, line);
    SetLastError(e);
}
static void prep_note(const char *what, const char *detail) { ldr_trace("REXLDR: the file will not load:", what, 0, 0); ldr_trace("REXLDR: ...", detail, 0, 0); }

/* RetroExtender's own .INI files (ROSRT.INI, the descriptions of known
 * programs), each read once: the preparation of one program asked them some
 * three hundred times, and GetPrivateProfileString opens and reads the file
 * every time.  Not for profiles, which are written meanwhile. */
static DWORD ini_str(const char *sec, const char *key, const char *def, char *out, DWORD cb, const char *path)
{
    static struct { char path[MAX_PATH]; rex_ini *ini; } c[48]; static int n; int i, L; const char *v;
    if (!key || !cb) return GetPrivateProfileStringA(sec, key, def, out, cb, path);
    for (i = 0; i < n && rex_stricmp(c[i].path, path); i++) ;
    if (i == n) {
        if (n == 48) return GetPrivateProfileStringA(sec, key, def, out, cb, path);
        rex_strlcpy(c[n].path, path, MAX_PATH); c[n].ini = rex_ini_load(path); n++;
    }
    v = c[i].ini ? rex_ini_get(c[i].ini, sec, key, NULL) : NULL;
    if (!v) v = def ? def : "";
    L = lstrlenA(v);
    if (L >= 2 && (v[0] == '"' || v[0] == '\'') && v[L - 1] == v[0]) { v++; L -= 2; }      /* as Windows does it */
    if ((DWORD)L > cb - 1) L = (int)cb - 1;
    memcpy(out, v, (size_t)L); out[L] = 0;
    return (DWORD)L;
}

/* the file of a runtime DLL beside a program: its own name, or the 8.3 one ROSRT.INI [file] gives it */
static void rosrt_name(const char *rini, const char *name, char *out, DWORD cb)
{
    ini_str("file", name, name, out, cb, rini);
}
/* ... and in ROSRT\: one file may stand for many versions ([from]: D3DX9_24.DLL to D3DX9_43.DLL, each copied under its own name) */
static void rosrt_file(const char *rdir, const char *rini, const char *name, char *out)
{
    char fn[MAX_PATH];
    ini_str("from", name, "", fn, sizeof fn, rini);
    if (!fn[0]) rosrt_name(rini, name, fn, sizeof fn);
    rex_path_join(rdir, fn, out, MAX_PATH);
}
static void set_ldirs(const char *dstdir, const char *src)
{
    rex_strlcpy(g_ldir[0], dstdir ? dstdir : "", MAX_PATH);
    rex_dirname(src, g_ldir[1], MAX_PATH);
    rex_strlcpy(g_ldir[2], rex_stricmp(g_pdir, g_ldir[0]) && rex_stricmp(g_pdir, g_ldir[1]) ? g_pdir : "", MAX_PATH);
    {   /* a Store package: its programs lie in a folder of it (Notepad, Notepad.exe), the DLLs of its frameworks in the uppermost one,
         * and Windows looks there as well (measured on NT 3.1: MSVCP140_APP.dll of Notepad's own DLL was not taken by its short name) */
        char up[MAX_PATH], f[MAX_PATH], t[MAX_PATH]; int i;
        g_ldir[3][0] = 0; rex_strlcpy(up, g_ldir[0], MAX_PATH);
        for (i = 0; i < 5 && lstrlenA(up) > 3; i++) {
            rex_path_join(up, "REXAPPX.XML", f, MAX_PATH);
            if (GetFileAttributesA(f) != 0xFFFFFFFFUL) { if (i) rex_strlcpy(g_ldir[3], up, MAX_PATH); break; }
            rex_dirname(up, t, MAX_PATH); if (!t[0] || !rex_stricmp(t, up)) break;
            rex_strlcpy(up, t, MAX_PATH);
        }
    }
}
/* a DLL's name in a list of names (each with its NUL, an empty one at the end) */
static int ldr_named(const char *list, const char *dll)
{
    const char *q;
    for (q = list; q && *q; q += lstrlenA(q) + 1) if (!rex_stricmp(q, dll)) return 1;
    return 0;
}
static void way_stamp(const char *file);
/* Windows 9x: fs:[18h] and fs:[30h] are not what they are on Windows NT; REXCORE's stand-ins take their
 * place in every file, runtime DLLs too (they were prepared before this was set: a ReactOS OLE32 without it
 * faulted in Rufus and was kept for other programs).  g_nopeb: the description of the program says no. */
static int g_nopeb;
static int patch_one_now(const char *src, const char *dst, rex_ini *ini, const char *instdir,
                     const char *dstdir, int force_core, int auto_redir, int uni_redir,
                     rex_tier_t tier, char *err, int errsz)
{
    int nredir = 0, rc;
    static char listbuf[4096];
    rexpe_group grp[6]; int ng = 0;
    static const char *vec[256];

    {   /* the program's own DLLs: the destination folder, then the source's */
        int i;
        for (i = 0; i < g_nlx; i++) free(g_lx[i].ex);
        g_nlx = 0;
        set_ldirs(dstdir, src);
        if (!rex_stricmp(g_ldir[0], g_ldir[1])) g_ldir[1][0] = 0;
        {   /* the system's own DLLs are not "beside the program" (MSCOREE.DLL is
             * prepared from the system folder: KERNEL32's FindFirstFileW then
             * counted as the program's, and long names were not found) */
            char sd[MAX_PATH];
            if (GetSystemDirectoryA(sd, MAX_PATH) && !rex_stricmp(g_ldir[1], sd)) g_ldir[1][0] = 0;
        }
    }

    if (force_core) {   /* version spoof + dynamic fallback through REXCORE */
        grp[ng].dll = "REXCORE.DLL"; grp[ng].names = REX_CORE_APIS; grp[ng].n = REX_CORE_API_COUNT;
        grp[ng].keep = NULL; grp[ng].ctx = NULL; ng++;
        if (rexh_cc_split()) {               /* two sets of common controls: rexcore.c keeps their window classes apart */
            grp[ng].dll = "REXCORE.DLL"; grp[ng].names = REX_CC_APIS; grp[ng].n = REX_CC_API_COUNT;
            grp[ng].keep = NULL; grp[ng].ctx = NULL; ng++;
        }
    }
    /* REXSHIM (auto list, or an explicit "Redirect=" list) */
    if (auto_redir) {
        /* auto list: only what this host lacks */
        grp[ng].dll = "REXSHIM.DLL"; grp[ng].names = REX_SHIM_APIS; grp[ng].n = REX_SHIM_API_COUNT;
        grp[ng].keep = ldr_lacks; grp[ng].ctx = NULL; ng++;
        grp[ng].dll = "REXSHIM.DLL"; grp[ng].names = REX_BULK_APIS; grp[ng].n = REX_BULK_API_COUNT;
        grp[ng].keep = ldr_lacks; grp[ng].ctx = REXH_BULK; ng++; /* generated "not available" functions */
    } else {
        const char *v = rex_ini_get(ini, REX_PROFILE_SECTION, "Redirect", "");
        char *tok; int c = 0;
        rex_strlcpy(listbuf, v, sizeof listbuf);
        for (tok = listbuf; *tok; ) {
            while (*tok==' '||*tok==','||*tok=='\t') *tok++ = '\0';
            if (!*tok) break;
            if (c < 256) vec[c++] = tok;
            while (*tok && *tok!=' ' && *tok!=',' && *tok!='\t') tok++;
        }
        /* explicit list: the profile author asked for these, always */
        grp[ng].dll = "REXSHIM.DLL"; grp[ng].names = vec; grp[ng].n = c;
        grp[ng].keep = NULL; grp[ng].ctx = NULL; ng++;
    }
    /* REXUNI *W layer (Win9x), deploying the DLL beside the patched file */
    if (uni_redir) {
        char unisrc[MAX_PATH], unidst[MAX_PATH];
        rex_path_join(instdir, "REXUNI.DLL", unisrc, MAX_PATH);
        rex_path_join(dstdir, "REXUNI.DLL", unidst, MAX_PATH);
        if (rex_stricmp(unisrc, unidst) != 0) CopyFileA(unisrc, unidst, FALSE);
        grp[ng].dll = "REXUNI.DLL"; grp[ng].names = REX_UNI_APIS; grp[ng].n = REX_UNI_API_COUNT;
        grp[ng].keep = NULL; grp[ng].ctx = NULL; ng++;
    }

    /* one pass: every group plus whole-DLL renames for DLLs the host
     * lacks, all in a single new section */
    {
        static const char *ren[REXPE_MAXREN][2]; int nr = 0, nrn = 0, d, ma, mi, ch, ndk = 0; static const char *dk[256];
        char uc[MAX_PATH], rp[MAX_PATH], rd[MAX_PATH], ri[MAX_PATH];
        if (auto_redir && local_file("ucrtbase.dll", uc) && !rexh_has_dll("api-ms-win-crt-runtime-l1-1-0.dll")) {
            ren[nr][0] = "api-ms-win-crt-*"; ren[nr][1] = "ucrtbase.dll"; nr++;
        }
        /* a DLL the runtime folder has keeps its name in the delay-import table:
         * REXCORE takes it from RT\ when it is asked for.  One imported
         * statically is beside the file by now, or else REXSHIM's functions
         * are taken (measured on NT 3.1: GDIPLUS.DLL beside a program that only
         * loads it at run time - "ole32.dll could not be found") */
#define IN_ROSRT(n) (rosrt_file(rd, ri, n, rp), GetFileAttributesA(rp) != 0xFFFFFFFF)
        rex_path_join(instdir, "ROSRT", rd, MAX_PATH); rex_path_join(rd, "ROSRT.INI", ri, MAX_PATH);
        if (auto_redir) {
            char *im = rexpe_import_dlls(src), *dl = rexpe_delay_dlls(src);       /* the DLLs this file names, at load and later */
            for (d = 0; d < REX_MISSING_DLL_COUNT + REX_ABSENT_COUNT && nr < 340; d++) {
                /* a DLL the host lacks goes to REXSHIM - unless it is beside the
                 * program (measured: ReactOS's MSIEXEC.EXE beside its MSI.DLL had
                 * its msi imports sent to REXSHIM, which has a few of them) */
                const char *n = d < REX_MISSING_DLL_COUNT ? REX_MISSING_DLLS[d][0] : REX_ABSENT_DLLS[d - REX_MISSING_DLL_COUNT];
                if (!ldr_named(im, n) && !ldr_named(dl, n)) continue;
                if (rexh_has_dll(n) || local_file(n, uc)) continue;
                { int g; for (g = 0; g < g_nal && rex_stricmp(g_al[g][0], n); g++) ; if (g < g_nal) continue; }      /* a runtime copy placed beside it under a short name (below) */
                if (IN_ROSRT(n)) dk[ndk++] = n;
                ren[nr][0] = n; ren[nr][1] = d < REX_MISSING_DLL_COUNT ? REX_MISSING_DLLS[d][1] : "REXSHIM.DLL"; nr++;
                if (d >= REX_MISSING_DLL_COUNT) ldr_trace("REXLDR: a later system's DLL, answered by REXSHIM", n, 0, 0);
            }
            free(im); free(dl);
        }
        for (d = 0; auto_redir && d < REX_ALT_DLL_COUNT && nr < 420; d++)
            if (!rexh_has_dll(REX_ALT_DLLS[d][0]) && rexh_has_dll(REX_ALT_DLLS[d][1])) {
                if (IN_ROSRT(REX_ALT_DLLS[d][0]) && !local_file(REX_ALT_DLLS[d][0], uc)) dk[ndk++] = REX_ALT_DLLS[d][0];
                ren[nr][0] = REX_ALT_DLLS[d][0]; ren[nr][1] = REX_ALT_DLLS[d][1]; nr++;
            }
        for (d = 0; d < g_nal && nr < 440; d++) { ren[nr][0] = g_al[d][0]; ren[nr][1] = g_al[d][1]; nr++; }
        {   /* the program's own DLLs with long names on an 8.3 drive: by their short names */
            static char lg[128][64], sh[128][16]; int nl = 0, w, f; char *im, *q, ssn[16];
            for (w = 0; w < 2; w++) {
                im = w ? rexpe_delay_dlls(src) : rexpe_import_dlls(src);
                for (q = im; q && *q && nl < 128 && nr < 570; q += lstrlenA(q) + 1) {
                    if (lstrlenA(q) >= 64) continue;
                    /* API sets a program ships are forwarders to KERNEL32 and
                     * UCRTBASE, whose names their imports get (below and in
                     * rexpe.c): NT 3.1 loads none of them (Firefox 115 from its
                     * installer: "failed to initialize properly (0xc000007b)") */
                    if (!rexl_strnicmp(q, "api-ms-", 7) || !rexl_strnicmp(q, "ext-ms-", 7)) continue;
                    for (f = 0; f < nl && rex_stricmp(lg[f], q); f++) ;
                    if (f < nl) continue;
                    if ((g_ldir[0][0] && lfn83(g_ldir[0], q, sh[nl])) || (g_ldir[1][0] && lfn83(g_ldir[1], q, sh[nl])) || (g_ldir[2][0] && lfn83(g_ldir[2], q, sh[nl])) || (g_ldir[3][0] && lfn83(g_ldir[3], q, sh[nl])) || (!w && sys83(q, ssn, sh[nl]) && (note83(q, ssn, sh[nl]), 1))) {      /* (a delay-loaded one goes through REXCORE) */
                        rex_strlcpy(lg[nl], q, 64); ren[nr][0] = lg[nl]; ren[nr][1] = sh[nl]; nr++; nl++;
                        ldr_trace("REXLDR: import by its short name", q, 0, 0);
                    }
                }
                free(im);
            }
        }
        if (auto_redir) {       /* API sets: each import by the DLL that has its functions here (rexdlls.h) */
            static char hs[64][64]; int nh = 0, w, f; char *im, *q;
            for (w = 0; w < 2; w++) {
                im = w ? rexpe_delay_dlls(src) : rexpe_import_dlls(src);
                for (q = im; q && *q && nh < 64 && nr < REXPE_MAXREN - 2; q += lstrlenA(q) + 1) {
                    const char *h = rex_set_host(q);
                    if (!h || (!rex_stricmp(h, "KERNEL32.DLL") && !rexl_strnicmp(q, "api-", 4)) || lstrlenA(q) >= 64) continue;
                    for (f = 0; f < nh && rex_stricmp(hs[f], q); f++) ;
                    if (f < nh || rexh_has_dll(q)) continue;
                    for (f = 0; f < g_nal; f++) if (!rex_stricmp(h, g_al[f][0])) break;
                    if (f < g_nal) h = g_al[f][1];                       /* the runtime copy beside the program */
                    else if (!local_file(h, uc) && !rexh_has_dll(h)) for (f = 0; f < REX_MISSING_DLL_COUNT; f++) if (!rex_stricmp(h, REX_MISSING_DLLS[f][0])) h = REX_MISSING_DLLS[f][1];
                    rex_strlcpy(hs[nh], q, 64); ren[nr][0] = hs[nh++]; ren[nr][1] = h; nr++;
                    ldr_trace("REXLDR: API set", q, 0, 0);
                }
                free(im);
            }
        }
        if (auto_redir && nr < REXPE_MAXREN && !rexh_has_dll("api-ms-win-core-synch-l1-1-0.dll")) {
            ren[nr][0] = "api-ms-win-core-*"; ren[nr][1] = "KERNEL32.DLL"; nr++;
        }
        {   /* NT 3.1 binds by FirstThunk: rebuilt import table (see rexpe.c) */
            const char *ir = ini ? rex_ini_get(ini, REX_PROFILE_SECTION, "IatRelocate", "auto") : "auto";
            rexpe_set_iatrel((*ir == '1') || ((*ir == 'a' || *ir == 'A') && tier == REX_TIER_NT31));
        }
        rexpe_set_pebfix((GetVersion() & 0x80000000UL) != 0 && !g_nopeb);
        err[0] = 0;
        {
            /* a DLL with thread-local storage: REXCORE has to give it its TLS
             * index before its own code runs (systems before Windows Vista
             * do that only for DLLs present at process start) - an import of
             * REXCORE!RexTlsEntry and an entry stub that calls it */
            const char *pre[1][2]; int np = 0, hd = 0;
#ifndef _WIN64
            if (force_core && rexpe_is_dll(src) == 1 && rexpe_has_tls(src)) { pre[0][0] = "REXCORE.DLL"; pre[0][1] = "RexTlsEntry"; np = 1; }
            else if (force_core && rexpe_packed(src)) { pre[0][0] = "REXCORE.DLL"; pre[0][1] = "RexHdrEntry"; np = hd = 1; }
#endif
            rexg_file(shown_name(src)); rexpe_set_progress(prep_progress); rexpe_set_note(prep_note);
            rexpe_set_delay_keep(dk, ndk);
            rc = rexpe_patch_ex2(src, dst, grp, ng, (const char *const (*)[2])ren, nr,
                                 (const char *const (*)[2])pre, np, &nredir, &nrn, err, errsz);
            rexpe_set_delay_keep(NULL, 0);
            if (rc != REXPE_OK) return rc;
            if (hd) ldr_trace("REXLDR: header of its own for a packed DLL", dst, (DWORD)rexpe_hdr_entry(dst, src), 0);
            else if (np) {
                int tr, th = 0;
                rexpe_set_tlscb(tier == REX_TIER_NT31 || tier == REX_TIER_NT35);
                tr = rexpe_tls_entry(dst);
                if (tr == REXPE_OK && (GetVersion() & 0x80000000UL)) th = rexpe_tls_hide(dst);      /* Windows 95 loads no DLL with a TLS directory later */
                ldr_trace("REXLDR TLS entry stub", dst, (DWORD)tr, (DWORD)th);
            }
        }
        {   int f = rexf_fit(dst, &rc, &ma, &mi, &ch);
            ldr_trace("REXLDR patched", dst, GetVersion(), (DWORD)((ma << 24) | (mi << 16) | ((rc & 0xFF) << 8) | (f << 4) | (ch & 0xF)));
        }
    }
    way_stamp(dst);
    return REXPE_OK;
}
static int patch_one(const char *src, const char *dst, rex_ini *ini, const char *instdir,
                     const char *dstdir, int force_core, int auto_redir, int uni_redir,
                     rex_tier_t tier, char *err, int errsz)
{
    int was = rm_there(dst), rc; DWORD kb = rm_kb(src);
    if (kb) kb += kb / 32 + 64;                              /* the section with the new imports */
    if (g_full || !rm_fits(dst, kb)) { rm_want(dst, kb, was); rex_strlcpy(err, "the drive is full", errsz); return REXPE_ERR_WRITE; }
    rc = patch_one_now(src, dst, ini, instdir, dstdir, force_core, auto_redir, uni_redir, tier, err, errsz);
    if (rc == REXPE_OK) { if (!was) rm_add(RM_NEW, dst, NULL, kb); }
    else if (rc == REXPE_ERR_WRITE && !was && !rm_fits(dst, kb)) { DeleteFileA(dst); rm_want(dst, kb, 0); }
    return rc;
}

/* Does the PE file have REX's section already (patched before)? */
/* REXPREP.TXT in RetroExtender's folder: the number of its way of preparing
 * programs (tools/prepno.py).  It is written, and gets a new time, only when
 * that number changes; what was prepared before that time is prepared again.
 * Another REXSHIM.DLL with the same number is only copied beside the programs. */
static void prep_ref(const char *instdir, char *out)
{
    static char ref[MAX_PATH], from[MAX_PATH]; HANDLE h; char b[16]; DWORD n = 0; SYSTEMTIME st; FILETIME ft;
    if (!ref[0] || rex_stricmp(from, instdir)) {
        rex_strlcpy(from, instdir, MAX_PATH); rex_path_join(instdir, "REXPREP.TXT", ref, MAX_PATH);
        h = CreateFileA(ref, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) { ReadFile(h, b, 8, &n, NULL); CloseHandle(h); }
        b[n < 9 ? n : 0] = 0;
        if (lstrcmpA(b, REX_PREPNO)) {
            h = CreateFileA(ref, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (h == INVALID_HANDLE_VALUE) rex_path_join(instdir, "REXSHIM.DLL", ref, MAX_PATH);      /* a folder that cannot be written */
            else {
                WriteFile(h, REX_PREPNO "\r\n", 10, &n, NULL);
                GetSystemTime(&st); SystemTimeToFileTime(&st, &ft); SetFileTime(h, NULL, NULL, &ft); CloseHandle(h);
                ldr_trace("REXLDR: another way of preparing programs", REX_PREPNO, 0, 0);
            }
        }
    }
    rex_strlcpy(out, ref, MAX_PATH);
}
/* A prepared file carries the number of the way it was prepared in: "REXN" and the number at 2Ch of its header, where
 * linkers write zeros.  (By the time of REXPREP.TXT alone, a computer whose clock is behind - an empty CMOS battery, or
 * Windows 95 in QEMU after 22 o'clock, which reads the hour wrongly - kept everything an older REX had prepared: WinRAR
 * went on with the old copy of OLE32.)  1: written / read */
#define WAY_AT 0x2C
/* Setup is copying RetroExtender's files, or was cut off while it did (REXSETUP writes SETUP.RUN first and deletes it when
 * all files are there).  A program prepared in that time gets the number 0: some of the runtime may have been missing
 * ("The procedure entry point ImageList_GetImageCount could not be located", and it stayed so after Setup had been
 * repeated).  It is prepared once more as soon as Setup has come to its end. */
static int unfinished(void)
{
    static int r = -1; char p[MAX_PATH], d[MAX_PATH];
    if (r < 0) { p[0] = 0; GetModuleFileNameA(NULL, p, MAX_PATH); rex_dirname(p, d, MAX_PATH); rex_path_join(d, "SETUP.RUN", p, MAX_PATH); r = GetFileAttributesA(p) != 0xFFFFFFFFUL; }
    return r;
}
static DWORD way_no(void) { const char *c = REX_PREPNO; DWORD v = 0; for (; *c; c++) v = (v << 4) | (DWORD)(*c <= '9' ? *c - '0' : *c - 'A' + 10); return v; }
static int way_header(const char *file, DWORD access, DWORD *w, int put)
{
    HANDLE h = CreateFileA(file, access, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); DWORD n; BYTE b[0x40]; int ok = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, b, sizeof b, &n, NULL) && n == sizeof b && b[0] == 'M' && b[1] == 'Z' && *(DWORD *)(b + 0x3C) >= WAY_AT + 8) {
        w[0] = *(DWORD *)(b + WAY_AT); w[1] = *(DWORD *)(b + WAY_AT + 4); ok = 1;
        if (put && (w[0] == 0x4E584552UL || (!w[0] && !w[1]))) {
            w[0] = 0x4E584552UL /* "REXN" */; w[1] = unfinished() ? 0 : way_no();
            ok = SetFilePointer(h, WAY_AT, NULL, FILE_BEGIN) == WAY_AT && WriteFile(h, w, 8, &n, NULL) && n == 8;
        }
    }
    CloseHandle(h);
    return ok;
}
static void way_stamp(const char *file) { DWORD w[2]; way_header(file, GENERIC_READ | GENERIC_WRITE, w, 1); }
static int same_size(const char *a, const char *b);
/* A program runs with the REXSHIM.DLL and REXCORE.DLL beside it, and those are of an older RetroExtender than this one: started
 * from its own icon after an update.  Files in use cannot be replaced, so what is prepared for that runtime stays as it is until
 * the program has ended.  (Measured on Windows 98 with Firefox 13, prepared by an earlier RetroExtender: its DLLs were prepared
 * again while it started, for functions the REXSHIM.DLL in memory does not have; "illegal operation", at this start and at every
 * later one, as nothing ever replaced the runtime.)  Windows 9x puts the new runtime there at its next start (WININIT.INI); on NT
 * the program's next start goes through REXLDR (rexcore.c, update_start). */
static int in_use_now(const char *f)
{
    HANDLE h = CreateFileA(f, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL); DWORD e = GetLastError(), a;
    if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return 0; }
    if (e == ERROR_SHARING_VIOLATION) return 1;
    a = GetFileAttributesA(f);
    return e == ERROR_ACCESS_DENIED && a != 0xFFFFFFFFUL && !(a & FILE_ATTRIBUTE_READONLY) && (GetVersion() & 0x80000000UL);
}
static int kept_dir(const char *dir, const char *instdir)
{
    static char was[8][MAX_PATH]; static int res[8], n; static const char *const rt[] = { "REXSHIM.DLL", "REXCORE.DLL", "REXUNI.DLL" };
    char d[MAX_PATH], s[MAX_PATH]; int i, r = 0; WIN32_FIND_DATAA a, b; HANDLE h;
    if (!rex_stricmp(dir, instdir)) return 0;
    for (i = 0; i < n; i++) if (!rex_stricmp(was[i], dir)) return res[i];
    rex_path_join(dir, rt[0], d, MAX_PATH); rex_path_join(instdir, rt[0], s, MAX_PATH);
    if ((h = FindFirstFileA(d, &a)) != INVALID_HANDLE_VALUE) {
        FindClose(h);
        if ((h = FindFirstFileA(s, &b)) != INVALID_HANDLE_VALUE) { FindClose(h); r = CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime) < 0 && in_use_now(d); }
    }
    if (n < 8) { rex_strlcpy(was[n], dir, MAX_PATH); res[n++] = r; }
    if (!r) return 0;
    ldr_trace("REXLDR: a program runs with an older RetroExtender here, its files stay", dir, 0, 0);
    if (GetVersion() & 0x80000000UL) for (i = 0; i < 3; i++) {
        char bd[MAX_PATH], nw[MAX_PATH], t[16]; DWORD k = 0;
        rex_path_join(dir, rt[i], d, MAX_PATH); rex_path_join(instdir, rt[i], s, MAX_PATH);
        rex_strlcpy(t, rt[i], sizeof t); lstrcpyA(strrchr(t, '.'), ".NEW");
        rex_path_join(dir, "_REX", bd, MAX_PATH); rex_path_join(bd, t, nw, MAX_PATH);
        if (GetFileAttributesA(d) == 0xFFFFFFFFUL || same_size(s, nw)) continue;         /* (asked for before) */
        CreateDirectoryA(bd, NULL);
        if (CopyFileA(s, nw, FALSE)) k = (DWORD)rexboot9(d, nw);
        ldr_trace("REXLDR: the new one comes at the next start of Windows", d, k, k ? 0 : GetLastError());
        if (!k) DeleteFileA(nw);
    }
    return r;
}
static int kept_old(const char *file, const char *instdir)
{
    char d[MAX_PATH], f[MAX_PATH];
    rex_dirname(file, d, MAX_PATH);
    if (!rex_stricmp(rex_basename(d), "_REX")) { rex_dirname(d, f, MAX_PATH); rex_strlcpy(d, f, MAX_PATH); }
    rex_path_join(d, "REXSHIM.DLL", f, MAX_PATH);
    if (GetFileAttributesA(f) == 0xFFFFFFFFUL) { if (!g_pdir[0]) return 0; rex_strlcpy(d, g_pdir, MAX_PATH); }      /* (a folder below the program's) */
    return kept_dir(d, instdir);
}
/* REXCORE sent the program here to be brought up to date (update_start) and ends it: until then its runtime is in use */
static void update_wait(const char *dir)
{
    char f[MAX_PATH]; int i;
    if (!GetEnvironmentVariableA("REX_UPD", f, 8)) return;
    SetEnvironmentVariableA("REX_UPD", NULL);
    rex_path_join(dir, "REXSHIM.DLL", f, MAX_PATH);
    for (i = 0; i < 100 && in_use_now(f); i++) Sleep(100);
    ldr_trace("REXLDR: waited for the program's old runtime", f, (DWORD)i * 100, 0);
}
/* was FILE prepared in an older way than RetroExtender's present one? */
static int older_than_shim(const char *file, const char *instdir)
{
    char sh[MAX_PATH]; WIN32_FIND_DATAA fa, fb; HANDLE h1, h2; int older = 0; DWORD w[2];
    if (kept_old(file, instdir)) return 0;
    prep_ref(instdir, sh);
    if (way_header(file, GENERIC_READ, w, 0) && w[0] == 0x4E584552UL) return w[1] ? w[1] != way_no() : !unfinished();
    h1 = FindFirstFileA(file, &fa); h2 = FindFirstFileA(sh, &fb);
    if (h1 != INVALID_HANDLE_VALUE && h2 != INVALID_HANDLE_VALUE &&
        CompareFileTime(&fa.ftLastWriteTime, &fb.ftLastWriteTime) < 0) older = 1;
    if (h1 != INVALID_HANDLE_VALUE) FindClose(h1);
    if (h2 != INVALID_HANDLE_VALUE) FindClose(h2);
    return older;
}
/* is A a younger file than B? */
static int younger(const char *a, const char *b)
{
    WIN32_FIND_DATAA fa, fb; HANDLE h1 = FindFirstFileA(a, &fa), h2 = FindFirstFileA(b, &fb); int y;
    y = h1 != INVALID_HANDLE_VALUE && h2 != INVALID_HANDLE_VALUE && CompareFileTime(&fa.ftLastWriteTime, &fb.ftLastWriteTime) > 0;
    if (h1 != INVALID_HANDLE_VALUE) FindClose(h1);
    if (h2 != INVALID_HANDLE_VALUE) FindClose(h2);
    return y;
}
/* the original back over a prepared program; a program that is running (a
 * service started at boot, ImDisk's RAM disk starter on NT 3.1) cannot be
 * written but can be renamed: it moves into _REX\ (NAME.EXE as NAME.REX), deleted now
 * or at the next start of Windows */
/* a file that is in use (a program or DLL of a running service) cannot be
 * written but can be renamed: it moves into bdir (NAME.EXE as NAME.REX,
 * NAME.DLL as NAME.RDL), deleted now or at the next start of Windows.
 * 1: path is free to be written (it was not in use, or was moved aside) */
static int free_busy(const char *path, const char *bdir)
{
    char old[MAX_PATH], b[MAX_PATH], *dot; HANDLE h;
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    h = CreateFileA(path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return 1; }
    if (GetFileAttributesA(path) == 0xFFFFFFFF) return 1;
    rex_strlcpy(b, rex_basename(path), MAX_PATH - 5);
    dot = strrchr(b, '.');
    if (dot) {
        char e1 = dot[1] ? dot[1] : 'X', e2 = dot[1] && dot[2] ? dot[2] : 'X';
        dot[1] = 'R'; dot[2] = e1; dot[3] = e2; dot[4] = 0;
    } else lstrcatA(b, ".RXO");
    CreateDirectoryA(bdir, NULL);
    rex_path_join(bdir, b, old, MAX_PATH);
    SetFileAttributesA(old, FILE_ATTRIBUTE_NORMAL);
    if (!DeleteFileA(old)) MoveFileExA(old, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
    if (!MoveFileA(path, old)) return 0;
    if (!DeleteFileA(old)) MoveFileExA(old, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
    ldr_trace("REXLDR: in use - renamed aside", old, 0, 0);
    return 1;
}

/* A big file goes from one place to the other by renaming it, not by a copy:
 * a game of 376 MB in one file (measured) needs the disk room and the time
 * for one more copy of itself then, not for two.  1: from is now to. */
#define BIG_FILE 0x800000UL
#define AGAIN_MIN 0x400000UL    /* from here on only what changes is written again (Chrome's DLL: 13 minutes for all of it, on NT 3.1 in QEMU) */
#define MOVE_FILE 0x100000UL
static int move_big(const char *from, const char *to)
{
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(from, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    FindClose(h);
    if (!fd.nFileSizeHigh && fd.nFileSizeLow < MOVE_FILE) return 0;
    SetFileAttributesA(to, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(to);
    return MoveFileA(from, to);              /* (fails when it is in use, or to still exists: copied then) */
}

/* the original back over a prepared program, also one that is running (a
 * service started at boot, ImDisk's RAM disk starter on NT 3.1) */
static int restore_orig(const char *backup, const char *path, const char *bdir)
{
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    if (move_big(backup, path) || CopyFileA(backup, path, FALSE)) return 1;
    return free_busy(path, bdir) && CopyFileA(backup, path, FALSE);
}

static int has_rex_section(const char *path)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    unsigned char b[4096]; DWORD got = 0; int r = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, b, sizeof b, &got, NULL) && got >= 0x40 && b[0] == 'M' && b[1] == 'Z') {
        DWORD pe = *(DWORD *)(b + 0x3C);
        if (pe + 24 < got && !memcmp(b + pe, "PE\0\0", 4)) {
            unsigned ns = *(unsigned short *)(b + pe + 6), oh = *(unsigned short *)(b + pe + 20), i;
            unsigned char *sec = b + pe + 24 + oh;
            for (i = 0; i < ns && sec + 40 * (i + 1) <= b + got; i++)
                if (!memcmp(sec + 40 * i, ".rex\0", 5)) r = 1;
        }
    }
    CloseHandle(h);
    return r;
}

/* A program's own DLL that has the name of one of REX's runtime DLLs (Office
 * 2007 brings its own RICHED20.DLL): prepared, it has REX's section like a
 * copy of ours, but its original is in _REX\ - copies of ours never have one
 * there.  After an update of REX it was taken for an old copy and Wine's was
 * written over it (measured: no CreateTextBoxLayout any more, Excel's charts
 * without a single letter).  1: the program's own, not to be replaced; one
 * that was replaced before (another link time than its original) gets its
 * original back and is prepared again when it is loaded. */
static DWORD link_time(const char *path)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    unsigned char b[1024]; DWORD got = 0, r = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, b, sizeof b, &got, NULL) && got >= 0x40 && b[0] == 'M' && b[1] == 'Z' && *(DWORD *)(b + 0x3C) + 24 < got) r = *(DWORD *)(b + *(DWORD *)(b + 0x3C) + 8);
    CloseHandle(h);
    return r;
}
static int own_dll(const char *dir, const char *name, const char *d)
{
    char bd[MAX_PATH], o[MAX_PATH];
    rex_path_join(dir, "_REX", bd, MAX_PATH); rex_path_join(bd, name, o, MAX_PATH);
    if (GetFileAttributesA(o) == 0xFFFFFFFF || has_rex_section(o)) return 0;
    if (link_time(o) != link_time(d) && restore_orig(o, d, bd)) ldr_trace("REXLDR: the program's own DLL again", d, 0, 0);
    return 1;
}

/* is path inside dir (both full paths)? */
static int under_dir(const char *path, const char *dir)
{
    int n = lstrlenA(dir);
    if (n <= 0 || lstrlenA(path) <= n) return 0;
    if (rexl_strnicmp(path, dir, n) != 0) return 0;
    return path[n] == '\\' || dir[n - 1] == '\\';
}

/* copy a runtime file from REXLDR's folder unless the destination has one at least as new */
/* RetroExtender's own runtime is never prepared.  Measured on NT 3.1: a
 * program that loaded REXSHIM.DLL by its path had REXCORE ask for it, and
 * the prepared copy called itself through REXCORE's GetProcAddress until the
 * stack ran out - every program of that folder then failed to start
 * (0xc00000fd, "failed to initialize properly"). */
static int rex_runtime(const char *path)
{
    const char *b = rex_basename(path);
    return !rex_stricmp(b, "REXSHIM.DLL") || !rex_stricmp(b, "REXCORE.DLL") || !rex_stricmp(b, "REXUNI.DLL") || !rex_stricmp(b, "REXDX.DLL") || !rex_stricmp(b, "REXWRT.DLL") ||
           !rex_stricmp(b, "REX64.EXE") || !rex_stricmp(b, "REX64W.EXE") || rexl_own_exe(b);
}
/* (a copy that was cut off - the machine stopped in the middle - is newer than its original, but no copy) */
static int same_size(const char *a, const char *b)
{
    WIN32_FIND_DATAA x, y; HANDLE h = FindFirstFileA(a, &x), g = FindFirstFileA(b, &y); int r = h != INVALID_HANDLE_VALUE && g != INVALID_HANDLE_VALUE && x.nFileSizeLow == y.nFileSizeLow;
    if (h != INVALID_HANDLE_VALUE) FindClose(h);
    if (g != INVALID_HANDLE_VALUE) FindClose(g);
    return r;
}
/* One run of REXLDR looks at a folder once.  Every DLL that loads with the file
 * being prepared asks for the same runtime beside it again (measured on NT 3.1
 * with Office 2007's Setup: the DLL of a custom action imports thirteen others,
 * each of them went through the list of forty runtime DLLs - ten seconds, the
 * file itself took three).  1: name was there before in this run */
static int once(char (*done)[MAX_PATH], int max, int *n, const char *name)
{
    int i;
    for (i = 0; i < *n; i++) if (!rex_stricmp(done[i], name)) return 1;
    if (*n < max) rex_strlcpy(done[(*n)++], name, MAX_PATH);
    return 0;
}
static void deploy(const char *instdir, const char *dir, const char *name)
{
    static char done[48][MAX_PATH]; static int ndone; char s[MAX_PATH], d[MAX_PATH];
    rex_path_join(instdir, name, s, MAX_PATH);
    rex_path_join(dir, name, d, MAX_PATH);
    if (once(done, 48, &ndone, d)) return;
    if (rex_stricmp(s, d) == 0 || GetFileAttributesA(s) == 0xFFFFFFFF) return;
    if (GetFileAttributesA(d) != 0xFFFFFFFF && kept_dir(dir, instdir)) return;
    /* (a copy prepared like a program's DLL by an earlier RetroExtender, see
     * rex_runtime(): newer than the original, but replaced) */
    if ((has_rex_section(d) || !file_newer(d, s) || !same_size(d, s)) && !CopyFileA(s, d, FALSE)) {
        /* in use by a running program (a service): moved aside, then copied */
        char bd[MAX_PATH]; DWORD e = GetLastError();
        if (rm_noroom(e)) return;                                             /* (what is there stays) */
        rex_path_join(dir, "_REX", bd, MAX_PATH);
        if (!free_busy(d, bd) || !CopyFileA(s, d, FALSE)) ldr_trace("REXLDR could not renew", d, e, GetLastError());
    }
}

static void deploy_rex(const char *instdir, const char *dir, int is9x)
{
    if (!rex_stricmp(dir, instdir)) return;
    deploy(instdir, dir, "REXSHIM.DLL");
    deploy(instdir, dir, "REXCORE.DLL");
    if (is9x) deploy(instdir, dir, "REXUNI.DLL");
}
/* the folders all programs share: their copies of REX's own DLLs follow an update */
static void deploy_shared(const char *instdir)
{
    static const char *const sub[] = { "RT", "COM" }; char d[MAX_PATH], f[MAX_PATH]; int i;
    for (i = 0; i < 2; i++) {
        rex_path_join(instdir, sub[i], d, MAX_PATH); rex_path_join(d, "REXSHIM.DLL", f, MAX_PATH);
        if (GetFileAttributesA(f) != 0xFFFFFFFFUL) deploy_rex(instdir, d, (GetVersion() & 0x80000000UL) != 0);
    }
}

/* the ReactOS runtime DLLs of REXLDR's ROSRT\ folder that the system has no
 * DLL of that name for (as REXSETUP does for packages), patched for this
 * host, into dir - unless dir has a file of that name already */
/* Visual C++ runtime DLLs (VCRT\, tools/mkvcrt.py): one a file imports and
 * the system lacks goes beside it under its 8.3 name, and the import is
 * pointed at that name (an alias, as for ROSRT) - then the DLLs it imports
 * in turn.  The 2005 / 2008 runtimes only where Windows has no side-by-side
 * assemblies (before XP): there they would refuse to load without their
 * manifest (R6034).  The Universal CRT for its api-ms-win-crt-* sets. */
static int vcrt_sxs(const char *dll)
{
    const char *v = dll; int n = lstrlenA(dll);
    for (; *v && (*v < '0' || *v > '9'); v++) ;
    (void)n;
    return (v[0] == '8' || v[0] == '9') && v[1] == '0';
}
/* is NAME (long or 8.3) in the folder of the program that loads the DLL of folder dir? */
static int in_pdir(const char *dir, const char *name)
{
    char f[MAX_PATH], sh[16];
    if (!g_pdir[0] || !rex_stricmp(g_pdir, dir)) return 0;
    rex_path_join(g_pdir, name, f, MAX_PATH);
    return GetFileAttributesA(f) != 0xFFFFFFFF || lfn83(g_pdir, name, sh);
}
/* A runtime DLL of Microsoft's was put beside a program (it has no mark of its own and gets an original like the program's files): it is
 * RetroExtender's to take away when the program goes (shimapi167.c own167). */
static void note_put(const char *dst)
{
    char d[MAX_PATH], b[MAX_PATH]; rex_dirname(dst, d, MAX_PATH); rex_path_join(d, "_REX", b, MAX_PATH); CreateDirectoryA(b, NULL);
    rex_path_join(b, "PUT.INI", d, MAX_PATH); WritePrivateProfileStringA("put", rex_basename(dst), "1", d);
}
static void deploy_vcrt(const char *instdir, const char *dir, const char *file, int depth)
{
    char ini[MAX_PATH], vdir[MAX_PATH], sn[40], src[MAX_PATH], dst[MAX_PATH], *im, *q;
    DWORD v = GetVersion(); int sxs = !(v & 0x80000000UL) && (LOBYTE(LOWORD(v)) > 5 || (LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v)) >= 1));
    int ucrt = 0;
    if (depth > 4) return;
    rex_path_join(instdir, "VCRT", vdir, MAX_PATH);
    rex_path_join(vdir, "VCRT.INI", ini, MAX_PATH);
    if (GetFileAttributesA(ini) == 0xFFFFFFFF) return;
    im = rexpe_import_dlls(file);
    for (q = im; q && *q; q += lstrlenA(q) + 1) {
        const char *want = q; HMODULE m; int i;
        if (!rexl_strnicmp(q, "api-ms-win-crt-", 15)) { if (ucrt++) continue; want = "ucrtbase.dll"; }
        if (!ini_str("copy", want, "", sn, sizeof sn, ini) || !sn[0]) continue;
        if (sxs && vcrt_sxs(want)) continue;
        rex_path_join(dir, want, dst, MAX_PATH);
        if (GetFileAttributesA(dst) != 0xFFFFFFFF) continue;         /* the program's own copy */
        { char sh[16]; if (lfn83(dir, want, sh)) continue; }         /* ... with a long name on an 8.3 drive (Firefox's vcruntime140.dll) */
        if (in_pdir(dir, want)) continue;                            /* ... in the program's folder */
        m = GetModuleHandleA(want);
        if (!m) m = rexh_probe_load(want, 1);
        if (m) {                                                       /* the system has it */
            if (!GetModuleHandleA(want)) FreeLibrary(m);
            continue;
        }
        rex_path_join(vdir, sn, src, MAX_PATH);
        rex_path_join(dir, sn, dst, MAX_PATH);
        /* nothing to put there: the name stays, so that a copy the process has loaded from elsewhere is found by it
         * (NetBeans' starter loads Java's vcruntime140.dll first, then jvm.dll from another folder) */
        if (GetFileAttributesA(src) == 0xFFFFFFFF && GetFileAttributesA(dst) == 0xFFFFFFFF && !in_pdir(dir, sn)) { ldr_trace("VC++ runtime: not in RetroExtender's folder", src, 0, 0); continue; }
        if (rex_stricmp(sn, want)) {
            for (i = 0; i < g_nal; i++) if (!rex_stricmp(g_al[i][0], want)) break;
            if (i == g_nal && g_nal < 40 && lstrlenA(want) < 40) {
                rex_strlcpy(g_al[g_nal][0], want, 40); rex_strlcpy(g_al[g_nal][1], sn, 40); g_nal++;
            }
        }
        if (GetFileAttributesA(dst) == 0xFFFFFFFF && in_pdir(dir, sn)) continue;      /* (put there for the program itself) */
        if (GetFileAttributesA(dst) == 0xFFFFFFFF) {
            if (!CopyFileA(src, dst, FALSE)) { ldr_trace("VC++ runtime: copy failed", dst, GetLastError(), 0); continue; }
            ldr_trace("VC++ runtime placed beside the program", dst, 0, 0); note_put(dst);
        }
        deploy_vcrt(instdir, dir, dst, depth + 1);
    }
    free(im);
}
#include "rexsxs.h"
/* the ROSRT DLLs a file needs: the ones it imports, and the ones those
 * import in turn (ReactOS's msi.dll -> ole32.dll -> rpcrt4.dll) - a
 * program gets only these beside it (each ROSRT DLL is MBs; every program
 * got all of them) */
/* Is the key there (an empty value counts)?  "Not there" is answered with a
 * plain character: Windows 95 takes control characters off the default text
 * as it does with blanks - with "\001" every runtime DLL counted as one that
 * comes on demand only, and no program got the common controls (measured:
 * 7-Zip's installer, "class not registered msctls_progress32"). */
static int ini_has(const char *sec, const char *key, const char *ini)
{
    char v[8];
    ini_str(sec, key, "?", v, sizeof v, ini);
    return v[0] != '?';
}
static int rosrt_in(char (*set)[40], int n, const char *dll)
{
    int i;
    for (i = 0; i < n; i++) if (!rex_stricmp(set[i], dll)) return 1;
    return 0;
}
static int rosrt_add(char (*set)[40], int n, const char *q, const char *rini)
{
    const char *h = rex_set_host(q);
    if (h && rexh_has_dll(q)) h = NULL;                                  /* (Windows 7 and later have the sets themselves) */
    if (h) q = h;
    if (n >= 32 || lstrlenA(q) >= 40 || !ini_has("copy", q, rini) || rosrt_in(set, n, q)) return n;
    rex_strlcpy(set[n], q, 40);
    return n + 1;
}
/* A system that has COM itself keeps it: OLE32, OLEAUT32 or RPCRT4 of the
 * runtime come beside a program only when it asks for a function that neither
 * the system's older DLL nor REXSHIM has.  Two OLE32 in one process know
 * nothing of each other's apartments, dragging to and from Explorer goes
 * through the system's, and a BSTR of one OLEAUT32 is not to be freed by the
 * other.  (Measured on Windows 95: 7-Zip's installer, which wants no more than
 * CoInitialize and CoCreateInstance, got ReactOS's OLE32 because the system's
 * has no CoInitializeEx, and with it an RPCRT4 that wants NtCancelIoFile.)
 * 1: file can do with the system's */
static int file_major(const char *path);
static int sys_msiexec(char *out);
static int msi_schema(const char *pkg);
/* Windows Installer of the system, from before version 3 (98, NT 4.0 and 2000 as they came, XP's first): its main number, else 0 */
static int old_installer(void)
{
    static int r = -1; char x[MAX_PATH], d[MAX_PATH], f[MAX_PATH]; int v;
    if (r < 0) { r = 0; if (sys_msiexec(x) && GetSystemDirectoryA(d, MAX_PATH)) { rex_path_join(d, "MSI.DLL", f, MAX_PATH); v = file_major(f); if (v > 0 && v < 3) r = v; } }
    return r;
}
static int young_file(const char *f)                                          /* (rexlegacy.h; a prepared file keeps what is asked about) */
{
    BYTE b[1024]; DWORD n = 0, pe; int r = 0; HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, b, sizeof b, &n, NULL) && n > 0x40 && b[0] == 'M' && b[1] == 'Z' && (pe = *(DWORD *)(b + 0x3C)) < n && pe + sizeof(IMAGE_NT_HEADERS) <= n && *(DWORD *)(b + pe) == IMAGE_NT_SIGNATURE)
        r = rexl_young_image((const IMAGE_NT_HEADERS *)(b + pe));
    CloseHandle(h);
    return r;
}
/* Remote procedure calls of its own, and not the marshalling of COM (that is OLE32's, which works with the system's RPCRT4): the RPCRT4
 * of Windows NT 4.0 and 9x has the functions, but refuses descriptions a later MIDL wrote with error 1829, "wrong stub version" (measured
 * on NT 4.0 SP6a: Office 2007's set-up could not talk to its source engine).  Both ends are prepared programs and get RetroExtender's. */
static int old_rpc(void) { DWORD v = GetVersion(); return (v & 0x80000000UL) || LOBYTE(LOWORD(v)) == 4; }
static int plain_rpc(const char *file)
{
    static const char *const com[] = { "NdrDllGetClassObject", "NdrDllRegisterProxy", "NdrStubCall", "NdrStubCall2", "NdrCStdStubBuffer_Release", "CStdStubBuffer_QueryInterface", "NdrOleAllocate" };
    BYTE b[1024]; DWORD got = 0, pe; HANDLE h; char *n, *q; int i, r = 0;
    if (!old_rpc()) return 0;
    h = CreateFileA(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    if (!ReadFile(h, b, sizeof b, &got, NULL)) got = 0; CloseHandle(h);
    if (got < 0x100 || b[0] != 'M' || b[1] != 'Z' || (pe = *(DWORD *)(b + 0x3C)) > got - 0x40 || b[pe + 26] < 7 || b[pe + 26] >= 48) return 0;     /* (Visual C++ 2002 and later) */
    n = rexpe_import_names(file, "RPCRT4.DLL");
    for (q = n; q && *q; q += lstrlenA(q) + 1) {
        if (!rexl_strnicmp(q, "NdrClientCall", 13) || !rexl_strnicmp(q, "NdrServerCall", 13) || !rexl_strnicmp(q, "NdrAsync", 8)) r = 1;
        for (i = 0; i < 7; i++) if (!strcmp(q, com[i])) { free(n); return 0; }
    }
    free(n); return r;
}
static int system_will_do(const char *file, const char *dll, const char *rini)
{
    char *n, *q; HMODULE m; int i, r = 1;
    /* a set-up program of today brings a package for Windows Installer 3 or later ("1613", measured with Java 8u513 on 2000, whose
     * installer is 2.0): it works with RetroExtender's, as on the systems that have none */
    if (!rex_stricmp(dll, "MSI.DLL") && old_installer() && (young_file(file) || !rex_stricmp(rex_basename(file), "MSIEXEC.EXE") || GetEnvironmentVariableA("REX_MSI", NULL, 0))) { ldr_trace("REXLDR: the system's Windows Installer is too old for it", file, (DWORD)old_installer(), 0); return 0; }
    if (!rex_stricmp(dll, "RPCRT4.DLL") && plain_rpc(file)) { ldr_trace("REXLDR: the system's remote procedure calls are too old for it", file, 0, 0); return 0; }
    if (!ini_has("demand", dll, rini) || rexl_soft_gl(dll)) return 0;
    m = GetModuleHandleA(dll);
    if (!m) m = rexh_probe_load(dll, 1);
    if (!m) return 0;
    n = rexpe_import_names(file, dll);
    for (q = n; q && r && *q; q += lstrlenA(q) + 1) {
        if (*q == '#') { if (!GetProcAddress(m, (LPCSTR)(ULONG_PTR)atoi(q + 1))) r = 0; continue; }
        if (GetProcAddress(m, q)) continue;
        for (i = 0; i < REX_SHIM_API_COUNT && strcmp(REX_SHIM_APIS[i], q); i++) ;
        if (i == REX_SHIM_API_COUNT) r = 0;                        /* (a "not available" answer of REXSHIM does not count) */
        if (!r) ldr_trace("REXLDR: the system's DLL is too old for it", q, 0, 0);
    }
    free(n);
    return r;
}
/* the same question for the program's own DLLs that load with it: one OLE32 for all of them */
static int rosrt_local(const char *file, const char *dir, const char *rini, char (*set)[40], int n, int depth)
{
    static char seen[48][40]; static int nseen; char *im = rexpe_import_dlls(file), *q, f[MAX_PATH]; int i;
    if (!depth) nseen = 0;
    for (q = im; q && *q; q += lstrlenA(q) + 1) {
        char *im2, *p;
        if (lstrlenA(q) >= 40 || rex_runtime(q)) continue;
        for (i = 0; i < nseen; i++) if (!rex_stricmp(seen[i], q)) break;
        if (i < nseen || nseen == 48) continue;
        rex_path_join(dir, q, f, MAX_PATH);
        if (GetFileAttributesA(f) == 0xFFFFFFFF) continue;
        rex_strlcpy(seen[nseen++], q, 40);
        im2 = rexpe_import_dlls(f);
        for (p = im2; p && *p; p += lstrlenA(p) + 1) {
            if (ini_has("demand", p, rini) && rexh_has_dll(p) && !system_will_do(f, p, rini)) n = rosrt_add(set, n, p, rini);
        }
        free(im2);
        if (depth < 4) n = rosrt_local(f, dir, rini, set, n, depth + 1);
    }
    free(im);
    return n;
}
/* "RXCOMCTL.DLL", the name a prepared file has for the runtime's COMCTL32.DLL: that name */
static const char *rx_key(const char *q, const char *rini)
{
    static char keys[4096]; const char *k; int i;
    if (rexl_strnicmp(q, "RX", 2) || lstrlenA(q) > 12 || ini_has("copy", q, rini)) return q;
    if (!keys[0]) GetPrivateProfileStringA("copy", NULL, "", keys, sizeof keys, rini);
    for (k = keys; *k; k += lstrlenA(k) + 1) {
        for (i = 0; i < 6 && k[i] && k[i] != '.' && (k[i] | 32) == (q[2 + i] | 32); i++) ;
        if (i && (i == 6 || !k[i] || k[i] == '.') && q[2 + i] == '.') return k;
    }
    return q;
}
static int file_names(const char *path, int what);
/* A visual style is chosen (HKCU ... ThemeManager, as Windows XP writes it: ThemeActive, DllName = a *.MSSTYLES file the user has)
 * and the system has no UXTHEME.DLL: Wine's goes beside the programs that ask for the common controls 6, as Windows XP does it. */
static int style_on(char *msst, int cb)
{
    static int r = -1; static char f[MAX_PATH]; char t[MAX_PATH], a[8]; HKEY k; DWORD n = sizeof a, m = sizeof t, ty;
    if (r < 0) {
        r = 0; f[0] = 0;
        if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager", 0, KEY_READ, &k) == ERROR_SUCCESS) {
            if (RegQueryValueExA(k, "ThemeActive", NULL, &ty, (BYTE *)a, &n) == ERROR_SUCCESS && a[0] == '1' && RegQueryValueExA(k, "DllName", NULL, &ty, (BYTE *)t, &m) == ERROR_SUCCESS && m && ExpandEnvironmentStringsA(t, f, MAX_PATH)) r = GetFileAttributesA(f) != 0xFFFFFFFFUL;
            RegCloseKey(k);
        }
    }
    if (msst) rex_strlcpy(msst, f, (size_t)cb);
    return r;
}
/* The Explorer of Windows XP with its RESOURCES folder beside it, and no visual style ever chosen by this user: that one, as
 * the set-up of Windows XP does it.  (ThemeActive = 0 is a choice: it stays.) */
static void explorer_style(const char *exe)
{
    static const char *const w[4] = { "RESO*", "THEMES", "LUNA", "*.MSS*" }; char d[MAX_PATH], f[MAX_PATH]; HKEY k; DWORD n; int i; WIN32_FIND_DATAA fd; HANDLE h;
    if (rex_stricmp(rex_basename(exe), "EXPLORER.EXE")) return;
    rex_dirname(exe, d, MAX_PATH); if (!rex_stricmp(rex_basename(d), "_REX")) d[lstrlenA(d) - 5] = 0;
    for (i = 0; i < 4; i++) {                                 /* (found, not named: on a drive with 8.3 names it is RESOUR~1 ... LUNA~1.MSS) */
        rex_path_join(d, w[i], f, MAX_PATH); h = FindFirstFileA(f, &fd); if (h == INVALID_HANDLE_VALUE) return; FindClose(h);
        rex_strlcpy(f, d, MAX_PATH); rex_path_join(f, fd.cFileName, d, MAX_PATH);
    }
    rex_strlcpy(f, d, MAX_PATH);
    if (RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager", 0, "", 0, KEY_ALL_ACCESS, NULL, &k, &n) != ERROR_SUCCESS) return;
    if (RegQueryValueExA(k, "ThemeActive", NULL, NULL, NULL, NULL) != ERROR_SUCCESS) {
        RegSetValueExA(k, "DllName", 0, REG_SZ, (const BYTE *)f, (DWORD)lstrlenA(f) + 1); RegSetValueExA(k, "ColorName", 0, REG_SZ, (const BYTE *)"NormalColor", 12);
        RegSetValueExA(k, "SizeName", 0, REG_SZ, (const BYTE *)"NormalSize", 11); RegSetValueExA(k, "ThemeActive", 0, REG_SZ, (const BYTE *)"1", 2); ldr_trace("REXLDR: visual style of this Explorer", f, 0, 0);
    }
    RegCloseKey(k);
}
static int style_for(const char *file)
{
    char x[MAX_PATH]; DWORD n; static char last[MAX_PATH]; static int lr;
    if (!file) return 0;
    if (rexpe_is_dll(file) == 1) { n = GetEnvironmentVariableA("REX_EXE", x, MAX_PATH); if (!n || n >= MAX_PATH) return 0; } else rex_strlcpy(x, file, MAX_PATH);
    if (!rex_stricmp(last, x)) return lr;
    rex_strlcpy(last, x, MAX_PATH); lr = 0;
    explorer_style(x); if (!style_on(NULL, 0)) return 0;
    if (file_names(x, 0)) { lr = 1; ldr_trace("REXLDR: visual style for", x, 0, 0); }
    return lr;
}
static int rosrt_need(const char *file, const char *dir, const char *rdir, const char *rini, char (*set)[40])
{
    int n = 0, i; char *im, *q, f[MAX_PATH];
    if (g_rt_want[0]) { rex_strlcpy(set[n++], g_rt_want, 40); file = NULL; }
    im = file ? rexpe_import_dlls(file) : NULL;
    for (q = im; q && *q; q += lstrlenA(q) + 1) if (!system_will_do(file, q, rini)) n = rosrt_add(set, n, rx_key(q, rini), rini);
    free(im);
    if (file && rexpe_is_dll(file) == 0) n = rosrt_local(file, dir, rini, set, n, 0);
    if (style_for(file)) n = rosrt_add(set, n, "UXTHEME.DLL", rini);
    /* the CLR delay-loads COM and uses all of it (apartments, marshalling,
     * type libraries), more than REXSHIM's own OLE32 has */
    if (file && (!rex_stricmp(rex_basename(file), "MSCORWKS.DLL") || !rex_stricmp(rex_basename(file), "CLR.DLL"))) {
        im = rexpe_delay_dlls(file);
        for (q = im; q && *q; q += lstrlenA(q) + 1) n = rosrt_add(set, n, q, rini);
        free(im);
    }
    for (i = 0; i < n; i++) {                        /* (grows while it is walked) */
        rosrt_file(rdir, rini, set[i], f);
        im = rexpe_import_dlls(f);
        for (q = im; q && *q; q += lstrlenA(q) + 1) if (!system_will_do(f, q, rini)) n = rosrt_add(set, n, q, rini);
        free(im);
        /* who gets the runtime's OLE32 gets its OLEAUT32 too: the system's marshals the objects of a type library's interfaces with
         * the system's OLE32, where nobody called CoInitialize.  (Measured on NT 3.51 with Chrome's updater and the probe comsrv: a
         * call that gives an object back ended with CO_E_NOTINITIALIZED; on 95, whose OLEAUT32 cannot read the type library: 80004002.
         * Later systems: not measured, left as they are.) */
        if (!rex_stricmp(set[i], "OLE32.DLL") && ((GetVersion() & 0x80000000UL) || LOBYTE(LOWORD(GetVersion())) == 3)) n = rosrt_add(set, n, "OLEAUT32.DLL", rini);
    }
    return n;
}
/* ReactOS's imm32.dll holds calls straight into ReactOS's kernel ("mov eax,
 * number; mov edx, 7FFE0300h; call [edx]; ret n").  No Windows before XP has
 * anything at that address: the call goes wherever the bytes there point
 * (measured on NT 3.1: Office 2007's error reporter calls ImmDisableIME first
 * of all and ended at 3F3F3F3Fh).  Most of these functions ask before whether
 * there are input methods at all; in the copy put beside a program the calls
 * of the others answer 0, "not done". */
static void ros_nokernel(const char *dll)
{
    static const BYTE pat[] = { 0xBA, 0x00, 0x03, 0xFE, 0x7F, 0xFF, 0x12 };
    HANDLE h = CreateFileA(dll, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL), m; BYTE *b; DWORD n, i, hit = 0;
    if (h == INVALID_HANDLE_VALUE) { ldr_trace("ReactOS kernel calls stay", dll, GetLastError(), 0); return; }
    n = GetFileSize(h, NULL);
    m = CreateFileMappingA(h, NULL, PAGE_READWRITE, 0, 0, NULL);
    b = m ? (BYTE *)MapViewOfFile(m, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    if (b) {
        for (i = 5; i + sizeof pat < n; i++)
            if (b[i] == 0xBA && b[i - 5] == 0xB8 && !b[i - 2] && !b[i - 1] && !memcmp(b + i, pat, sizeof pat)) {
                b[i - 5] = 0x31; b[i - 4] = 0xC0;                       /* xor eax, eax */
                memset(b + i - 3, 0x90, 3 + sizeof pat); hit++;
            }
        UnmapViewOfFile(b);
    }
    if (m) CloseHandle(m);
    CloseHandle(h);
    ldr_trace("ReactOS kernel calls answer 0", dll, hit, 0);
}
/* The patched form of a runtime DLL is the same for nearly every program: it
 * depends on the REX that made it, on the system and on which of the DLLs it
 * imports lie beside it.  It is kept in ROSRT\_C under a number made of all
 * that, and the next program's copy is only copied (measured on NT 3.1: the
 * fifteen DLLs of one folder take half a minute to patch, and every folder got
 * them anew).  STAMP.TXT there says which REX the store is of. */
static DWORD fnv(DWORD h, const void *p, int n) { const BYTE *b = (const BYTE *)p; while (n-- > 0) h = (h ^ *b++) * 16777619UL; return h; }
static DWORD fnv_name(DWORD h, const char *n) { char c; for (; *n; n++) { c = *n; if (c >= 'a' && c <= 'z') c -= 32; h = fnv(h, &c, 1); } return fnv(h, "", 1); }
static DWORD fnv_file(DWORD h, const char *f)            /* its size and time; a file that is not there counts too */
{
    WIN32_FIND_DATAA d; HANDLE x = FindFirstFileA(f, &d);
    if (x == INVALID_HANDLE_VALUE) return fnv(h, "-", 1);
    FindClose(x); h = fnv(h, &d.nFileSizeLow, 4);
    return fnv(h, &d.ftLastWriteTime, 8);
}
/* cf: where the patched form of s for dir is kept, "" = nowhere */
static void store_name(const char *s, const char *instdir, const char *dir, rex_tier_t tier, char *cf)
{
    char cd[MAX_PATH], st[MAX_PATH], f[MAX_PATH], sy[MAX_PATH], a[24], b[24]; DWORD stamp, h, v, n; int i, w; char *im, *q; HANDLE x;
    cf[0] = 0; a[0] = 0;
    rex_path_join(instdir, "REXSHIM.DLL", f, MAX_PATH);
    if (GetFileAttributesA(f) == 0xFFFFFFFF) return;
    stamp = fnv_name(2166136261UL, REX_PREPNO);
    v = GetVersion(); stamp = fnv(stamp, &v, 4); v = GetUserDefaultLangID(); stamp = fnv(stamp, &v, 4); v = (DWORD)tier; stamp = fnv(stamp, &v, 4);
    h = fnv_file(fnv_name(stamp, rex_basename(s)), s);
    /* the DLLs it imports: the system's, and what patch_one will find beside it */
    set_ldirs(dir, s);
    if (!GetSystemDirectoryA(sy, MAX_PATH)) return;
    for (w = 0; w < 2; w++) {
        im = w ? rexpe_delay_dlls(s) : rexpe_import_dlls(s);
        for (q = im; q && *q; q += lstrlenA(q) + 1) {
            const char *nm = q; char o[MAX_PATH], d2[MAX_PATH];
            h = fnv_name(h, q); rex_path_join(sy, q, f, MAX_PATH); h = fnv_file(h, f);
            for (i = 0; i < g_nal; i++) if (!rex_stricmp(q, g_al[i][0])) { nm = g_al[i][1]; h = fnv_name(h, nm); break; }
            if (!local_file(nm, f)) { h = fnv(h, g_nrset && nm != q ? "r" : "n", 1); continue; }     /* ("r": its copy comes after this one) */
            rex_dirname(f, d2, MAX_PATH); rex_path_join(d2, "_REX", o, MAX_PATH); rex_path_join(o, rex_basename(f), d2, MAX_PATH);
            if (GetFileAttributesA(d2) != 0xFFFFFFFF) h = fnv_file(h, d2);                       /* the program's own, prepared: its original */
            else if (!rex_stricmp(g_ldir[1], g_rsrc) && has_rex_section(f)) h = fnv(h, "r", 1);  /* another runtime DLL */
            else { rex_dirname(f, d2, MAX_PATH); if (!rex_stricmp(d2, g_ldir[1])) h = fnv(h, "r", 1); else h = fnv_file(h, f); }
        }
        free(im);
    }
    rex_path_join(instdir, "ROSRT", cd, MAX_PATH); rex_path_join(cd, "_C", cd, MAX_PATH);
    CreateDirectoryA(cd, NULL);
    rex_path_join(cd, "STAMP.TXT", st, MAX_PATH); wsprintfA(b, "%08lX", stamp);
    x = CreateFileA(st, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (x != INVALID_HANDLE_VALUE) { n = 0; ReadFile(x, a, 8, &n, NULL); a[n] = 0; CloseHandle(x); }
    if (lstrlenA(a) != 8 || rex_stricmp(a, b)) {         /* of another REX: empty it */
        WIN32_FIND_DATAA d;
        rex_path_join(cd, "*.*", f, MAX_PATH);
        x = FindFirstFileA(f, &d);
        if (x != INVALID_HANDLE_VALUE) {
            do if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { rex_path_join(cd, d.cFileName, f, MAX_PATH); SetFileAttributesA(f, FILE_ATTRIBUTE_NORMAL); DeleteFileA(f); } while (FindNextFileA(x, &d));
            FindClose(x);
        }
        x = CreateFileA(st, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (x == INVALID_HANDLE_VALUE) return;           /* (a folder that cannot be written) */
        WriteFile(x, b, 8, &n, NULL); CloseHandle(x);
    }
    wsprintfA(b, "%08lX.DLL", h);
    rex_path_join(cd, b, cf, MAX_PATH);
}
static int g_store_move;                 /* (prep_shared: only the store is wanted) */
static void store_put(const char *d, const char *cf)     /* not when the drive is nearly full */
{
    char t[MAX_PATH], r[4]; DWORD a, b, c, e;
    r[0] = cf[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0;
    if (cf[1] != ':' || !GetDiskFreeSpaceA(r, &a, &b, &c, &e) || (double)a * b * c < 64.0 * 1048576.0) return;
    rex_strlcpy(t, cf, MAX_PATH); lstrcpyA(t + lstrlenA(t) - 3, "TMP");
    if (g_store_move && MoveFileA(d, cf)) return;
    if (!CopyFileA(d, t, FALSE) || !MoveFileA(t, cf)) DeleteFileA(t);      /* (another REXLDR may have been quicker) */
}
/* Common controls 6 before Windows XP.  A system with a COMCTL32 5.80 or 5.81 (Internet Explorer 5's, or a set-up's on NT 3.51:
 * VMware 1.0) keeps it for a program that asks for 6 in its manifest, as REXSHIM makes up for much of the difference; but on NT 3.x,
 * and for a file that makes a control only 6 has (SysLink: the set-ups of WiX 3.14, Python 3.15's), the runtime's is taken. */
static int file_names(const char *path, int what)                  /* 0: controls 6 in a manifest, 1: L"SysLink" */
{
    static const char A[] = "Microsoft.Windows.Common-Controls"; static const char S[] = "S\0y\0s\0L\0i\0n\0k"; const char *k = what ? S : A; int kn = what ? 13 : (int)sizeof A - 1, r = 0;
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL), m; const char *b, *p, *e; DWORD n; char mf[MAX_PATH + 12];
    if (h == INVALID_HANDLE_VALUE) return 0;
    n = GetFileSize(h, NULL); m = n && n < 0x8000000UL ? CreateFileMappingA(h, NULL, PAGE_READONLY, 0, 0, NULL) : NULL; b = m ? (const char *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : NULL;
    if (b) for (p = b, e = b + n - (n > 500 ? 500 : n); p < e && !r; p++) {
        if (*p != *k || memcmp(p, k, (size_t)kn)) continue;
        if (what) r = 1;
        else { const char *q; for (q = p; q < p + 400 && *q != '>' && !r; q++) if (q[0] == '"' && q[1] == '6' && q[2] == '.') r = 1; for (q = p; q > b && p - q < 400 && *q != '<' && !r; q--) if (q[0] == '"' && q[1] == '6' && q[2] == '.') r = 1; }
    }
    if (b) UnmapViewOfFile((LPVOID)b);
    if (m) CloseHandle(m);
    CloseHandle(h);
    if (!r && !what && lstrlenA(path) + 10 < (int)sizeof mf && lstrcmpiA(path + lstrlenA(path) - 9, ".manifest")) { lstrcpyA(mf, path); lstrcatA(mf, ".manifest"); if (GetFileAttributesA(mf) != 0xFFFFFFFF) r = file_names(mf, 0); }
    return r;
}
static int g_six;                        /* (of the file that is being prepared) */
static int wants6(const char *file)
{
    static char last[MAX_PATH]; static int lr; char x[MAX_PATH]; DWORD v = GetVersion(), n;
    if (!file || LOBYTE(LOWORD(v)) > 5 || (LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v)))) return 0;
    if (!rex_stricmp(last, file)) return lr;
    rex_strlcpy(last, file, MAX_PATH); lr = 0;
    if (rexpe_is_dll(file) == 1) { n = GetEnvironmentVariableA("REX_EXE", x, MAX_PATH); if (!n || n >= MAX_PATH) return 0; } else rex_strlcpy(x, file, MAX_PATH);
    lr = file_names(x, 0) && ((!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3) || file_names(file, 1));
    if (lr) ldr_trace("REXLDR: common controls 6 asked for", file, 0, 0);
    return lr;
}
/* What the system has of the n-th DLL of ROSRT.INI's list: asked once for all
 * files of a run.  1: the runtime's is to be used; *old: the system has one,
 * too old */
static int rosrt_use(int n, const char *k, const char *rini, int *old)
{
    static struct { char asked, use, old; } q[192]; char need[128]; HMODULE m; int use;
    if (g_six && !rex_stricmp(k, "COMCTL32.DLL")) { *old = GetModuleHandleA(k) != NULL || rexh_has_dll(k); return 1; }
    if (n < 192 && q[n].asked) { *old = q[n].old; return q[n].use; }
    ini_str("copy", k, "", need, sizeof need, rini);
    m = GetModuleHandleA(k);
    if (!m) m = rexh_probe_load(k, 1);
    use = !m;
    {   /* one function or several, with commas between: any of them missing calls for the runtime's */
        char *b = need, *e;
        while (!use && *b) {
            for (e = b; *e && *e != ','; e++) ;
            if (*e) *e++ = 0;
            if (*b && !GetProcAddress(m, b)) use = 1;
            b = e;
        }
    }
    if (!use && ((!rex_stricmp(k, "MSI.DLL") && old_installer()) || (!rex_stricmp(k, "RPCRT4.DLL") && old_rpc()))) use = 1;       /* (only who asks for it gets it: system_will_do) */
    if (!use && !rex_stricmp(k, "OLEAUT32.DLL") && ((GetVersion() & 0x80000000UL) || LOBYTE(LOWORD(GetVersion())) == 3)) use = 1;      /* (the same: rosrt_need, with the runtime's OLE32) */
    *old = m != NULL;
    if (!use && rexl_soft_gl(k)) { use = 1; if (rexl_nt31_gl()) *old = 0; }      /* (NT 3.1: beside the program it comes first under its own name) */
    if (m && !GetModuleHandleA(k)) FreeLibrary(m);
    if (n < 192) { q[n].asked = 1; q[n].use = (char)use; q[n].old = (char)*old; }
    return use;
}
/* is a copy of it beside the program, or the program's own? */
static int rosrt_there(const char *dir, const char *k, const char *rini)
{
    char n[3][MAX_PATH], d[MAX_PATH]; int i, j = 2;
    rex_strlcpy(n[0], k, MAX_PATH); rosrt_name(rini, k, n[1], MAX_PATH);
    n[2][0] = 'R'; n[2][1] = 'X';
    for (i = 0; k[i] && k[i] != '.' && i < 6; i++) n[2][j++] = k[i];
    lstrcpyA(n[2] + j, ".DLL");
    for (i = 0; i < 3; i++) {
        if (i == 1 && !rex_stricmp(n[0], n[1])) continue;
        rex_path_join(dir, n[i], d, MAX_PATH);
        if (GetFileAttributesA(d) != 0xFFFFFFFF || in_pdir(dir, n[i])) return 1;
    }
    return 0;
}
/* The program was prepared on another Windows (a disk two of them share).  What
 * lies beside it from there is not looked for by the system's loader where the
 * system has a DLL of the name - but was looked at when the imports were given
 * out.  Measured: Falcon32.exe after NT 3.1 on NT 3.51: "CoInitializeEx could
 * not be located in ole32.dll" - the OLE32.DLL beside it has it, NT 3.51's own
 * has not. */
static int g_othersys;
/* PROGRAM.EXE.local beside a program (PROGRAM.LOC where names are 8.3): since Windows 98 SE and 2000 that file, empty, says that
 * the DLLs of the program's folder come before the system's.  Windows NT 3.x takes its own SHELL32 or COMDLG32 whatever lies
 * there, and one the process has is found by its name first; so the program gets its DLL under RX + six letters, as the runtime's
 * (above), and what it imports or loads by the old name goes there. */
static int own_first(const char *dir)
{
    static const char *const p[2] = { "*.loc", "*.local" }; char f[MAX_PATH]; WIN32_FIND_DATAA fd; HANDLE h; int i;
    for (i = 0; i < 2; i++) { rex_path_join(dir, p[i], f, MAX_PATH); h = FindFirstFileA(f, &fd); if (h != INVALID_HANDLE_VALUE) { FindClose(h); return 1; } }
    return 0;
}
static int own_names(const char *dir, const char *keys, char nm[16][16], char al[16][16])
{
    char f[MAX_PATH], sd[MAX_PATH]; WIN32_FIND_DATAA fd; HANDLE h; const char *k; int n = 0, i;
    if (!own_first(dir) || !GetSystemDirectoryA(sd, MAX_PATH)) return 0;
    rex_path_join(dir, "*.dll", f, MAX_PATH); h = FindFirstFileA(f, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        const char *b = fd.cAlternateFileName[0] && lstrlenA(fd.cFileName) > 12 ? fd.cAlternateFileName : fd.cFileName;
        if (n >= 16 || g_nal >= 40 || lstrlenA(b) > 12 || !rexl_strnicmp(b, "RX", 2) || !rexl_strnicmp(b, "REX", 3)) continue;
        for (k = keys; *k; k += lstrlenA(k) + 1) if (!rex_stricmp(k, b)) break;
        rex_path_join(sd, b, f, MAX_PATH);
        if (*k || GetFileAttributesA(f) == 0xFFFFFFFFUL) continue;           /* the runtime has it, or the system has none: nothing in the way */
        rex_strlcpy(nm[n], b, 16); lstrcpyA(al[n], "RX");
        for (i = 0; b[i] && b[i] != '.' && i < 6; i++) { al[n][2 + i] = b[i]; al[n][3 + i] = 0; }
        lstrcatA(al[n], ".DLL");
        rex_strlcpy(g_al[g_nal][0], nm[n], 40); rex_strlcpy(g_al[g_nal][1], al[n], 40); g_nal++; n++;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return n;
}
static void deploy_rosrt(const char *instdir, const char *dir, rex_tier_t tier, int is9x, const char *file)
{
    char err[200];
    static char done[32][MAX_PATH]; static int ndone;
    if (!file && once(done, 32, &ndone, dir)) return;        /* (only renewed: that was done) */
    g_six = wants6(file);
    {
        static char keys[4096]; char rdir[MAX_PATH], rini[MAX_PATH], *k, set[32][40], as[160][16]; static char onm[16][16], oal[16][16]; int nset = -1, nown; long nk, ik;
        /* for a DLL only what it imports: the program's own folder has the rest
         * (measured: every folder of .NET's assembly cache with native code
         * in it got the whole set, 12 MB) */
        int dllonly = file && rexpe_is_dll(file) == 1;
        rex_path_join(instdir, "ROSRT", rdir, MAX_PATH);
        rex_path_join(rdir, "ROSRT.INI", rini, MAX_PATH);
        /* never into ROSRT\ itself: the originals there stay as shipped (measured:
         * MSIEXEC prepared in that folder patched them, and the next program got
         * an OLE32 that wanted RXRPCRT4.DLL, which nobody had copied) */
        if (rex_stricmp(dir, rdir) && (keys[0] || (GetFileAttributesA(rini) != 0xFFFFFFFF && GetPrivateProfileStringA("copy", NULL, "", keys, sizeof keys, rini)))) {
            nset = file ? rosrt_need(file, dir, rdir, rini, set) : 0;   /* no file: demand ones only renewed */
            rex_strlcpy(g_rsrc, rdir, MAX_PATH);
            for (g_nrset = 0, ik = 0, k = keys; *k; k += lstrlenA(k) + 1, ik++) {      /* what will be beside the program when this is done */
                char d[MAX_PATH]; int old;
                if (g_nrset >= 96) break;
                rex_path_join(dir, k, d, MAX_PATH);
                /* (not one the system has in a version that will do: WINCODEC.DLL imports
                 * OLE32's HICON_UserSize, ROSRT\OLE32.DLL has it, but on NT 4.0 the
                 * system's OLE32 is the one that is loaded, and that has none - the
                 * library did not load, and GDI+ read no PNG picture) */
                if (GetFileAttributesA(d) == 0xFFFFFFFF && ((!rosrt_in(set, nset, k) && (ini_has("demand", k, rini) || g_rt_want[0] || dllonly)) || !rosrt_use((int)ik, k, rini, &old))) continue;
                rex_strlcpy(g_rset[g_nrset++], k, 40);
            }
            g_nal = 0;                                                     /* (the last file's: decided anew for this one) */
            nown = own_names(dir, keys, onm, oal);
            for (nk = 0, k = keys; *k; k += lstrlenA(k) + 1) nk++;
            /* first the names of all of them, then the copies: each copy is patched
             * with the names of the others, also of those that come after it (measured
             * on NT 3.1: AVIFIL32.DLL kept its import of MSVFW32.DLL, the system's old
             * one, because that one's copy RXMSVFW3.DLL was only made after it) */
            for (ik = 0, k = keys; g_othersys && file && !under_dir(dir, instdir) && *k && ik < 160; k += lstrlenA(k) + 1, ik++) {      /* (this system has one of the name: a copy of ours would be RX...) */
                char s[MAX_PATH], d[MAX_PATH]; int old;
                rosrt_name(rini, k, s, MAX_PATH); rex_path_join(dir, s, d, MAX_PATH);
                if (GetFileAttributesA(d) == 0xFFFFFFFF || !has_rex_section(d) || own_dll(dir, s, d) || (rosrt_use((int)ik, k, rini, &old) && !old)) continue;
                SetFileAttributesA(d, FILE_ATTRIBUTE_NORMAL); if (DeleteFileA(d)) ldr_trace("REXLDR: runtime DLL of the other system, this one has its own", d, 0, 0);
            }
            for (ik = 0, k = keys; *k && ik < 160; k += lstrlenA(k) + 1, ik++) {
                char s[MAX_PATH], d[MAX_PATH], *dn = as[ik]; int old, nal = g_nal;
                as[ik][0] = 0;
                /* (not wanted, not there: the system is not asked for it - that means loading it, sixty DLLs at each start) */
                if (nset >= 0 && !rosrt_in(set, nset, k) && (g_rt_want[0] || dllonly || ini_has("demand", k, rini)) && !rosrt_there(dir, k, rini)) continue;
                if (!rosrt_use((int)ik, k, rini, &old)) continue;
                rex_strlcpy(dn, k, 16);
                if (old && lstrlenA(k) < 16) {
                    /* the system has an older DLL of that name, which (a known DLL, or one
                     * already loaded) would be taken instead of a copy under the same
                     * name: the copy is RX + six characters (REXSETUP's alias scheme),
                     * and the files patched here import it under that name */
                    int n = 0;
                    dn[0] = 'R'; dn[1] = 'X';
                    while (k[n] && k[n] != '.' && n < 6) { dn[2 + n] = k[n]; n++; }
                    lstrcpyA(dn + 2 + n, ".DLL");
                    if (g_nal < 40) {
                        rex_strlcpy(g_al[g_nal][0], k, 40); rex_strlcpy(g_al[g_nal][1], dn, 40); g_nal++;
                    }
                }
                rosrt_name(rini, k, s, MAX_PATH);
                if (rex_stricmp(s, k)) {                              /* (windowscodecs.dll is WINCODEC.DLL) */
                    rex_strlcpy(dn, s, 16);
                    if (g_nal < 40) { rex_strlcpy(g_al[g_nal][0], k, 40); rex_strlcpy(g_al[g_nal][1], dn, 40); g_nal++; }
                }
                rex_path_join(dir, dn, d, MAX_PATH);
                if (GetFileAttributesA(d) == 0xFFFFFFFF && in_pdir(dir, dn)) { dn[0] = 0; continue; }      /* in the program's folder: that one is loaded (its alias stands) */
                /* one of the large ones copied on demand ([demand] of ROSRT.INI: the
                 * Windows Installer and COM DLLs) not needed by this file and not
                 * there: not copied, and no import goes to its alias.  The others
                 * go beside every program - programs load comctl32, riched20,
                 * gdiplus by name at run time as well */
                if (nset >= 0 && !rosrt_in(set, nset, k) && GetFileAttributesA(d) == 0xFFFFFFFF) {
                    if (g_rt_want[0] || dllonly || ini_has("demand", k, rini)) { g_nal = nal; dn[0] = 0; }
                }
            }
            for (ik = 0, k = keys; *k && ik < 160; k += lstrlenA(k) + 1, ik++) {
                char s[MAX_PATH], d[MAX_PATH]; int own;
                if (!as[ik][0]) continue;
                rosrt_file(rdir, rini, k, s); own = 0;
                if (rex_stricmp(as[ik], k) && own_first(dir)) {              /* PROGRAM.LOC: the folder's own (Windows 2000's COMCTL32 beside its Explorer) */
                    char p[MAX_PATH], q[MAX_PATH]; rex_path_join(dir, k, p, MAX_PATH); wsprintfA(q, "%s\\_REX\\%s", dir, k);
                    if (GetFileAttributesA(q) != 0xFFFFFFFFUL && !has_rex_section(q)) { rex_strlcpy(s, q, MAX_PATH); own = 1; } else if (GetFileAttributesA(p) != 0xFFFFFFFFUL && !has_rex_section(p)) { rex_strlcpy(s, p, MAX_PATH); own = 1; }
                }
                rex_path_join(dir, as[ik], d, MAX_PATH);
                if (GetFileAttributesA(d) != 0xFFFFFFFF) {
                    /* the program's own - or a copy patched by an older REX (it has REX's
                     * section and is older than this REXSHIM): patched again, so that
                     * functions REXSHIM has taken over since reach it too (NT 3.1's
                     * SetRectEmpty(NULL) from the ReactOS common controls) */
                    if (!has_rex_section(d) || own_dll(dir, as[ik], d) || (!older_than_shim(d, instdir) && (!younger(s, d) || kept_old(d, instdir)))) continue;      /* (or the runtime's own is a later one) */
                    SetFileAttributesA(d, FILE_ATTRIBUTE_NORMAL);
                    ldr_trace("REXLDR patches again (older REX)", d, 0, 0);
                    {
                        char bd[MAX_PATH];
                        rex_path_join(dir, "_REX", bd, MAX_PATH);
                        free_busy(d, bd);
                    }
                }
                {
                    char cf[MAX_PATH];
                    rexg_file(shown_name(d)); rexg_pos(ik, nk);
                    if (own) cf[0] = 0; else store_name(s, instdir, dir, tier, cf);
                    if (cf[0] && CopyFileA(cf, d, FALSE)) ldr_trace("REXLDR: runtime DLL, patched before", d, 0, 0);
                    else {
                        int ok = patch_one(s, d, NULL, instdir, dir, 1, 1, is9x, tier, err, sizeof err) == REXPE_OK;
                        if (!ok) CopyFileA(s, d, FALSE);
                        if (!rex_stricmp(k, "IMM32.DLL")) ros_nokernel(d);
                        if (ok && cf[0]) store_put(d, cf);
                    }
                }
                {   /* stamped now: the copy is as new as the REX that patched it (see above) */
                    HANDLE t = CreateFileA(d, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
                    if (t != INVALID_HANDLE_VALUE) {
                        SYSTEMTIME st; FILETIME ft;
                        GetSystemTime(&st); SystemTimeToFileTime(&st, &ft);
                        SetFileTime(t, NULL, NULL, &ft);
                        FlushFileBuffers(t);
                        CloseHandle(t);
                    }
                    to_disk(d);                            /* (that flush is of a handle nothing was written with.  Measured on NT 3.1 with FATWIN: Total
                                                            * Commander, just prepared, "failed to initialize properly (0xc0000005)"; at the next start right) */
                }
            }
            for (ik = 0; ik < nown; ik++) {                                /* the program's own under their other names */
                char s[MAX_PATH], d[MAX_PATH], bd[MAX_PATH];
                rex_path_join(dir, "_REX", bd, MAX_PATH); rex_path_join(bd, onm[ik], s, MAX_PATH);         /* (its original, where it was prepared) */
                if (GetFileAttributesA(s) == 0xFFFFFFFFUL) rex_path_join(dir, onm[ik], s, MAX_PATH);
                rex_path_join(dir, oal[ik], d, MAX_PATH);
                if (GetFileAttributesA(d) != 0xFFFFFFFFUL && (link_time(s) == link_time(d) || kept_old(d, instdir)) && !older_than_shim(d, instdir)) continue;
                SetFileAttributesA(d, FILE_ATTRIBUTE_NORMAL); free_busy(d, bd); rexg_file(shown_name(d));
                if (patch_one(s, d, NULL, instdir, dir, 1, 1, is9x, tier, err, sizeof err) != REXPE_OK) CopyFileA(s, d, FALSE);
                ldr_trace("REXLDR: the program's DLL before the system's", d, 0, 0);
                {
                    HANDLE t = CreateFileA(d, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL); SYSTEMTIME st; FILETIME ft;
                    if (t != INVALID_HANDLE_VALUE) { GetSystemTime(&st); SystemTimeToFileTime(&st, &ft); SetFileTime(t, NULL, NULL, &ft); CloseHandle(t); }
                    to_disk(d);
                }
            }
            g_nrset = 0;
            rexg_pos(0, 0);
        }
    }
}

/*
 * REXLDR /PREP <file> - prepare one program or DLL in place, for REXCORE.
 *
 * A program running under REX that starts another program (an installer
 * that unpacks and runs its real setup, a setup that starts the installed
 * application) or loads a DLL at run time (installer plug-ins) would hand
 * the system a file that imports what the system lacks.  REXCORE runs
 * "REXLDR /PREP file" first, when REX_LDR is set: the original is kept
 * unchanged as <folder>\_REX\<name>, the file itself is replaced by the
 * patched copy, and the REX runtime (REXSHIM, REXCORE, REXUNI on 9x, and
 * the ReactOS runtime DLLs of REXLDR's ROSRT\ folder the system lacks, each
 * patched too) is put beside it.  A program gets a profile <name>.RXP
 * (ForceCore, AutoRedirect) unless it has one.  Files in the Windows folder
 * are never touched.
 *
 * Exit code: 0 prepared now, 1 nothing to do (already prepared, or nothing
 * the host lacks), 2 error, 3 refused (system file), 4 the file is open
 * elsewhere, its prepared copy is <folder>\_REX\INUSE\<name>, 5 the folder
 * cannot be written: a copy is prepared (rexcd.h).
 */
/* Where a program keeps its data when the Windows drive keeps only 8.3 names
 * (Windows NT 3.1 on FAT): today's programs name their files freely (a
 * Firefox profile is "xxxxxxxx.default-release" - measured: no profile could
 * be made, Firefox showed its empty profile manager).  Their per-user folders
 * (REXSHIM's REXDATA tree) and temporary files then go to a drive that keeps
 * long names: the program's own, else the first fixed one that does.
 * Result: the profile's Env= text, or empty (as REXSETUP writes it for a
 * LongNames=1 package). */
static DWORD vol_maxname(const char *path)
{
    char root[4]; DWORD maxc = 0, fl = 0;
    if (!path[0] || path[1] != ':') return 0;
    root[0] = path[0]; root[1] = ':'; root[2] = '\\'; root[3] = 0;
    if (!GetVolumeInformationA(root, NULL, 0, NULL, &maxc, &fl, NULL, 0)) return 0;
    return maxc;
}
/* a drive that does not keep its files: a RAM disk (ImDisk, Ramdisk drivers) */
static int volatile_drive(char d)
{
    typedef DWORD (WINAPI *P)(LPCSTR, LPSTR, DWORD);
    P q = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "QueryDosDeviceA");
    char n[3], t[512]; int i;
    if (!q) return 0;
    n[0] = d; n[1] = ':'; n[2] = 0;
    if (!q(n, t, sizeof t)) return 0;
    for (i = 0; t[i]; i++) if (t[i] >= 'a' && t[i] <= 'z') t[i] = (char)(t[i] - 32);
    return strstr(t, "IMDISK") || strstr(t, "RAMDISK") || strstr(t, "\\DEVICE\\RAM");
}
static void data_env(const char *progdir, char *out, int cb)
{
    char win[MAX_PATH], dd[MAX_PATH], tmp[MAX_PATH], r[4]; char drv = 0;
    out[0] = 0;
    if (!GetWindowsDirectoryA(win, MAX_PATH) || vol_maxname(win) >= 255 || vol_maxname(win) == 0) return;
    if (progdir && vol_maxname(progdir) >= 255 && !volatile_drive(progdir[0])) drv = progdir[0];
    else {
        r[1] = ':'; r[2] = '\\'; r[3] = 0;
        for (r[0] = 'C'; r[0] <= 'Z' && !drv; r[0]++)
            if (GetDriveTypeA(r) == DRIVE_FIXED && vol_maxname(r) >= 255 && !volatile_drive(r[0])) drv = r[0];
    }
    if (!drv) return;
    wsprintfA(dd, "%c:\\REXDATA", drv);
    CreateDirectoryA(dd, NULL);
    wsprintfA(tmp, "%s\\TEMP", dd);
    CreateDirectoryA(tmp, NULL);
    if (3 * lstrlenA(tmp) + 32 < cb) wsprintfA(out, "REX_DATADIR=%s;TEMP=%s;TMP=%s", dd, tmp, tmp);
}

/* A disk tool must not have its data on a volume it may have to lock, and the only drive with long names is often just the one it is to
 * work on (AOMEI's NTFS to FAT32 converter, NT 3.1 on FAT with one NTFS volume: "failed to lock the volume", its own cookies were open
 * there).  Such a program asks for the administrator in its manifest and names raw disks. */
static int disk_tool(const char *exe)
{
    static const char A[] = "requireAdministrator", P[] = "PhysicalDrive"; BYTE *b; DWORD got, keep = 0, i, n; int adm = 0, raw = 0; HANDLE h;
    h = CreateFileA(exe, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, 65536 + 64);
    while (b && !(adm && raw) && ReadFile(h, b + keep, 65536, &got, NULL) && got) {
        n = keep + got;
        for (i = 0; i + 32 <= n; i++) {
            if (b[i] == 'r' && !adm) adm = !memcmp(b + i, A, sizeof A - 1);
            else if (b[i] == 'P' && !raw) { DWORD k; for (k = 0; k < sizeof P - 1 && b[i + 2 * k] == (BYTE)P[k] && !b[i + 2 * k + 1]; k++) ; raw = k == sizeof P - 1 || !memcmp(b + i, P, sizeof P - 1); }
        }
        keep = n < 32 ? n : 32; memmove(b, b + n - keep, keep);
    }
    if (b) HeapFree(GetProcessHeap(), 0, b);
    CloseHandle(h);
    return adm && raw;
}

/* ---- known programs ---------------------------------------------------------
 * A REXSETUP package says what its program needs besides the patch: the
 * compatibility mode, environment variables (a browser's sandbox switches),
 * functions to switch off on the oldest systems, settings files that go
 * beside it (REXPKG.INI and the package folder's own files).  A program that
 * arrives through its own installer needs the same.  RetroExtender's folder
 * therefore holds those package descriptions as APPS\<id>\ (REXPKG.INI and
 * the settings files, without the program), and REXLDR applies the one whose
 * program it is (known_for: by AppExe, Product=, or a helper of the same
 * product beside the AppExe; for a DLL the AppExe in its folder counts):
 *   - the new profile gets its CompatMode, ChildArgs and Env (+ Env.<tier>);
 *   - Neuter= / NeuterMaxTier= are applied to the DLL named there;
 *   - PebFix=1 is honoured on Windows 9x;
 *   - the settings files are copied into the program's folder where it has
 *     none of that name (OnlyOn.<tier>= files on that tier only; FILES.INI).
 * Several descriptions of one program name (Firefox 52, Firefox 115): the
 * newest one that is not newer than the program's own version number.
 * A description with Match=<file>[:<text>] goes by that file instead. */
static const struct { rex_tier_t t; const char *name; } TIERS[] = {
    { REX_TIER_NT31, "NT31" }, { REX_TIER_NT35, "NT35" }, { REX_TIER_WIN9X, "WIN9X" }, { REX_TIER_NT4, "NT4" },
    { REX_TIER_NT5, "NT5" }, { REX_TIER_NT51, "NT51" }, { REX_TIER_NT52_X64, "NT52X64" } };
static const char *tier_key(rex_tier_t t)
{
    int i;
    for (i = 0; i < (int)(sizeof TIERS / sizeof TIERS[0]); i++) if (TIERS[i].t == t) return TIERS[i].name;
    return "";
}
static rex_tier_t tier_named(const char *n)
{
    int i;
    for (i = 0; i < (int)(sizeof TIERS / sizeof TIERS[0]); i++) if (!rex_stricmp(n, TIERS[i].name)) return TIERS[i].t;
    return REX_TIER_UNKNOWN;
}
/* first number of a file's version resource, 0 when it has none */
static int file_major(const char *path)
{
    typedef DWORD (WINAPI *P_SZ)(LPCSTR, LPDWORD);
    typedef BOOL (WINAPI *P_GET)(LPCSTR, DWORD, DWORD, LPVOID);
    typedef BOOL (WINAPI *P_QRY)(LPCVOID, LPCSTR, LPVOID *, PUINT);
    HMODULE v = LoadLibraryA("VERSION.DLL"); P_SZ sz; P_GET get; P_QRY qry;
    DWORD h = 0, n; void *buf; int major = 0; UINT fl = 0; DWORD *ffi = NULL;
    if (!v) return 0;
    sz = (P_SZ)GetProcAddress(v, "GetFileVersionInfoSizeA");
    get = (P_GET)GetProcAddress(v, "GetFileVersionInfoA");
    qry = (P_QRY)GetProcAddress(v, "VerQueryValueA");
    if (sz && get && qry && (n = sz(path, &h)) != 0 && (buf = malloc(n)) != NULL) {
        if (get(path, 0, n, buf) && qry(buf, "\\", (LPVOID *)&ffi, &fl) && ffi && fl >= 12 && ffi[0] == 0xFEEF04BDUL)
            major = (int)(ffi[2] >> 16);                  /* dwFileVersionMS */
        free(buf);
    }
    FreeLibrary(v);
    return major;
}
/* Match=<file>[:<text>] of a description: the file is in folder dir and, with
 * a text, has it (in the ANSI character set or in UTF-16) in its first 64 KB.
 * For programs whose AppExe name says too little: every setup is SETUP.EXE. */
static int match_file(const char *dir, const char *m)
{
    char f[MAX_PATH], full[MAX_PATH]; const char *t; unsigned char *b; HANDLE h; DWORD got = 0; int i, k, n, r = 0;
    rex_strlcpy(f, m, MAX_PATH);
    t = strchr(m, ':');
    if (t && t - m < MAX_PATH) f[t++ - m] = 0;
    rex_path_join(dir, f, full, MAX_PATH);
    if (GetFileAttributesA(full) == 0xFFFFFFFF) {
        char sh[16];                                  /* ParameterInfo.xml on NT 3.1's FAT */
        if (!lfn83(dir, f, sh)) return 0;
        rex_path_join(dir, sh, full, MAX_PATH);
    }
    if (!t || !*t) return 1;
    h = CreateFileA(full, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    b = (unsigned char *)malloc(65536);
    if (b && ReadFile(h, b, 65536, &got, NULL)) {
        n = lstrlenA(t);
        for (i = 0; i + n <= (int)got && !r; i++) {
            for (k = 0; k < n && b[i + k] == (unsigned char)t[k]; k++) ;
            if (k == n) { r = 1; break; }
            if (i + 2 * n > (int)got) continue;
            for (k = 0; k < n && b[i + 2 * k] == (unsigned char)t[k] && !b[i + 2 * k + 1]; k++) ;
            if (k == n) r = 1;
        }
    }
    free(b); CloseHandle(h);
    return r;
}
/* a text of a file's version resource ("ProductName"), "" when it has none.
 * The *W functions on Windows NT: NT 3.1's convert nothing. */
static void file_vertext(const char *path, const char *name, char *out, int cb)
{
    typedef DWORD (WINAPI *P_SZ)(LPCSTR, LPDWORD);    typedef DWORD (WINAPI *P_SZW)(LPCWSTR, LPDWORD);
    typedef BOOL (WINAPI *P_GET)(LPCSTR, DWORD, DWORD, LPVOID); typedef BOOL (WINAPI *P_GETW)(LPCWSTR, DWORD, DWORD, LPVOID);
    typedef BOOL (WINAPI *P_QRY)(LPCVOID, LPSTR, LPVOID *, PUINT); typedef BOOL (WINAPI *P_QRYW)(LPCVOID, LPWSTR, LPVOID *, PUINT);
    static const char *const LANGS[] = { "040904B0", "040904E4", "000004B0", "000004E4", "04090000" };
    HMODULE v = LoadLibraryA("VERSION.DLL"); int nt = !(GetVersion() & 0x80000000UL), i, n;
    DWORD h = 0, size = 0, *tr = NULL; UINT fl = 0; void *buf = NULL, *val = NULL; char q[80], lang[12]; WCHAR wq[80], wp[MAX_PATH];
    out[0] = 0;
    if (!v) return;
    if (nt) {
        P_SZW sz = (P_SZW)GetProcAddress(v, "GetFileVersionInfoSizeW"); P_GETW get = (P_GETW)GetProcAddress(v, "GetFileVersionInfoW");
        MultiByteToWideChar(CP_ACP, 0, path, -1, wp, MAX_PATH);
        if (sz && get && (size = sz(wp, &h)) != 0 && (buf = calloc(1, size + 64)) != NULL && !get(wp, 0, size, buf)) { free(buf); buf = NULL; }
    } else {
        P_SZ sz = (P_SZ)GetProcAddress(v, "GetFileVersionInfoSizeA"); P_GET get = (P_GET)GetProcAddress(v, "GetFileVersionInfoA");
        if (sz && get && (size = sz(path, &h)) != 0 && (buf = calloc(1, size + 64)) != NULL && !get(path, 0, size, buf)) { free(buf); buf = NULL; }
    }
    for (i = -1; buf && !out[0] && i < (int)(sizeof LANGS / sizeof LANGS[0]); i++) {
        P_QRY qa = (P_QRY)GetProcAddress(v, "VerQueryValueA"); P_QRYW qw = (P_QRYW)GetProcAddress(v, "VerQueryValueW");
        if (i < 0) {                                          /* the language the resource names first */
            lstrcpyA(q, "\\VarFileInfo\\Translation");
            MultiByteToWideChar(CP_ACP, 0, q, -1, wq, 80);
            if (!(nt ? qw && qw(buf, wq, (LPVOID *)&tr, &fl) : qa && qa(buf, q, (LPVOID *)&tr, &fl)) || !tr || fl < 4) continue;
            wsprintfA(lang, "%04X%04X", (unsigned)LOWORD(*tr), (unsigned)HIWORD(*tr));
        } else lstrcpyA(lang, LANGS[i]);
        wsprintfA(q, "\\StringFileInfo\\%s\\%s", lang, name);
        MultiByteToWideChar(CP_ACP, 0, q, -1, wq, 80);
        val = NULL; fl = 0;
        if (nt) { if (qw && qw(buf, wq, &val, &fl) && val && fl) { n = WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)val, -1, out, cb, NULL, NULL); if (n <= 0) out[0] = 0; } }
        else if (qa && qa(buf, q, &val, &fl) && val && fl) rex_strlcpy(out, (const char *)val, (size_t)cb);
    }
    free(buf);
    FreeLibrary(v);
    for (n = lstrlenA(out); n > 0 && out[n - 1] == ' '; n--) out[n - 1] = 0;        /* (Inno Setup pads with blanks) */
}
/* Is exe the program a description is for?  Its AppExe by name; its product
 * (Product=, the version resource's ProductName) for programs whose file
 * name changes with every release ("rufus-4.16_x86.exe"); or a helper of the
 * same product or company beside the AppExe (plugin-container.exe beside
 * firefox.exe).  A folder alone says nothing: in a folder of downloads every
 * program was given the settings of the one RetroExtender knew (measured:
 * Rufus with BOOTICE's Windows XP mode, "This version of Windows is no
 * longer supported"). */
static int known_for(const char *ini, const char *appexe, const char *exe)
{
    char want[80], prod[80], a[80], b[80]; static const char *const F[] = { "ProductName", "CompanyName" }; int i;
    if (!rex_stricmp(rex_basename(appexe), rex_basename(exe))) return 1;
    ini_str("Package", "Product", "", want, sizeof want, ini);
    if (want[0]) {
        file_vertext(exe, "ProductName", prod, sizeof prod);
        if (!rex_stricmp(prod, want)) return 1;
    }
    if (GetFileAttributesA(appexe) == 0xFFFFFFFF) return 0;
    for (i = 0; i < 2; i++) {
        file_vertext(exe, F[i], a, sizeof a);
        if (!a[0]) continue;
        file_vertext(appexe, F[i], b, sizeof b);
        if (!rex_stricmp(a, b)) return 1;
    }
    return 0;
}
/* an Electron program, whatever its name: its EXE is Node.js (it exports
 * napi_module_register, older ones node_module_register) and Chromium (it
 * imports FFMPEG.DLL).  Those without a description of their own take the
 * general one, APPS\EAPP. */
static int electron_app(const char *exe)
{
    char *im, *ex = NULL, *q; const char *fw; int r = 0;
    im = rexpe_import_dlls(exe);
    for (q = im; q && *q; q += lstrlenA(q) + 1) if (!rex_stricmp(q, "FFMPEG.DLL")) r = 1;
    free(im);
    if (!r) return 0;
    ex = rexpe_export_names(exe);
    r = ex && (rexpe_export_find(ex, "napi_module_register", &fw) || rexpe_export_find(ex, "node_module_register", &fw));
    free(ex);
    return r;
}
/* a browser of the Chromium family, whatever its name: its EXE imports the
 * family's start-up DLL (chrome_elf.dll, msedge_elf.dll) - or a program with
 * Chromium built in, which imports libcef.dll (Steam's steamwebhelper: its
 * sandbox could not start one helper on XP, "GPU process launch failed:
 * error_code=53").  APPS\CHROMIUM */
static int chromium_app(const char *exe)
{
    char *im = rexpe_import_dlls(exe), *q; int r = 0, n;
    for (q = im; q && *q; q += lstrlenA(q) + 1) if (((n = lstrlenA(q)) > 8 && !rex_stricmp(q + n - 8, "_ELF.DLL")) || !rex_stricmp(q, "LIBCEF.DLL")) r = 1;
    free(im);
    return r;
}
/* the description (APPS\<id>) of the known program in folder dir, or 0.
 * exe: the program asked about (NULL: a DLL of that folder) */
static int known_app(const char *instdir, const char *dir, const char *exe, char *out)
{
    char pat[MAX_PATH], apps[MAX_PATH]; WIN32_FIND_DATAA fd; HANDLE h; int best = -1, bestok = 0;
    out[0] = 0;
    rex_path_join(instdir, "APPS", apps, MAX_PATH);
    rex_path_join(apps, "*.*", pat, MAX_PATH);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        char d[MAX_PATH], ini[MAX_PATH], app[MAX_PATH], full[MAX_PATH], ver[32]; int pm, em, ok;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.') continue;
        rex_path_join(apps, fd.cFileName, d, MAX_PATH);
        rex_path_join(d, "REXPKG.INI", ini, MAX_PATH);
        if (ini_str("Package", "Match", "", app, sizeof app, ini) && app[0]) {
            if (match_file(dir, app)) {                      /* it says exactly what it is; ExactMajor=1: and the program is of that main version (Version=) */
                char x[8]; ini_str("Package", "ExactMajor", "", x, sizeof x, ini); ini_str("Package", "Version", "0", ver, sizeof ver, ini);
                if (x[0] == '1' && exe && file_major(exe) != atoi(ver)) continue;
                rex_strlcpy(out, d, MAX_PATH); FindClose(h); return 1;
            }
            continue;
        }
        if (!ini_str("Package", "AppExe", "", app, sizeof app, ini) || !app[0]) continue;
        rex_path_join(dir, rex_basename(app), full, MAX_PATH);
        if (exe ? !known_for(ini, full, exe) : GetFileAttributesA(full) == 0xFFFFFFFF) continue;
        ini_str("Package", "Version", "0", ver, sizeof ver, ini);
        pm = atoi(ver); em = file_major(GetFileAttributesA(full) != 0xFFFFFFFF ? full : exe);
        ok = em <= 0 || pm <= em;                           /* not newer than the program */
        if (best < 0 || (ok && !bestok) || (ok == bestok && (ok ? pm > best : pm < best))) {
            best = pm; bestok = ok; rex_strlcpy(out, d, MAX_PATH);
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    if (!out[0] && exe) {
        rex_path_join(apps, "EAPP", pat, MAX_PATH);
        if (GetFileAttributesA(pat) != 0xFFFFFFFF && electron_app(exe)) rex_strlcpy(out, pat, MAX_PATH);
        rex_path_join(apps, "CHROMIUM", pat, MAX_PATH);
        if (!out[0] && GetFileAttributesA(pat) != 0xFFFFFFFF && chromium_app(exe)) rex_strlcpy(out, pat, MAX_PATH);
    }
    return out[0] != 0;
}
static void known_get(const char *app, const char *key, char *val, int cb)
{
    char ini[MAX_PATH];
    val[0] = 0;
    if (!app || !app[0]) return;
    rex_path_join(app, "REXPKG.INI", ini, MAX_PATH);
    ini_str(REX_PROFILE_SECTION, key, "", val, (DWORD)cb, ini);
}
/* is rel (a path inside the description) for another kind of Windows only? */
static int known_other_tier(const char *app, const char *rel, rex_tier_t tier)
{
    int i; char key[32], list[1024], *p;
    for (i = 0; i < (int)(sizeof TIERS / sizeof TIERS[0]); i++) {
        if (TIERS[i].t == tier) continue;
        wsprintfA(key, "OnlyOn.%s", TIERS[i].name);
        known_get(app, key, list, sizeof list);
        for (p = list; *p; ) {
            char one[MAX_PATH]; int L = 0;
            while (*p == ' ' || *p == ',') p++;
            while (*p && *p != ' ' && *p != ',' && L < MAX_PATH - 1) one[L++] = *p++;
            one[L] = 0;
            if (L && !rex_stricmp(one, rel)) return 1;
        }
    }
    return 0;
}
/* What the program takes for granted because its own system has it, and this one does not: MSCOREE.DLL and what is
 * registered for it, for the set-ups of .NET 4.5 - 4.8, which are made for a Windows 7 and leave both to it.
 * REXPKG.INI:
 *   [RetroExtender]  SystemDll=MSCOREE.DLL=RXMSCOR.DLL      the name in the system folder = the file in <REX>\ROSRT
 *   [SystemReg]      1=Software\Key|Name|Text               below HKEY_LOCAL_MACHINE; %WIN% and %SYS% are folders
 * Only what is missing; nothing of the system's is replaced.  REXUNINS takes it away again (REXLDR /UNREGCOM). */
static void system_reg(const char *ip, const char *sd)
{
    char n[8], v[400], wd[MAX_PATH], t[600], *name, *text, *q; int i; HKEY k, r; DWORD disp, ty, cb;
    if (!GetWindowsDirectoryA(wd, MAX_PATH)) return;
    for (i = 1; i < 200; i++) {
        wsprintfA(n, "%d", i);
        if (!ini_str("SystemReg", n, "", v, sizeof v, ip)) break;
        if ((name = strchr(v, '|')) == NULL || (text = strchr(name + 1, '|')) == NULL) continue;
        *name++ = 0; *text++ = 0;
        for (q = t; *text && q < t + 300; ) {
            if (!strncmp(text, "%WIN%", 5)) { lstrcpyA(q, wd); q += lstrlenA(q); text += 5; }
            else if (!strncmp(text, "%SYS%", 5)) { lstrcpyA(q, sd); q += lstrlenA(q); text += 5; }
            else *q++ = *text++;
        }
        *q = 0;
        if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, v, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &k, &disp) != ERROR_SUCCESS) { ldr_trace("REXLDR: could not be registered for the system", v, 0, GetLastError()); continue; }
        cb = 0;
        if (RegQueryValueExA(k, name, NULL, &ty, NULL, &cb) != ERROR_SUCCESS || cb < 2) {
            RegSetValueExA(k, name, 0, REG_SZ, (BYTE *)t, (DWORD)lstrlenA(t) + 1);
            if (RegCreateKeyA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\SystemReg", &r) == ERROR_SUCCESS) { wsprintfA(t, "%s|%s", v, name); RegSetValueExA(r, t, 0, REG_SZ, (const BYTE *)(disp == REG_CREATED_NEW_KEY ? "key" : "value"), disp == REG_CREATED_NEW_KEY ? 4 : 6); RegCloseKey(r); }
        }
        RegCloseKey(k);
    }
    ldr_trace("REXLDR: registered for the system", ip, (DWORD)(i - 1), 0);
}
static int system_dll(const char *app)
{
    char ip[MAX_PATH], v[128], *f, src[MAX_PATH], dst[MAX_PATH], sd[MAX_PATH], inst[MAX_PATH]; HKEY k;
    rex_path_join(app, "REXPKG.INI", ip, MAX_PATH);
    if (!ini_str("RetroExtender", "SystemDll", "", v, sizeof v, ip) || (f = strchr(v, '=')) == NULL || strchr(v, '\\')) return 0;
    *f++ = 0;
    if (!GetSystemDirectoryA(sd, MAX_PATH)) return 1;
    rex_path_join(sd, v, dst, MAX_PATH);
    if (GetFileAttributesA(dst) == 0xFFFFFFFFUL) {
        rex_strlcpy(inst, app, MAX_PATH);                                      /* <REX>\APPS\<package> */
        { char *b = strrchr(inst, '\\'); if (b) { *b = 0; b = strrchr(inst, '\\'); if (b) *b = 0; } }
        wsprintfA(src, "%s\\ROSRT\\%s", inst, f);
        if (!CopyFileA(src, dst, TRUE)) { ldr_trace("REXLDR: a DLL for the system folder could not be put there", dst, 0, GetLastError()); return 1; }
        SetFileAttributesA(dst, FILE_ATTRIBUTE_NORMAL);
        ldr_trace("REXLDR: a DLL this system does not have, put into the system folder", dst, 1, 0);
        if (RegCreateKeyA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\SystemDll", &k) == ERROR_SUCCESS) { RegSetValueExA(k, v, 0, REG_SZ, (BYTE *)f, (DWORD)lstrlenA(f) + 1); RegCloseKey(k); }
    }
    system_reg(ip, sd);
    return 1;
}
/* a program started again (its settings are there): what its system has to have may be gone since */
static void system_again(const char *instdir, const char *prof)
{
    char a[64], app[MAX_PATH];
    if (!ini_str(REX_PROFILE_SECTION, "App", "", a, sizeof a, prof) || strchr(a, '\\')) return;
    wsprintfA(app, "%s\\APPS\\%s", instdir, a); system_dll(app);
}
/* the description's settings files, into the program's folder where it has
 * none of that name.  They are kept as F<n>.DAT with their real paths in
 * FILES.INI ([Files] <n>=<path>), so that RetroExtender's own folder needs
 * only 8.3 names (tools/mkapps.py writes both). */
static void known_files(const char *app, const char *progdir, rex_tier_t tier)
{
    char ini[MAX_PATH], rel[MAX_PATH], key[16], src[MAX_PATH], dst[MAX_PATH], part[MAX_PATH]; int n, i;
    rex_path_join(app, "FILES.INI", ini, MAX_PATH);
    for (n = 1; n < 200; n++) {
        wsprintfA(key, "%d", n);
        if (!ini_str("Files", key, "", rel, sizeof rel, ini) || !rel[0]) break;
        if (known_other_tier(app, rel, tier)) continue;
        rex_path_join(progdir, rel, dst, MAX_PATH);
        if (GetFileAttributesA(dst) != 0xFFFFFFFF) continue;
        for (i = lstrlenA(progdir) + 1; dst[i]; i++)             /* the folders on the way */
            if (dst[i] == '\\') { rex_strlcpy(part, dst, MAX_PATH); part[i] = 0; CreateDirectoryA(part, NULL); }
        wsprintfA(key, "F%d.DAT", n);
        rex_path_join(app, key, src, MAX_PATH);
        if (CopyFileA(src, dst, TRUE)) ldr_trace("REXLDR settings file", dst, 0, 0);
    }
}
/* Neuter=<dll>:<export>[:<argbytes>] ... of the description, for the DLL named name (the file at path) */
static void known_neuter(const char *app, const char *path, const char *name, rex_tier_t tier)
{
    char list[1024], mx[16], *p; rex_tier_t hi;
    known_get(app, "Neuter", list, sizeof list);
    known_get(app, "NeuterMaxTier", mx, sizeof mx);
    hi = mx[0] ? tier_named(mx) : REX_TIER_UNKNOWN;
    if (!list[0] || (hi != REX_TIER_UNKNOWN && tier > hi)) return;
    for (p = list; *p; ) {
        char item[512], *c1, *c2; int L = 0, ab = 0;
        while (*p == ' ' || *p == ',') p++;
        while (*p && *p != ' ' && *p != ',' && L < (int)sizeof item - 1) item[L++] = *p++;
        item[L] = 0;
        if (!L) break;
        c1 = strchr(item, ':');
        if (!c1) continue;
        *c1++ = 0;
        c2 = strchr(c1, ':');
        if (c2) { *c2++ = 0; ab = atoi(c2); }
        if (!rex_stricmp(rex_basename(item), name) && rexpe_neuter_export(path, c1, ab) == REXPE_OK)
            ldr_trace("REXLDR switched off", c1, 0, 0);
    }
}
/* A new profile for the program at exe: what its description says, else what
 * the program that started it ran with (REX_PROFILE), else the defaults. */
/* The Windows a program's file asks for: the system starts none whose subsystem
 * version is newer than itself, so a program made for 10.0 only (Chromium since
 * version 110) runs on nothing older and is not told that it does.  A file that
 * is prepared has a lower number; the original is in _REX\.  An Inno Setup
 * installer keeps what it asks for in its data (rexinno.h: VS Code's is a
 * program for 5.0 that wants 10.0). */
/* A file that says of itself it is "for Windows NT4" (its version information
 * names no other Windows): packages of drivers mostly, whose set-up refuses
 * every other version, a later one too.  Measured: i4usb406.exe, the USB stack
 * of Inside Out Networks, "USB Peripheral Drivers for Windows NT4." - "This
 * installation package is for Windows NT 4.0 only!".  The programs it starts
 * inherit the answer (make_profile).
 * 2: InstallShield's own program, linked before 2001 (versions 3 to 6).  Its
 * scripts know the versions up to 4.0, a few 5.0, and refuse the later ones
 * (VMware 1.0: "This product must be run on Windows NT 4.0", told 6.1), and
 * what they do to the system is what that version wants.  They are told the
 * truth; on NT 3.x that is too early for them, they are told 4.0, whose
 * services and network settings are where NT 3.x has its. */
static int for_nt4(HANDLE h)
{
    static const char *const nt4[] = { "Windows NT4", "Windows NT 4", "WinNT4", "WinNT 4" }, *const other[] = { "Windows 9", "Windows 2", "Windows XP", "Windows M", "Windows V", "2000", "/XP", "Win9", "Win2", "WinXP", "NT 3", "NT3" };
    BYTE hd[4096], *b; DWORD n = 0, pe, ns, i, at = 0, sz = 0; int r = 0; char *t;
    SetFilePointer(h, 0, NULL, FILE_BEGIN);
    if (!ReadFile(h, hd, sizeof hd, &n, NULL) || n < 0x200 || (pe = *(DWORD *)(hd + 0x3C)) > n - 0x100 || *(DWORD *)(hd + pe) != 0x4550) return 0;
    ns = *(WORD *)(hd + pe + 6); i = pe + 24 + *(WORD *)(hd + pe + 20);
    for (; ns && i + 40 <= n; ns--, i += 40) if (!memcmp(hd + i, ".rsrc", 5)) { sz = *(DWORD *)(hd + i + 16); at = *(DWORD *)(hd + i + 20); }
    if (sz < 64 || sz > 0x400000UL || (b = (BYTE *)malloc(sz)) == NULL) return 0;
    if (SetFilePointer(h, (LONG)at, NULL, FILE_BEGIN) == at && ReadFile(h, b, sz, &n, NULL)) {
        for (i = 0; i + 64 < n; i += 2) if (b[i] == 'V' && !b[i + 1] && !memcmp(b + i, L"VS_VERSION_INFO", 30)) break;
        if (i + 64 < n && (t = (char *)malloc(4097)) != NULL) {
            DWORD k = 0; int j;                              /* its texts, in ANSI */
            for (; k < 4096 && i + 1 < n; i += 2) if (b[i] && !b[i + 1]) t[k++] = (char)b[i];
            t[k] = 0;
            for (j = 0; j < 4 && !r; j++) r = strstr(t, nt4[j]) != NULL;
            for (j = 0; j < (int)(sizeof other / sizeof other[0]) && r; j++) if (strstr(t, other[j])) r = 0;
            if (!r && *(DWORD *)(hd + pe + 8) > 757382400UL /* 1994 */ && *(DWORD *)(hd + pe + 8) < 978307200UL /* 2001 */ && strstr(t, "InstallShield")) r = 2;
            free(t);
        }
    }
    free(b);
    return r;
}
/* A set-up made with WiX of 2022 or later (a "bundle": section .wixburn) whose manifest names Windows 10.  Its conditions are
 * packed; today's say "At least Windows 10" (Python 3.15), and one that takes older systems, too, brings packages for exactly
 * those, updates of Windows 7 for one, which no system here can use. */
static int burn_ten(HANDLE h)
{
    static const char id[] = "8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a"; BYTE hd[4096], *b; DWORD n = 0, pe, ns, i, at = 0, sz = 0, j; int burn = 0, r = 0;
    SetFilePointer(h, 0, NULL, FILE_BEGIN);
    if (!ReadFile(h, hd, sizeof hd, &n, NULL) || n < 0x200 || (pe = *(DWORD *)(hd + 0x3C)) > n - 0x100 || *(DWORD *)(hd + pe) != 0x4550 || *(DWORD *)(hd + pe + 8) < 1640995200UL) return 0;
    ns = *(WORD *)(hd + pe + 6); i = pe + 24 + *(WORD *)(hd + pe + 20);
    for (; ns && i + 40 <= n; ns--, i += 40) { if (!memcmp(hd + i, ".wixburn", 8)) burn = 1; if (!memcmp(hd + i, ".rsrc", 5)) { sz = *(DWORD *)(hd + i + 16); at = *(DWORD *)(hd + i + 20); } }
    if (!burn || sz < 64 || sz > 0x400000UL || (b = (BYTE *)malloc(sz)) == NULL) return 0;
    if (SetFilePointer(h, (LONG)at, NULL, FILE_BEGIN) == at && ReadFile(h, b, sz, &n, NULL))
        for (i = 0; i + 36 <= n && !r; i++) { for (j = 0; j < 36 && (b[i + j] | (b[i + j] >= 'A' && b[i + j] <= 'Z' ? 32 : 0)) == (BYTE)id[j]; j++) ; r = j == 36; }
    free(b);
    return r;
}
/* The programs a set-up has unpacked beside itself say which Windows they need, the set-up does not: Mozilla's says 4.0
 * in its file and then asks for Windows 10 (Firefox 162: core\\firefox.exe says 10.0; the box it showed on 98 was empty).
 * exe: SETUP*.EXE, INSTALL*.EXE; the EXE files of its sub-folders, one level, 40 at most.  The highest number, or 0 */
static int beside_asks(const char *exe)
{
    char d[MAX_PATH], p[MAX_PATH], s[MAX_PATH], f[MAX_PATH]; const char *n = rex_basename(exe); WIN32_FIND_DATAA a, b; HANDLE h, g, x; BYTE t[1024]; DWORD k, pe; int v = 0, w, left = 40;
    if (rexl_strnicmp(n, "SETUP", 5) && rexl_strnicmp(n, "INSTALL", 7)) return 0;
    rex_dirname(exe, d, MAX_PATH); rex_path_join(d, "*.*", p, MAX_PATH); h = FindFirstFileA(p, &a);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (!(a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || a.cFileName[0] == '.' || !rex_stricmp(a.cFileName, "_REX") || lstrlenA(d) + lstrlenA(a.cFileName) > MAX_PATH - 20) continue;
        rex_path_join(d, a.cFileName, s, MAX_PATH); rex_path_join(s, "*.EXE", p, MAX_PATH); g = FindFirstFileA(p, &b);
        if (g == INVALID_HANDLE_VALUE) continue;
        do {
            if (lstrlenA(s) + lstrlenA(b.cFileName) > MAX_PATH - 4) continue;
            rex_path_join(s, b.cFileName, f, MAX_PATH); x = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); if (x == INVALID_HANDLE_VALUE) continue;
            if (ReadFile(x, t, sizeof t, &k, NULL) && k > 0x40 && t[0] == 'M' && (pe = *(DWORD *)(t + 0x3C)) < k && pe + 76 < k && *(DWORD *)(t + pe) == 0x4550 && (w = *(WORD *)(t + pe + 72) * 100 + *(WORD *)(t + pe + 74)) > v && w <= 1000) v = w;
            CloseHandle(x);
        } while (--left > 0 && FindNextFileA(g, &b));
        FindClose(g);
    } while (left > 0 && FindNextFileA(h, &a));
    FindClose(h);
    return v;
}
static int g_asked;                    /* the number asked_mode found in the file (1000: Windows 10), 0: none */
static const char *asked_mode(const char *exe)
{
    char d[MAX_PATH], o[MAX_PATH]; BYTE b[1024]; HANDLE h; DWORD n = 0, pe; int v = 0;
    int nt4 = 0, osv = 0;
    rex_dirname(exe, d, MAX_PATH); rex_path_join(d, "_REX", o, MAX_PATH); rex_path_join(o, rex_basename(exe), d, MAX_PATH);
    h = CreateFileA(GetFileAttributesA(d) != 0xFFFFFFFF ? d : exe, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        if (ReadFile(h, b, sizeof b, &n, NULL) && n > 0x40 && b[0] == 'M' && (pe = *(DWORD *)(b + 0x3C)) + 76 < n && *(DWORD *)(b + pe) == 0x4550)
        {
            v = *(WORD *)(b + pe + 72) * 100 + *(WORD *)(b + pe + 74);        /* Major-, MinorSubsystemVersion */
            osv = *(WORD *)(b + pe + 64) * 100 + *(WORD *)(b + pe + 66);
        }
        { int w = rexinno_wants(h); if (w > v) { v = w; ldr_trace("REXLDR: an Inno Setup installer asks for Windows", exe, (DWORD)w, 0); } }
        if (v < 1000 && burn_ten(h)) { v = 1000; ldr_trace("REXLDR: a WiX bundle for Windows 10", exe, 0, 0); }
        { int w = v < 1000 ? beside_asks(exe) : 0; if (w > v && w >= 602) { v = w; ldr_trace("REXLDR: what this set-up installs asks for Windows", exe, (DWORD)w, 0); } }
        if (v < 500) nt4 = for_nt4(h);
        CloseHandle(h);
    }
    g_asked = nt4 ? 0 : v;
    if (osv && !rex_stricmp(rex_basename(exe), "EXPLORER.EXE") && osv < 601) return osv >= 600 ? "VISTA" : osv >= 501 ? "WINXP" : osv >= 500 ? "WIN2K" : "NT40";        /* (Windows' own shell: it belongs to one Windows) */
    if (nt4 == 1) { ldr_trace("REXLDR: made for Windows NT 4.0 only, by its own words", exe, 0, 0); return "NT40"; }
    if (nt4) {
        DWORD w = GetVersion();
        ldr_trace("REXLDR: an InstallShield of the time before 2001", exe, 0, 0);
        return !(w & 0x80000000UL) && LOBYTE(LOWORD(w)) < 4 ? "NT40" : "default";
    }
    return v >= 1000 ? "WIN10" : v >= 603 ? "WIN81" : v >= 602 ? "WIN8" : "WIN7";
}
/* 1: a mode for a program of an older time than Windows 7, which its starter's Windows 7 does not take the place of */
static int before_seven(const char *am) { return !lstrcmpA(am, "NT40") || !lstrcmpA(am, "default") || !lstrcmpA(am, "WIN2K") || !lstrcmpA(am, "WINXP") || !lstrcmpA(am, "VISTA"); }
/* the version a mode stands for: 1000 = Windows 10.  "default" is the system-wide mode; without one, and for "none", it is this Windows */
static int mode_no(const char *mode)
{
    char gm[40]; const REX_OSVER *o; DWORD v = GetVersion();
    if (!lstrcmpiA(mode, "default")) { rexos_global_get(gm, sizeof gm); mode = gm; }
    o = rexos_find(mode);
    return o ? o->major * 100 + o->minor : LOBYTE(LOWORD(v)) * 100 + HIBYTE(LOWORD(v));
}
/* No Windows starts a program whose file asks for a newer one.  So whatever a starter's profile or the system-wide mode says, such a
 * program is told of the one it asks for (a tester's NT 3.51: Google's set-up asks for 10.0 and was told less - "your version of
 * Windows is not supported"). */
static void not_older(const char *exe, char *mode)
{
    const char *am = asked_mode(exe);
    if (g_asked < 600 || mode_no(mode) >= g_asked) return;
    ldr_trace("REXLDR: the file asks for a newer Windows than this mode", mode, (DWORD)g_asked, (DWORD)mode_no(mode));
    lstrcpyA(mode, am);
}
/* The profile of the program that started this REXLDR, noted before anything else: a runtime DLL that is loaded to be looked at
 * can bring REXCORE into this process, and that one set REX_PROFILE to REXLDR's own profile, "CompatMode=none" (written by
 * REXSETUP).  The first program prepared after an update of RetroExtender got that, and what it started: Chrome's setup.exe
 * was told Windows NT 3.10 and refused. */
static char g_starter[MAX_PATH];
static void note_starter(void) { DWORD n = GetEnvironmentVariableA("REX_PROFILE", g_starter, MAX_PATH); if (!n || n >= MAX_PATH) g_starter[0] = 0; }
/* "CompatMode=none" that no person chose.  What a person sets (REXCFG, the program's properties) and what REXSETUP writes has a
 * line Flags=, a profile REXLDR made has none; since Format=2 a "none" in it was meant: inherited from a person's choice. */
static int none_by_fault(const char *prof)
{
    char md[16], x[16];
    GetPrivateProfileStringA(REX_PROFILE_SECTION, "CompatMode", "", md, sizeof md, prof);
    if (lstrcmpiA(md, "none")) return 0;
    GetPrivateProfileStringA(REX_PROFILE_SECTION, "Flags", "", x, sizeof x, prof); if (x[0]) return 0;
    GetPrivateProfileStringA(REX_PROFILE_SECTION, "Format", "", x, sizeof x, prof); return !x[0];
}
/* the Windows a program is told of.  mode: what its description says (known), or empty; par: the starting program's profile, or empty */
static void right_mode(const char *exe, const char *par, int known, char *mode, int cap)
{
    char gm[40];
    if (!mode[0] && par[0]) GetPrivateProfileStringA(REX_PROFILE_SECTION, "CompatMode", "", mode, (DWORD)cap, par);
    /* a program that needs a newer Windows than the one its starter is told of: no Windows starts it there, so it is
     * told of its own (Chrome's installer is an unpacker for any Windows, and the setup.exe within asks for 10.0) */
    if (mode[0] && par[0]) {
        static const char *const m[] = { "WIN7", "WIN8", "WIN81", "WIN10" }; const char *am = asked_mode(exe); int i, a = 0, b = -1;
        for (i = 0; i < 4; i++) { if (!lstrcmpiA(mode, m[i])) b = i; if (!lstrcmpA(am, m[i])) a = i; }
        if ((b >= 0 && a > b) || (b == 0 && !known && before_seven(am))) lstrcpyA(mode, am);
    }
    /* a description was made for one version of the program, a later one may need a newer Windows by its own file: 115's fits Firefox 162 */
    if (mode[0] && known && !par[0]) {
        static const char *const m[] = { "WIN7", "WIN8", "WIN81", "WIN10" }; const char *am = asked_mode(exe); int i, a = -1, b = -1;
        for (i = 0; i < 4; i++) { if (!lstrcmpiA(mode, m[i])) b = i; if (!lstrcmpA(am, m[i])) a = i; }
        if (b >= 0 && a > b) { lstrcpyA(mode, am); ldr_trace("REXLDR: the file asks for a newer Windows than its description", exe, 0, 0); }
    }
    if (!mode[0]) {
        /* Today's programs and their installers refuse a Windows older than
         * Windows 7 by its version number alone (Mozilla's Firefox 115
         * installer on NT 3.1: "requires Microsoft Windows 7 or newer"), so
         * the default is the Windows 7 SP1 compatibility mode, or the newer one
         * the program's file asks for - unless the machine has a system-wide
         * mode, which CompatMode=default selects. */
        rexos_global_get(gm, sizeof gm);
        lstrcpyA(mode, gm[0] ? "default" : asked_mode(exe));
    }
    if (!known) not_older(exe, mode);
}
/* a profile that an older RetroExtender wrote: one gave every program Windows 7 (WiX bundles of today, too), one gave the first program after an update "none"
 * (see g_starter), which is made right here, once */
static void old_mode(const char *instdir, const char *exe, const char *prof)
{
    char md[64], dir[MAX_PATH], app[MAX_PATH], par[MAX_PATH]; const char *am; int known;
    GetPrivateProfileStringA(REX_PROFILE_SECTION, "CompatMode", "", md, 16, prof);
    if (!lstrcmpiA(md, "WIN7") && (before_seven(am = asked_mode(exe)) || !lstrcmpA(am, "WIN10"))) WritePrivateProfileStringA(REX_PROFILE_SECTION, "CompatMode", am, prof);
    if (rex_runtime(exe)) return;
    if (!none_by_fault(prof)) {      /* what an older RetroExtender took from a starter or the system-wide mode; a person's choice (Flags=) stays */
        char x[16], was[64];
        GetPrivateProfileStringA(REX_PROFILE_SECTION, "Flags", "", x, sizeof x, prof);
        GetPrivateProfileStringA(REX_PROFILE_SECTION, "CompatMode", "", md, 40, prof); if (x[0] || !md[0]) return;
        lstrcpyA(was, md); not_older(exe, md);
        if (lstrcmpA(was, md)) { rex_dirname(exe, dir, MAX_PATH); known_app(instdir, dir, exe, app); was[0] = 0; known_get(app, "CompatMode", was, sizeof was); if (!was[0]) WritePrivateProfileStringA(REX_PROFILE_SECTION, "CompatMode", md, prof); }
        return;
    }
    rex_dirname(exe, dir, MAX_PATH); known_app(instdir, dir, exe, app); md[0] = 0; known_get(app, "CompatMode", md, sizeof md); known = md[0] != 0;
    rex_strlcpy(par, g_starter, MAX_PATH); if (par[0] && (GetFileAttributesA(par) == 0xFFFFFFFF || !rex_stricmp(par, prof) || none_by_fault(par))) par[0] = 0;
    right_mode(exe, par, known, md, sizeof md);
    WritePrivateProfileStringA(REX_PROFILE_SECTION, "CompatMode", md, prof); WritePrivateProfileStringA(REX_PROFILE_SECTION, "Format", "2", prof);
    ldr_trace("REXLDR: 'none' in this profile was a fault of an older RetroExtender, made right", prof, 0, 0); ldr_trace("  the Windows it is told of now", md, 0, 0);
}
/* no profile, or one with nothing but the answer to a single question in it (REXCFG set-up.exe /X64=yes before the first start) */
static int no_profile(const char *prof)
{
    static const char *const K[] = { "CompatMode", "AutoRedirect", "ForceCore", "SpoofVersion", "SpoofVersionOff", "Flags", "Format" }; char v[16]; int i;
    if (GetFileAttributesA(prof) == 0xFFFFFFFFUL) return 1;
    GetPrivateProfileStringA(REX_PROFILE_SECTION, "X64", "", v, sizeof v, prof); if (!v[0]) return 0;
    for (i = 0; i < 7; i++) { GetPrivateProfileStringA(REX_PROFILE_SECTION, K[i], "", v, sizeof v, prof); if (v[0]) return 0; }
    return 1;
}
static void make_profile(const char *instdir, const char *exe, const char *prof, rex_tier_t tier)
{
    char dir[MAX_PATH], app[MAX_PATH], par[MAX_PATH], mode[64], env[2048], te[1024], de[1024], key[32], ca[1024]; int known;
    rex_dirname(exe, dir, MAX_PATH);
    known_app(instdir, dir, exe, app);
    mode[0] = env[0] = ca[0] = 0;
    known_get(app, "CompatMode", mode, sizeof mode); known = mode[0] != 0;
    known_get(app, "ChildArgs", ca, sizeof ca);
    known_get(app, "Env", env, sizeof env);
    wsprintfA(key, "Env.%s", tier_key(tier));
    known_get(app, key, te, sizeof te);
    if (te[0] && lstrlenA(env) + lstrlenA(te) + 2 < (int)sizeof env) { if (env[0]) lstrcatA(env, ";"); lstrcatA(env, te); }
    par[0] = 0;
    rex_strlcpy(par, g_starter, MAX_PATH);
    if (!par[0] || GetFileAttributesA(par) == 0xFFFFFFFF || !rex_stricmp(par, prof) || none_by_fault(par)) par[0] = 0;
    right_mode(exe, par, known, mode, sizeof mode);
    /* the data folders: the starting program's, else by the drives (data_env) */
    de[0] = 0;
    if (par[0]) {
        char pe[2048], *q; GetPrivateProfileStringA(REX_PROFILE_SECTION, "Env", "", pe, sizeof pe, par);
        q = strstr(pe, "REX_DATADIR=");
        if (q && lstrlenA(q) < (int)sizeof de) lstrcpyA(de, q);        /* REX_DATADIR, TEMP, TMP: the tail data_env wrote */
    }
    if (disk_tool(exe)) { de[0] = 0; ldr_trace("REXLDR: a disk tool, its data stay on the Windows drive", exe, 0, 0); }
    else if (!de[0]) data_env(dir, de, sizeof de);
    if (de[0] && lstrlenA(env) + lstrlenA(de) + 2 < (int)sizeof env) { if (env[0]) lstrcatA(env, ";"); lstrcatA(env, de); }
    WritePrivateProfileStringA(REX_PROFILE_SECTION, "AutoRedirect", "1", prof);
    WritePrivateProfileStringA(REX_PROFILE_SECTION, "ForceCore", "1", prof);
    WritePrivateProfileStringA(REX_PROFILE_SECTION, "CompatMode", mode, prof); WritePrivateProfileStringA(REX_PROFILE_SECTION, "Format", "2", prof);
    if (ca[0]) WritePrivateProfileStringA(REX_PROFILE_SECTION, "ChildArgs", ca, prof);
    if (app[0]) {                       /* what its description has to say to the user (rexnote.h) */
        char ip[MAX_PATH], n1[8]; rex_path_join(app, "REXPKG.INI", ip, MAX_PATH);
        if (ini_str("Package", "Note1", "", n1, sizeof n1, ip) && n1[0]) WritePrivateProfileStringA(REX_PROFILE_SECTION, "Note", rex_basename(app), prof);
    }
    {   /* whose Internet functions: rex, system, or nothing (by the program's age, shimapi385.c); a description says, else the starting program's profile */
        char nw[16]; known_get(app, "Network", nw, sizeof nw);
        if (!nw[0] && par[0]) GetPrivateProfileStringA(REX_PROFILE_SECTION, "Network", "", nw, sizeof nw, par);
        if (nw[0]) WritePrivateProfileStringA(REX_PROFILE_SECTION, "Network", nw, prof);
        if (par[0]) { GetPrivateProfileStringA(REX_PROFILE_SECTION, "X64", "", nw, sizeof nw, par); if (nw[0]) WritePrivateProfileStringA(REX_PROFILE_SECTION, "X64", nw, prof); }      /* a 64-bit Windows? what the set-up was told (shimapi530.c) */
    }
    if (env[0]) WritePrivateProfileStringA(REX_PROFILE_SECTION, "Env", env, prof);
    if (app[0]) {                       /* the start switches a package's shortcut has: here the program's own shortcut starts it */
        char ip[MAX_PATH], aa[1024];
        rex_path_join(app, "REXPKG.INI", ip, MAX_PATH);
        GetPrivateProfileStringA("Package", "AppArgs", "", aa, sizeof aa, ip);
        if ((aa[0] == '-' || aa[0] == '/') && !strchr(aa, '%') && !strchr(aa, '{') && !strchr(aa, '<')) WritePrivateProfileStringA(REX_PROFILE_SECTION, "Args", aa, prof);
    }
    if (app[0]) { ldr_trace("REXLDR known program", app, 0, 0); if (system_dll(app)) WritePrivateProfileStringA(REX_PROFILE_SECTION, "App", strrchr(app, '\\') ? strrchr(app, '\\') + 1 : app, prof); known_files(app, dir, tier); }
}

/* NT 3.1 (rexppid.h): the program's parent is the one that started REXLDR for it, where that is known */
static void note_start(const PROCESS_INFORMATION *pi)
{
    DWORD lo, hi, par = 0;
    if (rexpp_born(GetCurrentProcess(), &lo, &hi)) par = rexpp_of(GetCurrentProcessId(), lo, hi);
    rexpp_note(pi, par ? par : GetCurrentProcessId());
    rexpp_go(pi, 0);
}
static rex_ini *g_prep_ini; static int g_prep_set, g_prep_force = 1, g_prep_auto = 1, g_prep_uni;
/* put the finished file in place of the original in one step, so that no
 * other process ever finds half a file there */
REX_KEEP(keep_name, char, WIN32_FIND_DATAA, FindFirstFileA, lstrlenA, lstrcmpiA)
static int replace_file(const char *tmp, const char *path)
{
    typedef BOOL (WINAPI *MFE)(LPCSTR, LPCSTR, DWORD); char kn[MAX_PATH];
    MFE mfe = (GetVersion() & 0x80000000UL) ? NULL : (MFE)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "MoveFileExA");
    if (mfe && mfe(tmp, keep_name(path, kn, MAX_PATH) ? kn : path, 1 /* MOVEFILE_REPLACE_EXISTING */)) return 1;   /* (rexkeep.h) */
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    {   /* somebody has it open and allows its deletion (WiX's bundles hold the copy of themselves they start so: Python 3.15's
         * set-up): deleted it would be gone, and nothing could take its place before that one closes it */
        HANDLE h = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_SHARING_VIOLATION) return 0;
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
    if (!DeleteFileA(path)) return 0;
    return MoveFileA(tmp, path);
}
static int prep_inplace(const char *instdir, const char *arg);
#include "rexnote.h"
int rexsys_prep(const char *instdir, const char *path);              /* rexsys.c: REXLDR /PREPSYS */
int rexwatch(DWORD pid, const char *name);                           /* rexwatch.c: REXLDR /SVCWATCH */
void rexldr_wait(HANDLE h);
void rexw_trace(const char *what, const char *detail, DWORD a, DWORD b) { ldr_trace(what, detail, a, b); }
void rexsys_trace(const char *what, const char *detail, DWORD a, DWORD b) { ldr_trace(what, detail, a, b); }
/* <_REX\name>.TIR: the system (tier) a file in place was prepared for */
static void tier_mark(const char *backup, rex_tier_t tier)
{
    char m[MAX_PATH], v[8]; HANDLE h; DWORD n;
    rexl_mark83(backup, "TR", m, MAX_PATH);
    if (!m[0]) return;
    wsprintfA(v, "%d", (int)tier);
    h = CreateFileA(m, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { WriteFile(h, v, (DWORD)lstrlenA(v), &n, NULL); CloseHandle(h); }
}
/* prepared for this tier?  A file without the mark (an older RetroExtender) counts as yes */
static int tier_same(const char *backup, rex_tier_t tier)
{
    char m[MAX_PATH], v[8]; HANDLE h; DWORD n = 0;
    rexl_mark83(backup, "TR", m, MAX_PATH);
    if (!m[0]) return 1;
    h = CreateFileA(m, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 1;
    ReadFile(h, v, sizeof v - 1, &n, NULL); CloseHandle(h);
    v[n] = 0;
    return atoi(v) == (int)tier;
}
/* The DLLs of the same folder that a (patched) file imports load with it,
 * by the system's loader and not through REXCORE: prepared too (Firefox's
 * AccessibleMarshal.dll -> vcruntime140 -> ucrtbase).  file: where the
 * patched image is now; self: the path it has or will have. */
/* neither beside the DLL nor beside the program: the PATH of the program that
 * loads it, where its SetDllDirectory folders are (Winamp's plug-ins import
 * libmp4v2.dll from Shared\: not prepared, it did not load) */
static int dep_on_path(const char *instdir, const char *name, char *out)
{
    static char *pt; char s[MAX_PATH], win[MAX_PATH], d[MAX_PATH], sh[16]; const char *p; int n, k;
    if (!pt) { DWORD c = GetEnvironmentVariableA("PATH", NULL, 0); pt = (char *)calloc(1, c + 2); if (!pt) return 0; if (c) GetEnvironmentVariableA("PATH", pt, c + 1); }
    if (!GetSystemDirectoryA(s, MAX_PATH) || !GetWindowsDirectoryA(win, MAX_PATH)) return 0;
    rex_path_join(s, name, d, MAX_PATH);
    if (GetFileAttributesA(d) != 0xFFFFFFFFUL) return 0;             /* the system's comes first */
    for (p = pt; *p; p += n + (p[n] != 0)) {
        for (n = 0; p[n] && p[n] != ';'; n++) ;
        if (n < 3 || n >= MAX_PATH - 16 || p[1] != ':') continue;
        for (k = 0; k < n; k++) d[k] = p[k];
        if (k > 3 && d[k - 1] == '\\') k--;
        d[k] = 0;
        if (under_dir(d, win) || !rex_stricmp(d, win) || under_dir(d, instdir) || !rex_stricmp(d, instdir)) continue;
        rex_path_join(d, name, out, MAX_PATH);
        if (GetFileAttributesA(out) != 0xFFFFFFFFUL) return 1;
        if (lfn83(d, name, sh)) { rex_path_join(d, sh, out, MAX_PATH); if (GetFileAttributesA(out) != 0xFFFFFFFFUL) return 1; }
    }
    return 0;
}
static int prep_sysdll(const char *instdir, const char *dir, const char *name, const char *as, rex_tier_t tier, int is9x);
static int sys_gone(const char *dir, const char *q, const char *dep);
static int foreign_sysdll(const char *name);
static void prep_deps(const char *instdir, const char *file, const char *self, const char *dir)
{
    static int depth; static char seen[96][MAX_PATH]; static int nseen; int i;
    /* the files being prepared right now, outermost first: two DLLs that import each other (SETUPAPI and CFGMGR32) led back
     * to the first one, which was prepared a second time inside of its own preparation - its new file was gone when the
     * outer one wanted to put it in place, and then the DLL was missing altogether (measured: Firefox 115 on NT 3.51 after
     * an update of RetroExtender, c06d007e for SETUPAPI) */
    static const char *busy[8];
    char *im = depth < 6 ? rexpe_import_dlls(file) : NULL, *q, dep[MAX_PATH];
    busy[depth++] = self;
    for (q = im; q && *q; q += lstrlenA(q) + 1) {
        if (!rex_stricmp(q, "REXSHIM.DLL") || !rex_stricmp(q, "REXCORE.DLL") || !rex_stricmp(q, "REXUNI.DLL") || !rex_stricmp(q, "REXDX.DLL") || !rex_stricmp(q, "REXWRT.DLL")) continue;
        rex_path_join(dir, q, dep, MAX_PATH);
        { char sh[16]; if (GetFileAttributesA(dep) == 0xFFFFFFFF && lfn83(dir, q, sh)) rex_path_join(dir, sh, dep, MAX_PATH); }
        if (GetFileAttributesA(dep) == 0xFFFFFFFF && in_pdir(dir, q)) {
            char sh[16];
            rex_path_join(g_pdir, q, dep, MAX_PATH);
            if (GetFileAttributesA(dep) == 0xFFFFFFFF && lfn83(g_pdir, q, sh)) rex_path_join(g_pdir, sh, dep, MAX_PATH);
        }
        for (i = 0; i < g_nsysl; i++) if (!rex_stricmp(q, g_sysl[i].as)) break;      /* the system folder's, with a long name (see sys83) */
        if (i < g_nsysl) {
            if (rex_stricmp(dir, instdir) && prep_sysdll(instdir, dir, g_sysl[i].sys, q, rex_detect_tier(), (GetVersion() & 0x80000000UL) != 0)) add83(dir, q, g_sysl[i].name);
            continue;
        }
        if (rex_stricmp(dir, instdir) && (GetFileAttributesA(dep) == 0xFFFFFFFF || has_rex_section(dep)) && foreign_sysdll(q)) {
            prep_sysdll(instdir, dir, q, NULL, rex_detect_tier(), (GetVersion() & 0x80000000UL) != 0);      /* (MFC42 of an installer, MSCOREE) */
            continue;
        }
        if (GetFileAttributesA(dep) != 0xFFFFFFFF && rex_stricmp(dir, instdir) && sys_gone(dir, q, dep)) {
            /* the runtime may bring one: when it was put here the copy still stood in its place (a folder used by NT 3.51 with a MSVCRT.DLL
             * of its own, then by NT 3.1 without one: "msvcrt.dll could not be found") */
            deploy_rosrt(instdir, dir, rex_detect_tier(), (GetVersion() & 0x80000000UL) != 0, self); deploy_vcrt(instdir, dir, self, 0);
            continue;
        }
        if (GetFileAttributesA(dep) == 0xFFFFFFFF) { char op[MAX_PATH]; if (dep_on_path(instdir, q, op)) rex_strlcpy(dep, op, MAX_PATH); }
        if (GetFileAttributesA(dep) == 0xFFFFFFFF || !rex_stricmp(dep, self)) continue;
        for (i = 0; i < nseen; i++) if (!rex_stricmp(seen[i], dep)) break;
        if (i < nseen) continue;                              /* once per run */
        for (i = 0; i < depth; i++) if (busy[i] && !rex_stricmp(busy[i], dep)) break;
        if (i < depth) continue;                              /* (it is being prepared) */
        if (nseen < 96) rex_strlcpy(seen[nseen++], dep, MAX_PATH);
        prep_inplace(instdir, dep);
    }
    depth--;
    free(im);
}
/* A DLL of the system folder that is not Windows' own (its subsystem version
 * is higher than the system's: some product's installer put it there): a copy
 * prepared for this system goes beside the program that imports it - the
 * loader looks there first - with the runtime it needs.  as: the copy's name,
 * NULL = the same.  1: it is there. */
/* dir\_REX\<name>.DSY: the prepared copy dir\<name> was made from the system folder's DLL */
static void sys_mark(const char *dir, const char *q, char *m)
{
    char bd[MAX_PATH], b[MAX_PATH];
    rex_path_join(dir, "_REX", bd, MAX_PATH); rex_path_join(bd, q, b, MAX_PATH); rexl_mark83(b, "SY", m, MAX_PATH);
}
/* ... and that DLL is not there any more (Internet Explorer was removed: its URLMON.DLL beside MSIEXEC still wanted its
 * WININET.DLL, "Unable To Locate DLL"): the copy goes as well.  1: gone. */
static int sys_gone(const char *dir, const char *q, const char *dep)
{
    char m[MAX_PATH], sd[MAX_PATH], s[MAX_PATH];
    if (!has_rex_section(dep)) return 0;
    sys_mark(dir, q, m);
    if (!m[0] || GetFileAttributesA(m) == 0xFFFFFFFFUL || !GetSystemDirectoryA(sd, MAX_PATH)) return 0;
    rex_path_join(sd, q, s, MAX_PATH);
    if (GetFileAttributesA(s) != 0xFFFFFFFFUL) return 0;
    SetFileAttributesA(dep, FILE_ATTRIBUTE_NORMAL);
    if (!DeleteFileA(dep)) return 0;
    DeleteFileA(m);
    ldr_trace("REXLDR: the system no longer has this DLL, its copy is removed", dep, 0, 0);
    return 1;
}
/* The system folder's DLL is another one than the copy beside the program was made from: SHADOW\_REX\ has that one, or
 * <name>.DSY its size and time.  "Newer than the DLL" is no answer: a set-up's files bear the day they were built (measured on
 * NT 3.1: Edgeport 3.60 brings USBTRAY.EXE and USBSHARE.DLL of 2006, the copy of the 4.06 DLL stayed beside the new
 * program - "Failed to retrieve information on Root Hub instance ()"). */
static int sys_other(const char *s, const char *dir, const char *name)
{
    WIN32_FIND_DATAA a, b; HANDLE h; char bd[MAX_PATH], bk[MAX_PATH], m[MAX_PATH]; DWORD w[3], n = 0;
    h = FindFirstFileA(s, &a); if (h == INVALID_HANDLE_VALUE) return 0;
    FindClose(h);
    rex_path_join(dir, "_REX", bd, MAX_PATH); rex_path_join(bd, name, bk, MAX_PATH);
    h = FindFirstFileA(bk, &b);
    if (h != INVALID_HANDLE_VALUE) FindClose(h);
    else {
        sys_mark(dir, name, m); if (!m[0]) return 0;
        h = CreateFileA(m, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
        if (!ReadFile(h, w, sizeof w, &n, NULL)) n = 0;
        CloseHandle(h);
        if (n != sizeof w) return 0;                               /* (made by an earlier RetroExtender: not known) */
        b.nFileSizeLow = w[0]; b.ftLastWriteTime.dwLowDateTime = w[1]; b.ftLastWriteTime.dwHighDateTime = w[2];
    }
    if (rexl_same_file(&a, &b)) return 0;
    ldr_trace("REXLDR: the system folder has another DLL than its copy was made from", s, 0, 0);
    SetFileAttributesA(bk, FILE_ATTRIBUTE_NORMAL); DeleteFileA(bk);
    rex_path_join(dir, name, m, MAX_PATH); free_busy(m, bd);
    return 1;
}
static int prep_sysdll(const char *instdir, const char *dir, const char *name, const char *as, rex_tier_t tier, int is9x)
{
    char s[MAX_PATH], d[MAX_PATH], sd[MAX_PATH], err[200]; int rc;
    if (!GetSystemDirectoryA(sd, MAX_PATH)) return 0;
    rex_path_join(sd, name, s, MAX_PATH);
    rex_path_join(dir, as ? as : name, d, MAX_PATH);
    if (GetFileAttributesA(s) == 0xFFFFFFFFUL) return 0;
    if (GetFileAttributesA(d) != 0xFFFFFFFFUL && (!has_rex_section(d) || (file_newer(d, s) && !older_than_shim(d, instdir) && (as || !sys_other(s, dir, name))))) {
        if (has_rex_section(d)) deploy_rex(instdir, dir, is9x);        /* (REX's own DLLs beside it follow every update: a .NET program has nothing else to renew) */
        return 1;
    }
    if (rex_stricmp(dir, instdir)) { deploy_rosrt(instdir, dir, tier, is9x, s); deploy_vcrt(instdir, dir, s, 0); }
    rc = patch_one(s, d, g_prep_ini, instdir, dir, 1, 1, is9x, tier, err, sizeof err);
    ldr_trace("REXLDR: prepared copy of a DLL of the system folder", d, (DWORD)rc, 0);
    if (rc != REXPE_OK) {                                      /* nothing this system lacks: its own is used */
        DeleteFileA(d);
        return as ? CopyFileA(s, d, FALSE) != 0 : 0;
    }
    if (!as) {
        char m[MAX_PATH]; HANDLE t; sys_mark(dir, name, m);
        t = m[0] ? CreateFileA(m, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL) : INVALID_HANDLE_VALUE;
        if (t != INVALID_HANDLE_VALUE) {
            WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(s, &fd); DWORD w[3], n;       /* which one it was made from (sys_other) */
            if (h != INVALID_HANDLE_VALUE) { FindClose(h); w[0] = fd.nFileSizeLow; w[1] = fd.ftLastWriteTime.dwLowDateTime; w[2] = fd.ftLastWriteTime.dwHighDateTime; WriteFile(t, w, sizeof w, &n, NULL); }
            CloseHandle(t);
        }
    }
    {   HANDLE t = CreateFileA(d, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (t != INVALID_HANDLE_VALUE) {
            SYSTEMTIME st; FILETIME ft;
            GetSystemTime(&st); SystemTimeToFileTime(&st, &ft); SetFileTime(t, NULL, NULL, &ft); FlushFileBuffers(t); CloseHandle(t);
        }
        to_disk(d);
    }
    deploy(instdir, dir, "REXSHIM.DLL");
    deploy(instdir, dir, "REXCORE.DLL");
    if (is9x) deploy(instdir, dir, "REXUNI.DLL");
    prep_deps(instdir, d, d, dir);
    return 1;
}
static DWORD file_size(const char *f)
{
    HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); DWORD n;
    if (h == INVALID_HANDLE_VALUE) return 0;
    n = GetFileSize(h, NULL); CloseHandle(h);
    return n == 0xFFFFFFFFUL ? 0 : n;
}
/* Can the prepared big file at path be prepared again without copying all of
 * it once more?  It must hold exactly the original's data behind the image:
 * .rex begins where the original ends (rounded up), and samples of the data
 * are the same.  (376 MB: minutes, after every update of RetroExtender.) */
static int same_tail(const char *backup, const char *path)
{
    static unsigned char a[4096], b[4096]; HANDLE h1, h2; DWORD z1, z2, n1, n2, at = 0, end = 0, k; int ok = 0;
    h1 = CreateFileA(backup, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    h2 = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h1 != INVALID_HANDLE_VALUE && h2 != INVALID_HANDLE_VALUE && (z1 = GetFileSize(h1, NULL)) != 0xFFFFFFFFUL && z1 >= BIG_FILE && (z2 = GetFileSize(h2, NULL)) != 0xFFFFFFFFUL && z2 > z1 &&
        ReadFile(h2, b, sizeof b, &n2, NULL) && n2 == sizeof b && b[0] == 'M' && b[1] == 'Z') {
        DWORD pe = *(DWORD *)(b + 0x3C);
        if (pe + 24 < sizeof b && !memcmp(b + pe, "PE\0\0", 4)) {
            unsigned ns = *(unsigned short *)(b + pe + 6), oh = *(unsigned short *)(b + pe + 20), i; unsigned char *sec = b + pe + 24 + oh;
            for (i = 0; i < ns && sec + 40 * (i + 1) <= b + sizeof b; i++) {
                DWORD rs = *(DWORD *)(sec + 40 * i + 16), po = *(DWORD *)(sec + 40 * i + 20);
                if (!memcmp(sec + 40 * i, ".rex\0", 5)) at = po; else if (rs && po + rs > end) end = po + rs;
            }
        }
        ok = at >= z1 && at - z1 < 4096 && end < z1 && end > 0;
        for (k = 0; ok && k < 64; k++) {                     /* 64 places from the end of the image to the end of the data */
            DWORD o = end + (DWORD)((double)(z1 - end - 1) * k / 63.0) , n = sizeof a;
            if (o + n > z1) { if (z1 - end < n) n = z1 - end; o = z1 - n; }
            SetFilePointer(h1, (LONG)o, NULL, FILE_BEGIN); SetFilePointer(h2, (LONG)o, NULL, FILE_BEGIN);
            ok = ReadFile(h1, a, n, &n1, NULL) && ReadFile(h2, b, n, &n2, NULL) && n1 == n && n2 == n && !memcmp(a, b, n);
        }
    }
    if (h1 != INVALID_HANDLE_VALUE) CloseHandle(h1);
    if (h2 != INVALID_HANDLE_VALUE) CloseHandle(h2);
    return ok;
}
/* is the system folder's DLL of that name a product's, not Windows'? */
static int foreign_sysdll(const char *name)
{
    char f[MAX_PATH], sd[MAX_PATH]; HANDLE h; unsigned char d[1024]; DWORD got = 0, pe; int r = 0, ma, mi;
    if (!GetSystemDirectoryA(sd, MAX_PATH)) return 0;
    rex_path_join(sd, name, f, MAX_PATH);
    h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    rexh_subsys_max(&ma, &mi);
    if (ReadFile(h, d, sizeof d, &got, NULL) && got > 0x40 && d[0] == 'M' && d[1] == 'Z' && (pe = *(DWORD *)(d + 0x3C)) + 96 < got && !memcmp(d + pe, "PE\0\0", 4)) {
        int a = *(WORD *)(d + pe + 72), b = *(WORD *)(d + pe + 74);
        r = a > ma || (a == ma && b > mi);
    }
    CloseHandle(h);
    return r;
}
/* A .NET program: Windows starts it through MSCOREE.DLL, its only import.
 * The program itself stays as it is but for the subsystem version (4.0 or
 * later in every one; NT 3.x starts only its own and older). */
static int prep_mscoree(const char *instdir, const char *dir, rex_tier_t tier, int is9x)
{
    int r = prep_sysdll(instdir, dir, "MSCOREE.DLL", NULL, tier, is9x);
    if (!r) ldr_trace("REXLDR: .NET program, no MSCOREE.DLL prepared", dir, 0, 0);
    return r;
}
/* A file somebody has open cannot be replaced (measured: an installer action
 * of Office 2007 writes HxDs.dll to TEMP, keeps the file open and loads it).
 * The prepared file goes to <dir>\_REX\INUSE\<name> - its own name, a module
 * is asked for by it - and REXCORE loads that one instead (exit code 4). */
static int in_use(const char *bdir, const char *base, const char *tmp, const char *path)
{
    char d[MAX_PATH], f[MAX_PATH]; int r;
    if (rexpe_is_dll(tmp) != 1) return 0;                /* (a program is started by its own path) */
    rex_path_join(bdir, "INUSE", d, MAX_PATH);
    CreateDirectoryA(d, NULL);
    rex_path_join(d, base, f, MAX_PATH);
    if (GetFileAttributesA(f) != 0xFFFFFFFFUL) SetFileAttributesA(f, FILE_ATTRIBUTE_NORMAL);
    r = GetFileAttributesA(f) == 0xFFFFFFFFUL ? MoveFileA(tmp, f) : replace_file(tmp, f);
    if (!r) { DeleteFileA(tmp); r = has_rex_section(f); }    /* (the copy of a moment ago, loaded by another process) */
    ldr_trace("REXLDR: the file is open, prepared copy", r ? f : path, (DWORD)r, GetLastError());
    return r;
}
/* ---- every DLL of a program its own address ---------------------------------
 * Linkers give every DLL the same one (10000000h).  Before Windows Vista the
 * loader then changes the DLL's code in each process that loads it, and what
 * it changes is no longer shared, neither with the file nor with the other
 * processes.  Measured on NT 3.1 with Firefox 115 from Mozilla's installer on
 * 384 MB: a second process needed 27 s for XUL.DLL (115 MB) alone, longer than
 * Firefox waits for it.  REXSETUP has always given the DLLs of a package an
 * address each (rexsetup.c, the measurements there); this is the same for
 * programs that come through their own installer: a DLL that asks for one of
 * the linkers' standard addresses is moved while it is patched.  From 3C000000h
 * down, as in REXSETUP - in the order in which they are prepared.
 * REXBASE.INI in the _REX folder of the program's uppermost prepared folder
 * lists address and size of each; a DLL prepared again keeps its place.
 * The DLLs of RetroExtender's own folder (REXDW.DLL and what it needs) are
 * loaded into any program: they have the range above, where REXSHIM.DLL and
 * its neighbours are linked to (build.sh: 3C000000h to 3C6FFFFFh). */
#define PB_TOP     0x3C000000UL
#define PB_BOTTOM  0x12000000UL
#define PB_OTOP    0x40000000UL
#define PB_OBOTTOM 0x3C700000UL
static const char *pb_hex(const char *q, unsigned long *v)
{
    for (*v = 0; (*q >= '0' && *q <= '9') || (*q >= 'A' && *q <= 'F'); q++) *v = *v * 16 + (unsigned long)(*q <= '9' ? *q - '0' : *q - 'A' + 10);
    return q;
}
/* the next line NAME=BASE,SIZE of the list; NULL at its end */
static const char *pb_line(const char *q, const char **nm, int *nl, unsigned long *b, unsigned long *z)
{
    for (; *q; ) {
        const char *l = q, *e = NULL;
        for (; *q && *q != '\r' && *q != '\n'; q++) if (*q == '=') e = q;
        while (*q == '\r' || *q == '\n') q++;
        if (!e || *l == ';' || *l == '[') continue;
        *nm = l; *nl = (int)(e - l); e = pb_hex(e + 1, b);
        if (*e != ',' || (pb_hex(e + 1, z), !*z)) continue;
        return q;
    }
    return NULL;
}
static unsigned long prep_base(const char *file, const char *path, const char *dir, const char *instdir)
{
    char ini[MAX_PATH], top[MAX_PATH], t[MAX_PATH], t2[MAX_PATH], line[MAX_PATH + 40], *txt = NULL; const char *rel, *q, *nm;
    unsigned long base, size, need, at, b, z, same = 0, samez = 0, hi = PB_TOP, lo = PB_BOTTOM; int fl, i, nl, hit, dll, own = !rex_stricmp(dir, instdir); HANDLE h; DWORD n = 0, sz = 0;
    if (LOBYTE(LOWORD(GetVersion())) >= 6) return 0;                     /* (moved once for all processes there) */
    if (rexpe_span(file, &base, &size, &fl) != REXPE_OK || (fl & REXPE_SPAN_64) || !(fl & REXPE_SPAN_X86) || !size || rexpe_managed(file)) return 0;
    dll = (fl & REXPE_SPAN_DLL) != 0;
    if (own) { hi = PB_OTOP; lo = PB_OBOTTOM; }
    rex_strlcpy(top, dir, MAX_PATH);                                     /* a plug-in's folder: the program's list */
    rex_strlcpy(t, dir, MAX_PATH);
    for (i = 0; i < (own ? 1 : 5); i++) {
        rex_path_join(t, "_REX", t2, MAX_PATH); rex_path_join(t2, "REXBASE.INI", ini, MAX_PATH);
        if (GetFileAttributesA(ini) != 0xFFFFFFFF) { rex_strlcpy(top, t, MAX_PATH); break; }
        rex_dirname(t, t2, MAX_PATH);
        if (lstrlenA(t2) <= 3 || !rex_stricmp(t, t2)) break;
        rex_strlcpy(t, t2, MAX_PATH);
    }
    rex_path_join(top, "_REX", t2, MAX_PATH); rex_path_join(t2, "REXBASE.INI", ini, MAX_PATH);
    rel = path + lstrlenA(top);
    while (*rel == '\\') rel++;
    h = CreateFileA(ini, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) { sz = GetFileSize(h, NULL); if (sz > 0x40000) sz = 0x40000; }
    txt = (char *)malloc(sz + 1);
    if (!txt) { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); return 0; }
    if (h != INVALID_HANDLE_VALUE) { if (!ReadFile(h, txt, sz, &n, NULL)) n = 0; CloseHandle(h); }
    txt[n] = 0;
    need = (size + (size >> 7) + 0x2FFFFUL) & ~0xFFFFUL;                /* (with room for REX's section) */
    for (q = txt; (q = pb_line(q, &nm, &nl, &b, &z)) != NULL; )
        if (nl == lstrlenA(rel) && !rexl_strnicmp(nm, rel, nl)) { same = b; samez = z; }
    if (same && samez >= need && (!own || same >= PB_OBOTTOM)) { free(txt); return dll && same != base ? same : 0; }          /* its place from before */
    at = base & ~0xFFFFUL;
    if (dll && (fl & REXPE_SPAN_MOVABLE)) {
        /* its own address when its maker chose one and it is free, else the first room from the top */
        hit = base == 0x10000000UL || base == 0x11000000UL || base < 0x01000000UL || (own && base < PB_TOP);
        for (q = txt; !hit && (q = pb_line(q, &nm, &nl, &b, &z)) != NULL; ) if (at < b + z && b < at + need) hit = 1;
        if (hit) {
            at = hi - need;
            do {
                hit = 0;
                for (q = txt; (q = pb_line(q, &nm, &nl, &b, &z)) != NULL; )
                    if (at < b + z && b < at + need) { if (b < need + lo) { free(txt); return 0; } at = b - need; hit = 1; }
            } while (hit);
        }
        if (at < lo && at != base) { free(txt); return 0; }
    }
    free(txt);
    CreateDirectoryA(t2, NULL);
    h = CreateFileA(ini, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (!n) { static const char hd[] = "; RetroExtender: the load address of each prepared file (address,size)\r\n[bases]\r\n"; WriteFile(h, hd, sizeof hd - 1, &sz, NULL); }
    else SetFilePointer(h, 0, NULL, FILE_END);
    wsprintfA(line, "%s=%08lX,%08lX\r\n", rel, at, need);
    WriteFile(h, line, lstrlenA(line), &sz, NULL);
    CloseHandle(h);
    return at != base ? at : 0;
}
/* ---- a folder that cannot be written (rexcd.h) ---- */
static int prep_locked(const char *instdir, const char *arg);
/* The program was deleted while it was being prepared (an uninstaller that clears the folder at that moment; Chrome's helper):
 * REX's own files beside it go too, when nothing else is in the folder any more. */
static void gone_meanwhile(const char *dir, const char *bdir)
{
    char p[MAX_PATH], b[MAX_PATH]; WIN32_FIND_DATAA fd; HANDLE h; int pass, n;
    for (pass = 0; pass < 2; pass++) {
        rex_path_join(dir, "*.*", p, MAX_PATH); h = FindFirstFileA(p, &fd); if (h == INVALID_HANDLE_VALUE) return;
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (fd.cFileName[0] != '.' && rex_stricmp(fd.cFileName, "_REX")) { FindClose(h); return; } continue; }
            rex_path_join(dir, fd.cFileName, p, MAX_PATH); rex_path_join(bdir, fd.cFileName, b, MAX_PATH); n = lstrlenA(fd.cFileName);
            if (!pass && !(n > 4 && !rex_stricmp(fd.cFileName + n - 4, REX_PROFILE_EXT)) && rex_stricmp(fd.cFileName, "REXSHIM.DLL") && rex_stricmp(fd.cFileName, "REXCORE.DLL") && rex_stricmp(fd.cFileName, "REXUNI.DLL") && (GetFileAttributesA(b) != 0xFFFFFFFFUL || !has_rex_section(p))) { FindClose(h); return; }
            if (pass) DeleteFileA(p);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    rex_path_join(bdir, "REXBASE.INI", b, MAX_PATH); DeleteFileA(b); RemoveDirectoryA(bdir);
    ldr_trace("REXLDR: the program is gone, so are RetroExtender's files beside it", dir, 0, 0);
}
#include "rexboot.h"
static const char *other_machine(const char *f);         /* "x64" ...: not for this Windows */
/* what is free on a file's drive, in megabytes (-1: not known) */
static long room_mb(const char *path)
{
    char t[4]; DWORD a, b, c, e;
    if (!path[0] || path[1] != ':') return -1;
    t[0] = path[0]; lstrcpyA(t + 1, ":\\");
    if (!GetDiskFreeSpaceA(t, &a, &b, &c, &e)) return -1;
    return (long)((double)a * b * c / 1048576.0);
}
/* The folder for temporary files is on a drive without room, another one has it: set-up programs unpack themselves there and put what
 * they fetch there (Google's on a tester's NT 3.51: the system drive full, the set-up on a second one - "UNPACKING_FAILED", or a part
 * that could not be prepared any more: "%1 is not a valid Windows NT application").  This program and those it starts get a folder on
 * the drive with room: the program's own, else the first.  Only when the profile names none (data_env, a person's Env=). */
static void temp_room(const char *exe, rex_ini *ini)
{
    char t[MAX_PATH], d[MAX_PATH], r[4]; const char *env = ini ? rex_ini_get(ini, REX_PROFILE_SECTION, "Env", "") : ""; long have, need; int i; DWORD n;
    if (env && strstr(env, "TEMP=")) return;
    n = GetTempPathA(MAX_PATH, t); if (!n || n >= MAX_PATH || t[1] != ':' || (have = room_mb(t)) < 0) return;
    need = (long)(rm_kb(exe) / 256); need = 48 + (need > 600 ? 600 : need);        /* four times the program */
    if (have >= need) return;
    for (i = 0; i <= 24; i++) {
        if (i && exe[1] == ':' && ((exe[0] ^ ('B' + i)) & ~32) == 0) continue;
        r[0] = i ? (char)('B' + i) : exe[0]; lstrcpyA(r + 1, ":\\"); if ((!i && exe[1] != ':') || ((r[0] ^ t[0]) & ~32) == 0) continue;
        if (GetDriveTypeA(r) != DRIVE_FIXED || volatile_drive((char)(r[0] & ~32)) || room_mb(r) < need) continue;
        wsprintfA(d, "%c:\\REXDATA", r[0]); CreateDirectoryA(d, NULL); lstrcatA(d, "\\TEMP"); CreateDirectoryA(d, NULL);
        n = GetFileAttributesA(d); if (n == 0xFFFFFFFFUL || !(n & FILE_ATTRIBUTE_DIRECTORY)) continue;
        SetEnvironmentVariableA("TEMP", d); SetEnvironmentVariableA("TMP", d);
        ldr_trace("REXLDR: no room for temporary files there, another drive has it", d, (DWORD)have, (DWORD)room_mb(r));
        return;
    }
    ldr_trace("REXLDR: little room for temporary files, and no other drive has more", t, (DWORD)have, (DWORD)need);
}
static int ro_folder(const char *dir, const char *instdir)
{
    char t[MAX_PATH]; HANDLE h; DWORD e; long have;
    if (dir[0] && dir[1] == ':') { t[0] = dir[0]; lstrcpyA(t + 1, ":\\"); if (GetDriveTypeA(t) == DRIVE_CDROM) return 1; }
    rex_path_join(dir, "REXSHIM.DLL", t, MAX_PATH);
    if (GetFileAttributesA(t) != 0xFFFFFFFFUL) return 0;
    /* it can be written, but the runtime would not fit in there (a floppy disk: "The dynamic link library REXCORE.DLL
     * could not be found"), and RetroExtender's own drive has the room */
    have = room_mb(dir);
    if (have >= 0 && have < 24 && room_mb(instdir) > have + 24) return 1;
    rex_path_join(dir, "_REX", t, MAX_PATH);
    if (GetFileAttributesA(t) != 0xFFFFFFFFUL) return 0;
    rex_path_join(dir, "REXRW.TMP", t, MAX_PATH);
    h = CreateFileA(t, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); DeleteFileA(t); return 0; }
    e = GetLastError();
    return e == ERROR_DISK_FULL || e == ERROR_HANDLE_DISK_FULL || e == ERROR_WRITE_PROTECT || e == ERROR_ACCESS_DENIED || e == ERROR_NETWORK_ACCESS_DENIED;
}
/* A file somebody keeps open to have it deleted when he closes it (FILE_FLAG_DELETE_ON_CLOSE): it can be read with
 * FILE_SHARE_DELETE only, and neither written nor renamed.  InstallShield 6's starter makes its copy <TEMP>\Set?.tmp that way
 * and starts it (measured on NT 4.0: "cannot open input", and the uninstaller ended without a word). */
static int held(const char *path)
{
    HANDLE h; DWORD e;
    if (GetVersion() & 0x80000000UL) return 0;
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return 0; }
    e = GetLastError(); if (e != ERROR_SHARING_VIOLATION) return 0;
    h = CreateFileA(path, GENERIC_READ, 7 /* FILE_SHARE_DELETE too */, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    CloseHandle(h); return 1;
}
/* the prepared copies of such files that are gone meanwhile */
static void held_old(const char *dir, const char *cd)
{
    char pat[MAX_PATH], f[MAX_PATH], b[MAX_PATH]; WIN32_FIND_DATAA fd; HANDLE h;
    rex_path_join(cd, "*.tmp", pat, MAX_PATH); h = FindFirstFileA(pat, &fd); if (h == INVALID_HANDLE_VALUE) return;
    do {
        rex_path_join(dir, fd.cFileName, f, MAX_PATH); if (GetFileAttributesA(f) != 0xFFFFFFFFUL) continue;
        rex_path_join(cd, fd.cFileName, f, MAX_PATH); if (!DeleteFileA(f)) continue;             /* (it runs) */
        rex_path_join(cd, "_REX", b, MAX_PATH); rex_path_join(b, fd.cFileName, f, MAX_PATH); DeleteFileA(f);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}
/* a program's image without the data behind it (a setup program's archive, up
 * to a whole CD of it): that is read from the original (REXCORE).  1: copied */
static int copy_image(const char *from, const char *to)
{
    static BYTE b[16384]; HANDLE f, t; DWORD n = 0, w, end = 0, pe, all, k; FILETIME ft; int ok = 0;
    SetFileAttributesA(to, FILE_ATTRIBUTE_NORMAL);
    if (rexpe_is_dll(from) == 1) { ok = CopyFileA(from, to, FALSE); SetFileAttributesA(to, FILE_ATTRIBUTE_NORMAL); return ok; }
    f = CreateFileA(from, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE && held(from)) f = CreateFileA(from, GENERIC_READ, 7, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    all = GetFileSize(f, NULL);
    if (ReadFile(f, b, 4096, &n, NULL) && n > 0x40 && b[0] == 'M' && b[1] == 'Z' && (pe = *(DWORD *)(b + 0x3C)) + 24 < n && !memcmp(b + pe, "PE\0\0", 4)) {
        unsigned ns = *(unsigned short *)(b + pe + 6), oh = *(unsigned short *)(b + pe + 20), i;
        for (i = 0; i < ns && pe + 24 + oh + 40 * (i + 1) <= n; i++) { k = *(DWORD *)(b + pe + 24 + oh + 40 * i + 16) + *(DWORD *)(b + pe + 24 + oh + 40 * i + 20); if (*(DWORD *)(b + pe + 24 + oh + 40 * i + 16) && k > end) end = k; }
        if (i < ns) end = 0;
    }
    if (!end || end > all || all - end < 0x100000UL) end = all;
    SetFilePointer(f, 0, NULL, FILE_BEGIN);
    t = CreateFileA(to, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (t != INVALID_HANDLE_VALUE) {
        for (ok = 1; ok && end; end -= n) { k = end > sizeof b ? (DWORD)sizeof b : end; ok = ReadFile(f, b, k, &n, NULL) && n == k && WriteFile(t, b, n, &w, NULL) && w == n; if (!ok) break; }
        if (ok && GetFileTime(f, NULL, NULL, &ft)) SetFileTime(t, NULL, NULL, &ft);
        CloseHandle(t); if (!ok) DeleteFileA(to);
    }
    CloseHandle(f);
    return ok;
}
static int file_time(const char *f, FILETIME *t) { WIN32_FIND_DATAA d; HANDLE h = FindFirstFileA(f, &d); if (h == INVALID_HANDLE_VALUE) return 0; FindClose(h); *t = d.ftLastWriteTime; return 1; }
/* the file, and the DLLs of its folder that it is bound to */
static int cd_copy(const char *path, const char *cd, int deep)
{
    static char seen[64][40]; static int nseen; char to[MAX_PATH], bk[MAX_PATH], dir[MAX_PATH], dep[MAX_PATH], *im, *q; const char *b = rex_basename(path); FILETIME a, o; int i, ok = 0;
    if (!deep) nseen = 0;
    for (i = 0; i < nseen; i++) if (!rex_stricmp(seen[i], b)) return 1;
    if (nseen < 64) rex_strlcpy(seen[nseen++], b, 40);
    rex_path_join(cd, b, to, MAX_PATH); rex_path_join(cd, "_REX", dir, MAX_PATH); rex_path_join(dir, b, bk, MAX_PATH);
    if (file_time(path, &a) && GetFileAttributesA(to) != 0xFFFFFFFFUL && file_time(has_rex_section(to) ? bk : to, &o)) {      /* there: of the same day and hour? */
        LONG c = CompareFileTime(&a, &o); ok = !c;
        if (c) { FILETIME lo = c < 0 ? a : o, hi = c < 0 ? o : a; ok = hi.dwHighDateTime == lo.dwHighDateTime && hi.dwLowDateTime - lo.dwLowDateTime <= 20000000UL; }   /* (FAT keeps two seconds) */
    }
    if (!ok) { SetFileAttributesA(bk, FILE_ATTRIBUTE_NORMAL); DeleteFileA(bk); ok = copy_image(path, to); ldr_trace(ok ? "REXLDR: copy of a file that cannot be prepared where it is" : "REXLDR: no copy", to, GetLastError(), 0); }
    rex_dirname(path, dir, MAX_PATH);
    im = ok && deep < 6 ? rexpe_import_dlls(path) : NULL;
    for (q = im; q && *q; q += lstrlenA(q) + 1) { rex_path_join(dir, q, dep, MAX_PATH); if (GetFileAttributesA(dep) != 0xFFFFFFFFUL && !rex_runtime(dep)) cd_copy(dep, cd, deep + 1); }
    free(im);
    return ok;
}
/* 5: prepared as a copy (REXCORE finds it by rexcd_dir), 1: nothing to prepare, 2: failed */
static int prep_cd(const char *instdir, const char *path, const char *dir)
{
    char cd[MAX_PATH], f[MAX_PATH], h2[MAX_PATH]; HANDLE h; DWORD n; int r;
    rex_path_join(instdir, "CD", cd, MAX_PATH); CreateDirectoryA(cd, NULL);
    if (!rexcd_dir(path, instdir, cd)) return 2;
    CreateDirectoryA(cd, NULL);
    rex_path_join(cd, "HOME.TXT", f, MAX_PATH);
    if (GetFileAttributesA(f) == 0xFFFFFFFFUL) {
        rex_strlcpy(h2, dir, MAX_PATH); n = (DWORD)lstrlenA(h2); if (n && h2[n - 1] != '\\' && n < MAX_PATH - 1) { h2[n++] = '\\'; h2[n] = 0; }
        h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE) { ldr_trace("REXLDR: no folder for the copy", cd, GetLastError(), 0); return 2; }
        WriteFile(h, h2, n, &n, NULL); CloseHandle(h);
    }
    if (held(path)) held_old(dir, cd);
    if (!cd_copy(path, cd, 0)) return 2;
    rex_path_join(cd, rex_basename(path), f, MAX_PATH);
    r = prep_locked(instdir, f);
    ldr_trace("REXLDR: the prepared copy of a file that cannot be written", f, (DWORD)r, 0);
    return r > 1 ? 2 : has_rex_section(f) || (rexpe_managed(f) == 1 && !r) ? 5 : 1;
}
/* The Explorer of Windows 95 / 98 starts a program under its short name (C:\CDI\DISKIN~1.EXE), everybody else under its
 * long one.  The original in _REX and the profile are named after the program: with two names it had two profiles, and the
 * original was not found under the other name, so that a newer RetroExtender never prepared the program again
 * (CrystalDiskInfo on Windows 98).  Here the last part of a path becomes the long name; alt: its short name, or "". */
static void long_name(char *path, char *alt)
{
    WIN32_FIND_DATAA d; HANDLE h; char p[MAX_PATH]; int n;
    if (alt) alt[0] = 0;
    if (strchr(path, '*') || strchr(path, '?') || (h = FindFirstFileA(path, &d)) == INVALID_HANDLE_VALUE) return;
    FindClose(h);
    n = (int)(rex_basename(path) - path);
    if (!d.cAlternateFileName[0] || !rex_stricmp(d.cAlternateFileName, d.cFileName) || strchr(d.cFileName, '?') || n + lstrlenA(d.cFileName) >= MAX_PATH) return;
    if (alt) rex_strlcpy(alt, d.cAlternateFileName, 14);
    if (!rex_stricmp(path + n, d.cFileName)) return;
    memcpy(p, path, (size_t)n); lstrcpyA(p + n, d.cFileName);
    if (GetFileAttributesA(p) != 0xFFFFFFFFUL) lstrcpyA(path, p);
}
/* Until the program is over.  The system's OLE and shell may have made a hidden window in this thread (OleMainThreadWndClass on
 * NT 4.0), and one window nobody fetches messages for stops every DDE broadcast: the 16-bit SETUP.EXE of an InstallShield 5
 * set-up never came to its first window, nor did Explorer start anything, as long as REXLDR waited for the program that had
 * started it (measured on NT 4.0 with the camera programs in Inside Out Networks' USB package). */
void rexldr_wait(HANDLE h)
{
    MSG m;
    for (;;) {
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
        if (MsgWaitForMultipleObjects(1, &h, FALSE, INFINITE, QS_ALLINPUT) != WAIT_OBJECT_0 + 1) return;
    }
}
/* a DOS or 16-bit Windows program: nothing in it to prepare */
static int old_exe(const char *path)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); BYTE d[64]; DWORD got = 0, pe = 0; int r = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, d, 64, &got, NULL) && got == 64 && d[0] == 'M' && d[1] == 'Z') {
        LONG at = *(LONG *)(d + 0x3C); got = 0;
        r = at < 64 || SetFilePointer(h, at, NULL, FILE_BEGIN) != (DWORD)at || !ReadFile(h, &pe, 4, &got, NULL) || got != 4 || pe != 0x4550;
    }
    CloseHandle(h);
    return r;
}
static int prep_locked(const char *instdir, const char *arg)
{
    char path[MAX_PATH], dir[MAX_PATH], base[MAX_PATH], bdir[MAX_PATH], backup[MAX_PATH], tmp[MAX_PATH], thin[MAX_PATH];
    char prof[MAX_PATH], app[MAX_PATH], err[200], busy[MAX_PATH], alt[14], *fp;
    rex_tier_t tier = rex_detect_tier();
    int rc, is9x = (GetVersion() & 0x80000000UL) != 0, renew = 0, again = 0, bare = 0;

    if (!GetFullPathNameA(arg, MAX_PATH, path, &fp)) return 2;
    if (GetFileAttributesA(path) == 0xFFFFFFFF) return 2;
    long_name(path, alt);
    if (rexl_windows_file(path)) return 3;
    /* (its folder got the whole runtime before that was noticed) */
    if (old_exe(path)) { ldr_trace("REXLDR: a 16-bit program, as it is", path, 0, 0); return 2; }
    rex_dirname(path, dir, MAX_PATH);
    update_wait(dir);
    if (!rex_stricmp(rex_basename(dir), "_REX")) {
        /* the original of a file prepared before, met by a program that looks
         * through every folder: never prepared itself, there would be no end
         * to it (on NT 3.x REXSHIM does not show it such folders) */
        char up[MAX_PATH], q[MAX_PATH];
        rex_dirname(dir, up, MAX_PATH); rex_path_join(up, rex_basename(path), q, MAX_PATH);
        if (GetFileAttributesA(q) != 0xFFFFFFFF) return 1;
    }
    if (other_machine(path)) {                       /* a program or DLL this Windows cannot run at all, 64-bit ones on a 32-bit system: */
        char o[MAX_PATH];                            /* never touched - and put right where an older RetroExtender did prepare it (Steam found its */
        rex_path_join(dir, "_REX", o, MAX_PATH); rex_path_join(o, rex_basename(path), backup, MAX_PATH);       /* gldriverquery64.exe changed and loaded everything again) */
        if (has_rex_section(path) && GetFileAttributesA(backup) != 0xFFFFFFFFUL && !has_rex_section(backup) && other_machine(backup) && CopyFileA(backup, path, FALSE)) { DeleteFileA(backup); ldr_trace("REXLDR: not for this machine, as it was again", path, 0, 0); }
        return 1;
    }
    if (rexpe_is_dll(path) != 1) SetEnvironmentVariableA("REX_PROGDIR", dir);      /* a program: its own folder is the one, for its DLLs too */
    if (GetEnvironmentVariableA("REX_PROGDIR", g_pdir, MAX_PATH - 16) >= MAX_PATH - 16 || !rex_stricmp(g_pdir, instdir)) g_pdir[0] = 0;
    if (!under_dir(dir, instdir) && !rex_runtime(path) && (ro_folder(dir, instdir) || held(path))) return prep_cd(instdir, path, dir);
    if (rexpe_managed(path) == 1) {
        int ma, mi, ch = 0, mc = 0;
        if (rexpe_is_dll(path) == 1) return 1;       /* the CLR reads these itself */
        rexh_subsys_max(&ma, &mi);
        rexpe_lower_subsystem(path, ma, mi, &ch);
        mc = prep_mscoree(instdir, dir, tier, is9x);
        ldr_trace("REXLDR .NET program", path, (DWORD)ch, (DWORD)mc);
        rex_replace_ext(path, REX_PROFILE_EXT, prof, MAX_PATH);
        if (no_profile(prof)) make_profile(instdir, path, prof, tier);
        return ch ? 0 : 1;
    }
    if (!rexpe_is_dll(path)) { rex_replace_ext(path, REX_PROFILE_EXT, prof, MAX_PATH); if (GetFileAttributesA(prof) != 0xFFFFFFFF) old_mode(instdir, path, prof); }
    if (rex_runtime(path)) {                         /* only kept up to date */
        if (rex_stricmp(dir, instdir)) deploy(instdir, dir, rex_basename(path));
        return 1;
    }
    rex_strlcpy(base, rex_basename(path), MAX_PATH);
    rex_path_join(dir, "_REX", bdir, MAX_PATH);
    rex_path_join(bdir, base, backup, MAX_PATH);
    if (alt[0] && GetFileAttributesA(backup) == 0xFFFFFFFFUL) {                     /* prepared under its short name once */
        /* (really named so: "GLDRIV~1.EXE" in _REX can be the short name the system gave to the original of another program,
         * gldriverquery64.exe - that one became gldriverquery.exe's, and both were wrong: Steam on XP) */
        WIN32_FIND_DATAA sd; HANDLE sh;
        rex_path_join(bdir, alt, busy, MAX_PATH);
        sh = FindFirstFileA(busy, &sd); if (sh != INVALID_HANDLE_VALUE) FindClose(sh);
        if (sh != INVALID_HANDLE_VALUE && !rex_stricmp(sd.cFileName, alt) && MoveFileA(busy, backup)) ldr_trace("REXLDR: the original gets its long name", backup, 0, 0);
    }
    rexl_mark83(backup, "UP", busy, MAX_PATH);
    if (busy[0] && GetFileAttributesA(busy) != 0xFFFFFFFFUL && GetFileAttributesA(backup) != 0xFFFFFFFFUL) {
        /* a renewal in place (below) did not come to its end */
        if (restore_orig(backup, path, bdir)) { DeleteFileA(busy); ldr_trace("REXLDR: renewal was cut off, starts again", path, 0, 0); }
    }
    if (busy[0] && has_rex_section(path) && GetFileAttributesA(backup) != 0xFFFFFFFFUL && (!tier_same(backup, tier) || older_than_shim(path, instdir)) &&
        ((again = !is9x && tier_same(backup, tier) && file_size(path) >= AGAIN_MIN && rexpe_can_again(path, backup, prep_base(backup, path, dir, instdir))) != 0 || same_tail(backup, path))) {
        HANDLE h;
        SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        h = CreateFileA(path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);        /* (not while it runs) */
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
            h = CreateFileA(busy, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); renew = 1; ldr_trace(again ? "REXLDR prepares again (only what changes)" : "REXLDR prepares again (in place)", path, 0, 0); }
        }
    }
    if (renew) ;
    else if (has_rex_section(path) && !tier_same(backup, tier) && GetFileAttributesA(backup) != 0xFFFFFFFF) {
        /* prepared on another system (a disk two Windows versions share):
         * the imports were redirected for that system's DLLs - the original
         * comes back and is prepared for this one */
        if (restore_orig(backup, path, bdir)) { ldr_trace("REXLDR prepares again for this system", path, (DWORD)tier, 0); g_othersys = 1; }
    }
    if (!renew && has_rex_section(path) && GetFileAttributesA(backup) != 0xFFFFFFFF && older_than_shim(path, instdir)) {
        /* prepared by an older RetroExtender: functions REXSHIM has taken over
         * since (NtLoadDriver, for Process Explorer's driver) reach the program
         * only if its imports are redirected again - from the original */
        if (restore_orig(backup, path, bdir)) ldr_trace("REXLDR prepares again (older REX)", path, 0, 0);
        else ldr_trace("REXLDR cannot prepare again (older REX)", path, GetLastError(), 0);
    }
    if (!renew && has_rex_section(path)) {
        char *im = rexpe_import_dlls(path); int none = !im || !*im;
        free(im);
        if (none) return 1;                      /* (resources only: nothing beside it) */
        /* prepared before: the runtime beside it follows REX's own (an update of RetroExtender) */
        deploy(instdir, dir, "REXSHIM.DLL");
        deploy(instdir, dir, "REXCORE.DLL");
        if (is9x) deploy(instdir, dir, "REXUNI.DLL");
        /* (copies of an older REX are renewed.  A prepared program that was copied to another folder, without _REX and the DLLs, gets them
         * anew: measured on NT 3.1, "ole32.dll could not be found") */
        if (rex_stricmp(dir, instdir)) deploy_rosrt(instdir, dir, tier, is9x, GetFileAttributesA(backup) == 0xFFFFFFFF ? path : NULL);
        if (g_full) {                            /* its runtime is missing and does not fit: such a program says "REXSHIM.DLL could not be found" */
            if (GetFileAttributesA(backup) != 0xFFFFFFFFUL) rm_add(RM_PUT, path, backup, 0);
            return 2;
        }
        prep_deps(instdir, path, path, dir);     /* (a preparation that was cut short is completed) */
        return g_full ? 2 : 1;
    }
    rex_strlcpy(base, rex_basename(path), MAX_PATH);
    rex_path_join(dir, "_REX", bdir, MAX_PATH);
    CreateDirectoryA(bdir, NULL);
    rex_path_join(bdir, base, backup, MAX_PATH);
    /* the patched file is built beside the original under another name and
     * takes its place at the very end, when everything it needs is there */
    {
        char b2[MAX_PATH];
        rex_path_join(bdir, base, b2, MAX_PATH);
        rexl_mark83(b2, "NW", tmp, MAX_PATH);
        if (!tmp[0]) return 2;
    }
again:
    DeleteFileA(tmp);
    if (renew) rex_strlcpy(tmp, path, MAX_PATH);              /* (image and section are written over the old ones) */
    /* first: the patch repoints imports at aliases.  (Not for a file of
     * RetroExtender's own folder - REXDW.DLL, REXNET.DLL, bound on first use.) */
    if (rex_stricmp(dir, instdir)) { deploy_rosrt(instdir, dir, tier, is9x, renew ? backup : path); deploy_vcrt(instdir, dir, renew ? backup : path, 0); deploy_sxs(dir, renew ? backup : path); }
    known_app(instdir, dir, rexpe_is_dll(path) ? NULL : path, app);
    /* fs:[30h] is the PEB on Windows NT; on 9x it is another structure, and a
     * program that reads it gets REXCORE's stand-in (a description may say no) */
    { char pf[8]; known_get(app, "PebFix", pf, sizeof pf); g_nopeb = pf[0] == '0'; }
    rexpe_set_keeptail(renew); rexpe_set_again(renew && again);
    {   unsigned long nb = prep_base(renew ? backup : path, path, dir, instdir);
        if (nb) ldr_trace("REXLDR: address of its own", path, nb, 0);
        rexpe_set_base(nb);
        /* the largest image of the kernels before Windows XP (rexpe.c pe_slim; read in NT 3.1's) */
        { DWORD v = GetVersion(); rexpe_set_maximage(!(v & 0x80000000UL) && (LOBYTE(LOWORD(v)) < 5 || (LOBYTE(LOWORD(v)) == 5 && !HIBYTE(LOWORD(v)))) ? 0x10000000UL : 0); }
    }
    /* a program too large for this kernel because of its resources: without the large ones, which stay in the original (rexpe_thin) */
    thin[0] = 0;
    if (!is9x && !rexpe_is_dll(path)) {
        DWORD v = GetVersion(); char b2[MAX_PATH];
        rex_path_join(bdir, base, b2, MAX_PATH); rexl_mark83(b2, "TH", thin, MAX_PATH);
        if (thin[0] && (LOBYTE(LOWORD(v)) < 5 || (LOBYTE(LOWORD(v)) == 5 && !HIBYTE(LOWORD(v)))) && rexpe_thin(renew ? backup : path, thin, 0x10000000UL)) {
            ldr_trace("REXLDR: larger than this Windows takes - the large resources stay in the original", path, 0, 0);
            rexpe_set_keeptail(0); rexpe_set_again(0);
        } else { if (thin[0]) DeleteFileA(thin); thin[0] = 0; }
    }
    rc = patch_one(thin[0] ? thin : renew ? backup : path, tmp, g_prep_ini, instdir, dir, g_prep_force, g_prep_auto, g_prep_set ? g_prep_uni : is9x, tier, err, sizeof err);
    if (thin[0]) DeleteFileA(thin);
    g_nopeb = 0;
    rexpe_set_keeptail(0); rexpe_set_again(0); rexpe_set_base(0); rexpe_set_maximage(0);
    if (renew && rc != REXPE_OK) {                            /* the long way */
        char b2[MAX_PATH];
        ldr_trace("REXLDR: not in place", err, (DWORD)rc, 0);
        renew = 0;
        if (!restore_orig(backup, path, bdir)) return 2;
        DeleteFileA(busy);
        rex_path_join(bdir, base, b2, MAX_PATH); rexl_mark83(b2, "NW", tmp, MAX_PATH);
        goto again;
    }
    if (rc == REXPE_ERR_NOTFOUND || rc == REXPE_ERR_NOIMPORT) {
        /* no import to redirect, yet this system refuses the file as it is: a
         * program marked for a newer Windows, or a DLL of resources without a
         * relocation table (measured: OSETUPUI.DLL of Office 2007's setup -
         * ERROR_BAD_EXE_FORMAT on NT 3.1) */
        int ma, mi, ch = 0, f, r, dll = rexpe_is_dll(path);
        int fix = dll && (is9x || LOBYTE(LOWORD(GetVersion())) < 5) && rexpe_no_fixups(path);
        DeleteFileA(tmp);
        if ((fix || !dll || is9x) && CopyFileA(path, tmp, FALSE)) {
            SetFileAttributesA(tmp, FILE_ATTRIBUTE_NORMAL);
            f = rexf_fit(tmp, &r, &ma, &mi, &ch);
            if (r == REXPE_OK && (fix || ch || (f & (REXFIT_RESID | REXFIT_IAT)))) {
                r = rexpe_mark(tmp, path, fix);
                ldr_trace("REXLDR: made loadable, no imports to redirect", path, (DWORD)((ch << 16) | (fix << 8) | f), (DWORD)r);
                if (r == REXPE_OK || !fix) { rc = REXPE_OK; bare = 1; way_stamp(tmp); }
            }
        }
    }
    if (rc != REXPE_OK) {
        DeleteFileA(tmp);
        if (rc == REXPE_ERR_NOTFOUND || rc == REXPE_ERR_NOIMPORT) {
            /* nothing to prepare (an API-set forwarder has no imports at all):
             * a mark in _REX\ tells REXCORE not to ask again - every process
             * of a browser asked for its fourteen api-ms-win-crt DLLs, a
             * REXLDR start each (measured on NT 3.51: seconds per process) */
            char mark[MAX_PATH], b2[MAX_PATH]; HANDLE h;
            rex_path_join(bdir, base, b2, MAX_PATH);
            rexl_mark83(b2, "NP", mark, MAX_PATH);
            if (mark[0]) {
                h = CreateFileA(mark, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
                if (h != INVALID_HANDLE_VALUE) {
                    /* the time by hand: NT 3.1 leaves that of a file that was
                     * there and stays empty, and after an update of
                     * RetroExtender the old mark counted for nothing
                     * (measured: twelve REXLDR starts for each process of
                     * Firefox 115) */
                    SYSTEMTIME st; FILETIME ft;
                    GetSystemTime(&st); SystemTimeToFileTime(&st, &ft); SetFileTime(h, NULL, NULL, &ft);
                    CloseHandle(h);
                }
            }
            return 1;
        }
        if (g_full && !bare) {                       /* (no room: only counted, for the message) */
            deploy(instdir, dir, "REXSHIM.DLL"); deploy(instdir, dir, "REXCORE.DLL"); if (is9x) deploy(instdir, dir, "REXUNI.DLL");
        }
        ldr_trace("REXLDR could not prepare", path, (DWORD)rc, 0);
        ldr_trace(err, path, 0, 0);
        return 2;
    }
    if (!bare) {   /* program features that cannot work on this host, for programs that
         * arrive through their own installer (REXSETUP packages say the
         * same with Neuter= / NeuterMaxTier=, packages/FF115/REXPKG.INI):
         * Mozilla's DLL blocklist hooks ntdll!LdrLoadDll in a way NT 3.x's
         * loader cannot take - every LoadLibrary then failed with
         * ERROR_NOACCESS (measured: Firefox 115 from Mozilla's installer on
         * NT 3.1, delay load of USER32.dll, c06d007e, no window) */
        static const struct { const char *dll, *fn; int argbytes; rex_tier_t max; } NT[] = {
            { "mozglue.dll", "?DllBlocklist_Initialize@@YAXI@Z", 0, REX_TIER_NT35 },
        };
        int i;
        if (app[0]) known_neuter(app, tmp, base, tier);      /* the program's description says it */
        else for (i = 0; i < (int)(sizeof NT / sizeof NT[0]); i++)
            if (tier <= NT[i].max && !rex_stricmp(base, NT[i].dll))
                rexpe_neuter_export(tmp, NT[i].fn, NT[i].argbytes);
    }
    if (!bare) {
        deploy(instdir, dir, "REXSHIM.DLL");
        deploy(instdir, dir, "REXCORE.DLL");
        if (is9x) deploy(instdir, dir, "REXUNI.DLL");
        prep_deps(instdir, tmp, path, dir);      /* (of the patched file: API sets are ucrtbase there) */
    }
    if (!rexpe_is_dll(path)) {
        rex_replace_ext(path, REX_PROFILE_EXT, prof, MAX_PATH);
        if (GetFileAttributesA(prof) == 0xFFFFFFFF) {
            make_profile(instdir, path, prof, tier);
        }
    }
    if (g_full) {                                             /* a part of the runtime did not fit: the program stays as it is */
        if (renew) rm_add(RM_PUT, path, backup, 0); else DeleteFileA(tmp);
        ldr_trace("REXLDR: not enough room, not prepared", path, 0, 0);
        return 2;
    }
    to_disk(tmp);                                             /* (renew: path itself) */
    if (renew) { DeleteFileA(busy); tier_mark(backup, tier); return 0; }
    /* the original is kept, then the patched file takes its place */
    SetFileAttributesA(backup, FILE_ATTRIBUTE_NORMAL);
    rc = move_big(path, backup);
    if (rc ? !MoveFileA(tmp, path) : (!CopyFileA(path, backup, FALSE) || !replace_file(tmp, path))) {
        DWORD e = GetLastError();
        if (rc) MoveFileA(backup, path);
        /* RetroExtender's own folder: nobody but us writes there, and what is open is loaded somewhere.  It goes aside.  (Measured on NT 3.1: an update
         * left RXRPCRT4.DLL there as it is shipped, the prepared one in INUSE, and no x64 program started) */
        if (under_dir(path, instdir) && (!rc || CopyFileA(path, backup, FALSE)) && free_busy(path, bdir) && MoveFileA(tmp, path)) { tier_mark(backup, tier); return 0; }
        if ((e == ERROR_SHARING_VIOLATION || e == ERROR_LOCK_VIOLATION || e == ERROR_ACCESS_DENIED) && in_use(bdir, base, tmp, path)) return 4;
        DeleteFileA(tmp);
        ldr_trace("REXLDR could not put the prepared file in place", path, e, 0);
        if (!rc && (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) && GetFileAttributesA(path) == 0xFFFFFFFFUL) { gone_meanwhile(dir, bdir); return 2; }
        /* a program somebody keeps open: its prepared copy runs from RetroExtender's folder, as one on a CD (the set-up
         * of .NET 4.8 holds its SetupUtility.exe open from the check of its signature on, and then starts it) */
        return rexpe_is_dll(path) == 1 ? 2 : prep_cd(instdir, path, dir);
    }
    rm_add(RM_PUT, path, backup, 0);
    tier_mark(backup, tier);
    return 0;
}
/* One preparation at a time on the whole machine: a program's processes load
 * the same DLLs at the same moment (a browser's content processes at their
 * first start), and two of them preparing one file, or one loading it while
 * the other still wrote it, ended in a crashed process (measured: Firefox
 * started by its installer on NT 3.1 - "Gah. Your tab just crashed", while
 * the second start, with everything prepared, was fine). */
/* A large DLL that was not prepared because the drive is full: the program says something else then, or nothing
 * (Firefox 115 on a drive with 116 MB free: "Couldn't load XPCOM", its XUL.DLL has 112).  Said in plain words, once. */
static void say_full(const char *path)
{
    static int said; char rt[4], m[MAX_PATH + 200]; DWORD a, b, c, e, k, need; WIN32_FIND_DATAA fd; HANDLE h; DWORD err = GetLastError();
    if (said || path[1] != ':' || (h = FindFirstFileA(path, &fd)) == INVALID_HANDLE_VALUE) return;
    FindClose(h); rt[0] = path[0]; rt[1] = ':'; rt[2] = '\\'; rt[3] = 0;
    need = fd.nFileSizeLow / 1024 + 1024;
    if (GetDiskFreeSpaceA(rt, &a, &b, &c, &e) && a && b) {
        k = (DWORD)((double)a * b * c / 1024.0);
        if (k < need) {
            said = 1;
            wsprintfA(m, "There is not enough free space on drive %c: to prepare\n%s\nfor this version of Windows: %lu MB are free, %lu MB are needed.\n\nThe program cannot work without this file. Free some space and start it again.", rt[0], path, k / 1024, need / 1024 + 1);
            ldr_trace("REXLDR: drive full", path, k, need);
            MessageBoxA(NULL, m, "RetroExtender", MB_OK | MB_ICONSTOP | MB_SETFOREGROUND);
        }
    }
    SetLastError(err);
}
/* A set-up's copy of itself in a folder of its own that Windows deletes at its next start (NSIS' uninstaller: ~nsu1.tmp\Un.exe, marked
 * before it is started): what was put beside it goes then, too, and the folder.  It stayed, 5 MB for each. */
static void goes_with_it(const char *arg)
{
    char f[MAX_PATH], dir[MAX_PATH], d[MAX_PATH], p[MAX_PATH], t[MAX_PATH], u[MAX_PATH], *fp; WIN32_FIND_DATAA fd; HANDLE h; int pass, n;
    if (!GetFullPathNameA(arg, MAX_PATH, f, &fp) || !GetTempPathA(MAX_PATH, t) || !rexb_short(t, u) || !rexb_short(f, d)) return;
    n = lstrlenA(u); if (n < 4 || rexl_strnicmp(d, u, n)) return;
    rex_dirname(f, dir, MAX_PATH); if (lstrlenA(dir) <= 3 || !rexb_short(dir, d) || lstrlenA(d) <= n || !rexb_going(dir) || !rexb_going(f)) return;
    for (pass = 0; pass < 2; pass++) {
        rex_strlcpy(d, dir, MAX_PATH); if (pass) rex_path_join(dir, "_REX", d, MAX_PATH);
        rex_path_join(d, "*.*", p, MAX_PATH); h = FindFirstFileA(p, &fd); if (h == INVALID_HANDLE_VALUE) continue;
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            rex_path_join(d, fd.cFileName, p, MAX_PATH); n = lstrlenA(fd.cFileName);
            if (pass || has_rex_section(p) || (n > 4 && !rex_stricmp(fd.cFileName + n - 4, REX_PROFILE_EXT)) || !rex_stricmp(fd.cFileName, "REXSHIM.DLL") || !rex_stricmp(fd.cFileName, "REXCORE.DLL") || !rex_stricmp(fd.cFileName, "REXUNI.DLL")) if (!rexb_going(p)) rexb_delete(p);
        } while (FindNextFileA(h, &fd));
        FindClose(h); if (pass) rexb_delete(d);
    }
    rexb_delete(dir); ldr_trace("REXLDR: goes at the next start of Windows, with what is beside it", f, 0, 0);
}
/* nothing was prepared because the drive is full (rexroom.h) */
static void say_room(const char *path, char drive, DWORD need)
{
    char m[MAX_PATH + 420], root[4]; DWORD have; int dll = rexpe_is_dll(path) == 1;
    root[0] = drive; lstrcpyA(root + 1, ":\\"); have = rm_free(root);
    need += need / 16 + 1024; if (have != 0xFFFFFFFFUL && need <= have) need = have + 1024;
    ldr_trace("REXLDR: drive full", path, have, need);
    wsprintfA(m, "The drive %c: is full.\n\n%s\nmust be prepared for this version of Windows. This needs about %lu MB, and %lu MB are free.\n\n%s", drive, path, need / 1024 + 1, have / 1024,
        dll ? "The program that wants this file may not work without it. Free some space and start it again." : "The program was not changed. Free some space and start it again.");
#ifdef REX_CONSOLE
    { DWORD n; HANDLE h = GetStdHandle(STD_ERROR_HANDLE); WriteFile(h, m, (DWORD)lstrlenA(m), &n, NULL); WriteFile(h, "\r\n", 2, &n, NULL); }
#else
    rexg_end(); MessageBoxA(NULL, m, REX_NAME, MB_OK | MB_ICONSTOP | MB_SETFOREGROUND);
#endif
}
static int g_beside;                                       /* 1: REXLDR looks after its own parts, nobody waits for them */
static int prep_inplace(const char *instdir, const char *arg)
{
    HANDLE m = rexl_share_mutex("RetroExtenderPrepare"); int r; static int deep; DWORD need = 0; char drive = 0;
    if (m) WaitForSingleObject(m, 600000);
    deep++; r = prep_locked(instdir, arg); deep--;
    if (!deep) {
        if (g_full) {
            r = 2; need = rm_back(&drive);
            /* what is renewed beside a start (COM servers, the installer service) is no matter of the program, which goes on (NT 4.0: a
             * box about MSIEXEC.EXE, for a program on another drive).  A part that the program asks for is (REXNET.DLL, /PREP) */
            if (g_beside) { ldr_trace("REXLDR: drive full, renewed another time", arg, need, 0); need = 0; }
            else g_nofit = 1;
        }
        else while (g_rm) { rm_ent *e = g_rm; g_rm = e->next; free(e); }
    }
    if (!r) goes_with_it(arg);
    if (m) { ReleaseMutex(m); CloseHandle(m); }
    if (need) say_room(arg, drive, need); else if (r == 2 && !deep && !g_beside) say_full(arg);
    return r;
}

/* A prepared file this system refuses with error 193 although it is right:
 * NT made its image before the file was on the disk and keeps it (rexfresh.h).
 * 1: a fresh copy has its place, worth another try. */
static int fresh_copy(const char *path)
{
    char dir[MAX_PATH], bdir[MAX_PATH], b[MAX_PATH], tmp[MAX_PATH], old[MAX_PATH]; HANDLE m; int r = 0;
    if ((GetVersion() & 0x80000000UL) || !has_rex_section(path)) return 0;
    rex_dirname(path, dir, MAX_PATH); rex_path_join(dir, "_REX", bdir, MAX_PATH); rex_path_join(bdir, rex_basename(path), b, MAX_PATH);
    rexl_mark83(b, "NW", tmp, MAX_PATH); rexl_mark83(b, "OL", old, MAX_PATH);
    if (!tmp[0] || !old[0]) return 0;
    m = CreateMutexA(NULL, FALSE, "RetroExtenderPrepare");
    if (m) WaitForSingleObject(m, 600000);
    r = rexfr_renew(path, tmp, old);
    ldr_trace("REXLDR: refused with error 193, replaced by a fresh copy", path, (DWORD)r, r ? 0 : GetLastError());
    if (m) { ReleaseMutex(m); CloseHandle(m); }
    return r;
}

/* REXLDR /RT <name.dll>: a DLL of ROSRT\ a program asks for at run time and
 * neither has nor finds in the system (GDI+ delay-loads windowscodecs.dll for
 * every picture, a setup msi.dll).  Copying it and what it needs beside every
 * program that might is MBs each; it is put into RetroExtender's RT\ folder
 * once, prepared for this system, and REXCORE loads it from there
 * (rexcore.c rt_dll).  0: it is there. */
static int runtime_dll(const char *instdir, const char *name)
{
    char rdir[MAX_PATH], rini[MAX_PATH], rt[MAX_PATH], src[MAX_PATH], d[MAX_PATH]; const char *q; int r = 2; HANDLE m;
    for (q = name; *q; q++) if (*q == '\\' || *q == '/' || *q == ':') return 2;
    if (q == name || q - name >= 40) return 2;
    rex_path_join(instdir, "ROSRT", rdir, MAX_PATH);
    rex_path_join(rdir, "ROSRT.INI", rini, MAX_PATH);
    rosrt_file(rdir, rini, name, src);
    if (!ini_has("copy", name, rini) || GetFileAttributesA(src) == 0xFFFFFFFF) return 2;
    m = rexl_share_mutex("RetroExtenderPrepare");
    if (m) WaitForSingleObject(m, 600000);
    rex_path_join(instdir, "RT", rt, MAX_PATH);
    CreateDirectoryA(rt, NULL);
    rex_strlcpy(g_rt_want, name, sizeof g_rt_want);
    deploy_rosrt(instdir, rt, rex_detect_tier(), (GetVersion() & 0x80000000UL) != 0, src);
    deploy(instdir, rt, "REXSHIM.DLL");
    deploy(instdir, rt, "REXCORE.DLL");
    if (GetVersion() & 0x80000000UL) deploy(instdir, rt, "REXUNI.DLL");
    rosrt_name(rini, name, src, sizeof src);
    rex_path_join(rt, src, d, MAX_PATH);
    if (GetFileAttributesA(d) != 0xFFFFFFFF) r = 0;
    ldr_trace("REXLDR /RT", d, (DWORD)r, 0);
    if (m) { ReleaseMutex(m); CloseHandle(m); }
    return r;
}
/* ---- Control Panel applets of later systems on Windows NT 3.x ----
 * CONTROL.EXE, a program of the system, loads every *.CPL of the system
 * folder.  One that some product's setup put there for a later Windows gets a
 * stand-in, which only needs what NT 3.x has and starts the applet through
 * RetroExtender (src/cpl/rexcpl.c); the original goes to _REX\ beside it, as
 * with every prepared file.  See rexcpl.c for what was measured. */
#include "../cpl/rexcpl.h"
/* 0: for this system, or not to be read; 1: made for Windows 4.0 or later; 2: a stand-in */
static int cpl_kind(const char *f)
{
    HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); BYTE b[1024]; DWORD n = 0, pe; int r = 0; REXCPL_TAIL t;
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, b, sizeof b, &n, NULL) && n > 0x80 && b[0] == 'M' && b[1] == 'Z' && (pe = *(DWORD *)(b + 60)) + 24 + 52 <= n && pe < n && *(DWORD *)(b + pe) == 0x4550UL &&
        *(WORD *)(b + pe + 24 + 48) >= 4) r = 1;
    if (!r) { SetFilePointer(h, -(LONG)sizeof t, NULL, FILE_END); if (ReadFile(h, &t, sizeof t, &n, NULL) && n == sizeof t && t.magic == REXCPL_MAGIC) r = 2; }
    CloseHandle(h);
    return r;
}
static void cpl_standins(const char *instdir, const char *self)
{
    char sys[MAX_PATH], pat[MAX_PATH], f[MAX_PATH], rx[MAX_PATH], o[MAX_PATH], tmp[MAX_PATH], cmd[MAX_PATH * 5 + 40], todo[16][16]; WIN32_FIND_DATAA fd; HANDLE h, m; DWORD v = GetVersion(); int n = 0, i, nr = 0, outer;
    STARTUPINFOA si; PROCESS_INFORMATION pi;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || GetEnvironmentVariableA("REX_CPL", tmp, 4)) return;
    if (!GetSystemDirectoryA(sys, MAX_PATH)) return;
    rex_path_join(sys, "_REX", rx, MAX_PATH);
    rex_path_join(sys, "*.CPL", pat, MAX_PATH);
    h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do { rex_path_join(sys, fd.cFileName, f, MAX_PATH); if (n < 16 && lstrlenA(fd.cFileName) < 16 && cpl_kind(f) == 1) rex_strlcpy(todo[n++], fd.cFileName, 16); } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    rex_path_join(rx, "*.CPL", pat, MAX_PATH);                   /* the product was removed without RetroExtender */
    h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            rex_path_join(sys, fd.cFileName, f, MAX_PATH); rex_path_join(rx, fd.cFileName, o, MAX_PATH);
            if (GetFileAttributesA(f) == 0xFFFFFFFFUL) { SetFileAttributesA(o, FILE_ATTRIBUTE_NORMAL); DeleteFileA(o); nr++; }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
        if (nr) RemoveDirectoryA(rx);                            /* (stays when there is something in it) */
    }
    if (!n) return;
    m = rexl_share_mutex("RetroExtenderCpl");
    if (m) WaitForSingleObject(m, 600000);
    SetEnvironmentVariableA("REX_CPL", "1");
    outer = GetEnvironmentVariableA("REX_LDR", cmd, sizeof cmd) == 0;
    if (outer) SetEnvironmentVariableA("REX_LDR", self);         /* (so that the REXLDR below waits for its program) */
    CreateDirectoryA(rx, NULL); SetFileAttributesA(rx, FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN);
    for (i = 0; i < n; i++) {
        DWORD code = 1; char *d;
        rex_path_join(sys, todo[i], f, MAX_PATH); rex_path_join(rx, todo[i], o, MAX_PATH);
        if (cpl_kind(f) != 1) continue;                          /* another REXLDR was faster */
        rex_strlcpy(tmp, o, MAX_PATH); d = tmp + lstrlenA(tmp) - 1; *d = '_';                        /* NAME.CP_ */
        SetFileAttributesA(tmp, FILE_ATTRIBUTE_NORMAL); DeleteFileA(tmp);
        SetFileAttributesA(o, FILE_ATTRIBUTE_NORMAL);
        if (!CopyFileA(f, o, FALSE)) { ldr_trace("Control Panel stand-in: no copy of the original", o, GetLastError(), 0); continue; }
        wsprintfA(cmd, "\"%s\" \"%s\\REXRUND.EXE\" /CPLINFO \"%s\" \"%s\" \"%s\"", self, instdir, f, tmp, self);
        ZeroMemory(&si, sizeof si); si.cb = sizeof si;
        if (!CreateProcessA(self, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) ldr_trace("Control Panel stand-in: REXLDR not started", cmd, GetLastError(), 0);      /* (NT 3.1 takes no quoted name from the command line) */
        else {
            WaitForSingleObject(pi.hProcess, 300000); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
            code = cpl_kind(tmp) == 2 ? 0 : 1;
        }
        if (!code) {
            SetFileAttributesA(f, FILE_ATTRIBUTE_NORMAL);
            if (DeleteFileA(f) && MoveFileA(tmp, f)) ;
            else { code = GetLastError(); if (GetFileAttributesA(f) == 0xFFFFFFFFUL) CopyFileA(o, f, FALSE); }
        }
        if (code) { DeleteFileA(tmp); DeleteFileA(o); }
        ldr_trace(code ? "Control Panel stand-in FAILED" : "Control Panel stand-in for", f, code, 0);
    }
    RemoveDirectoryA(rx);                                        /* (only when nothing was done) */
    SetEnvironmentVariableA("REX_CPL", NULL);
    if (outer) SetEnvironmentVariableA("REX_LDR", NULL);
    if (m) { ReleaseMutex(m); CloseHandle(m); }
}
/* REXLDR /SHADOW <file>: a program file a package put into the Windows
 * folder (an INF installs imdisk.exe, imdisk.cpl and its service there).
 * RetroExtender never changes files in the Windows folder; such a file is
 * prepared as a copy in RetroExtender's SHADOW folder instead - one folder
 * for all of them, so a program there finds its own DLLs beside it - and
 * REXCORE loads or starts the copy where the original is asked for.
 * The copy is made again when the original is another one.  0: done. */
static int shadow_file(const char *instdir, const char *arg)
{
    char path[MAX_PATH], sd[MAX_PATH], copy[MAX_PATH], *fp; int r;
    WIN32_FIND_DATAA a, b; HANDLE h;
    if (!GetFullPathNameA(arg, MAX_PATH, path, &fp)) return 2;
    if (!rexl_windows_file(path)) return prep_inplace(instdir, path);
    rex_path_join(instdir, "SHADOW", sd, MAX_PATH);
    CreateDirectoryA(sd, NULL);
    rex_path_join(sd, rex_basename(path), copy, MAX_PATH);
    {   /* a Control Panel applet that has a stand-in: its original */
        int n = lstrlenA(path); char d[MAX_PATH], b[MAX_PATH];
        if (n > 4 && !rex_stricmp(path + n - 4, ".cpl") && cpl_kind(path) == 2) {
            rex_dirname(path, d, MAX_PATH); rex_strlcpy(b, rex_basename(path), MAX_PATH); rex_path_join(d, "_REX", path, MAX_PATH); rex_strlcpy(d, path, MAX_PATH); rex_path_join(d, b, path, MAX_PATH);
        }
    }
    h = FindFirstFileA(path, &a);
    if (h == INVALID_HANDLE_VALUE) return 2;
    FindClose(h);
    {   /* the original as copied last time: SHADOW\_REX\<name> */
        char bk[MAX_PATH], bd[MAX_PATH];
        rex_path_join(sd, "_REX", bd, MAX_PATH);
        rex_path_join(bd, rex_basename(path), bk, MAX_PATH);
        h = FindFirstFileA(bk, &b);
        if (h != INVALID_HANDLE_VALUE) {
            FindClose(h);
            if (rexl_same_file(&a, &b) && GetFileAttributesA(copy) != 0xFFFFFFFFUL) {
                if (!older_than_shim(copy, instdir)) { prep_deps(instdir, copy, copy, sd); return 0; }      /* up to date */
                r = prep_inplace(instdir, copy); ldr_trace("REXLDR /SHADOW: renewed for this REX", copy, (DWORD)r, 0);
                return r <= 1 ? 0 : r;
            }
            SetFileAttributesA(bk, FILE_ATTRIBUTE_NORMAL);
            DeleteFileA(bk);
        }
    }
    {   /* The earlier copy may be running: a service, or the very program that makes its service (measured on NT 3.1 with
         * Edgeport 3.60 over the USB stack 4.06: IONUSB.EXE -i, error 32 here, then 193 from StartService). */
        char bd[MAX_PATH];
        rex_path_join(sd, "_REX", bd, MAX_PATH); free_busy(copy, bd);
    }
    if (!CopyFileA(path, copy, FALSE)) { ldr_trace("REXLDR /SHADOW: copy failed", copy, GetLastError(), 0); return 2; }
    r = prep_inplace(instdir, copy);
    ldr_trace("REXLDR /SHADOW", copy, (DWORD)r, 0);
    return r <= 1 ? 0 : r;
}

/* After an update of RetroExtender: the copies it keeps of programs of the
 * Windows folder.  Services among them are started by Windows, not by REXLDR,
 * and would go on with the REXSHIM.DLL of the day they were made. */
static void shadow_renew(const char *instdir)
{
    char sd[MAX_PATH], bd[MAX_PATH], f[MAX_PATH], pat[MAX_PATH]; WIN32_FIND_DATAA fd; HANDLE h; int n;
    rex_path_join(instdir, "SHADOW", sd, MAX_PATH); rex_path_join(sd, "_REX", bd, MAX_PATH); rex_path_join(bd, "*.*", pat, MAX_PATH);
    h = FindFirstFileA(pat, &fd); if (h == INVALID_HANDLE_VALUE) return;
    do {
        n = lstrlenA(fd.cFileName);
        if (n < 5 || (rex_stricmp(fd.cFileName + n - 4, ".exe") && rex_stricmp(fd.cFileName + n - 4, ".dll"))) continue;
        rex_path_join(sd, fd.cFileName, f, MAX_PATH);
        if (GetFileAttributesA(f) != 0xFFFFFFFFUL && older_than_shim(f, instdir)) ldr_trace("REXLDR: copy of a Windows folder program renewed", f, (DWORD)prep_inplace(instdir, f), 0);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

/* Does the program's folder hold DLLs of its own?  Such a program is
 * prepared where it is (prep_inplace): a twin in _REX\ would not find them
 * ("Unable To Locate DLL mozglue.dll" - measured with Firefox on NT 3.1),
 * nor the data files it looks for beside its own path. */
static int has_own_dlls(const char *dir)
{
    char pat[MAX_PATH]; WIN32_FIND_DATAA fd; HANDLE h; int found = 0;
    rex_path_join(dir, "*.dll", pat, MAX_PATH);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (!rex_stricmp(fd.cFileName, "REXSHIM.DLL") || !rex_stricmp(fd.cFileName, "REXCORE.DLL") || !rex_stricmp(fd.cFileName, "REXUNI.DLL") || !rex_stricmp(fd.cFileName, "REXDX.DLL") || !rex_stricmp(fd.cFileName, "REXWRT.DLL")) continue;
        found = 1;
    } while (!found && FindNextFileA(h, &fd));
    FindClose(h);
    return found;
}

/* Windows NT 3.x: the first window of the program started is brought to the
 * front.  There it stayed behind Program Manager, from which REXLDR was
 * started (measured: PuTTY's configuration dialog on NT 3.1).  REXLDR, the
 * program the user started, may give the foreground away.  BringWindowToTop only
 * when that was not enough: it waits until the program looks at its messages,
 * and when that is the loop of its first message box, the window comes up
 * before the box (the GTA 2 demo without its files: a black screen). */
typedef struct { DWORD pid; HWND found; } FRONT_FIND;
static BOOL CALLBACK front_enum(HWND w, LPARAM l)
{
    FRONT_FIND *f = (FRONT_FIND *)l; DWORD pid = 0; HWND own;
    pid = rexl_window_pid(w);
    /* (a dialog owned by a window nobody sees counts: REXRUND's, a Control Panel item) */
    if (pid == f->pid && IsWindowVisible(w) && ((own = GetWindow(w, GW_OWNER)) == NULL || !IsWindowVisible(own))) { f->found = w; return FALSE; }
    return TRUE;
}
static HWND front_first(const PROCESS_INFORMATION *pi)
{
    typedef BOOL (WINAPI *SFW)(HWND);
    DWORD t0 = GetTickCount(); FRONT_FIND f; SFW sfw; HWND was;
    sfw = (SFW)GetProcAddress(GetModuleHandleA("USER32.DLL"), "SetForegroundWindow");
    f.pid = pi->dwProcessId; f.found = NULL; was = GetForegroundWindow();
    while (GetTickCount() - t0 < 600000) {       /* (as long as REXCORE waits: Rufus 4 shows its window after more than 30 s on a slow machine, a WPF program after two minutes) */
        if (GetTickCount() - t0 > 120000 && IsWindow(was) && GetForegroundWindow() != was) return NULL;      /* the user has gone on to something else */
        if (WaitForSingleObject(pi->hProcess, 250) == WAIT_OBJECT_0) return NULL;   /* ended */
        EnumWindows(front_enum, (LPARAM)&f);
        if (f.found) {
            if (sfw) { sfw(f.found); Sleep(100); if (GetForegroundWindow() == f.found) return f.found; }
            BringWindowToTop(f.found);
            return f.found;
        }
    }
    return NULL;
}
static int front_ours(DWORD me) { HWND w = GetForegroundWindow(); return w && rexl_window_pid(w) == me; }
/* a picture without a title bar shown while the program starts: when it goes, the
 * window behind it follows, if the program was in front until then (front_thread in rexcore.c) */
static void bring_front(const PROCESS_INFORMATION *pi)
{
    DWORD v = GetVersion(), t0; HWND w; int again = 5, ours, now;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return;
    while (again-- && (w = front_first(pi)) != NULL && (GetWindowLongA(w, GWL_STYLE) & WS_CAPTION) != WS_CAPTION) {
        for (t0 = GetTickCount(), ours = 1; GetTickCount() - t0 < 120000 && IsWindow(w) && IsWindowVisible(w); ) {
            if (WaitForSingleObject(pi->hProcess, 200) == WAIT_OBJECT_0) return;
            if ((now = front_ours(pi->dwProcessId)) != 0 || IsWindow(w)) ours = now;
        }
        if (!ours || front_ours(pi->dwProcessId) || (IsWindow(w) && IsWindowVisible(w))) break;
    }
}

/* a 32-bit program without windows of its own (subsystem 3)? */
static int is_console(const char *f)
{
    BYTE b[64]; DWORD n = 0, o; WORD w[0x2F]; int r = 0;
    HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, b, 64, &n, NULL) && n == 64 && b[0] == 'M' && b[1] == 'Z') {
        o = *(DWORD *)(b + 60);
        if (SetFilePointer(h, (LONG)o, NULL, FILE_BEGIN) == o && ReadFile(h, w, sizeof w, &n, NULL) && n == sizeof w && w[0] == 0x4550 && !w[1]) r = w[0x2E] == 3;      /* PE header + 0x5C */
    }
    CloseHandle(h);
    return r;
}
/* the program as typed: "java" is java.exe, here or along the PATH */
/* A long name on a drive that keeps short ones (NT 3.x on FAT): every part of the path that is not there is looked up in its
 * folder's list (lfn83).  D:\CDI\DiskInfo32.exe typed at the prompt was "cannot open file". */
static void long_typed(char *t)
{
    char o[MAX_PATH], d[MAX_PATH], part[MAX_PATH], sh[16]; const char *p = t; int n = 0, k;
    if (GetVersion() & 0x80000000UL || lstrlenA(t) >= MAX_PATH) return;
    while (*p) {
        while ((*p == '\\' || *p == '/') && n < MAX_PATH - 1) o[n++] = *p++;
        for (k = 0; *p && *p != '\\' && *p != '/'; ) part[k++] = *p++;
        part[k] = 0; o[n] = 0;
        if (n + k >= MAX_PATH - 1) return;
        lstrcpyA(o + n, part);
        if (k && !strchr(part, ':') && !strchr(part, '*') && !strchr(part, '?') && GetFileAttributesA(o) == 0xFFFFFFFFUL) {
            memcpy(d, o, (size_t)n); d[n] = 0; if (!n) lstrcpyA(d, "."); else if (n > 1 && d[n - 1] == '\\' && d[n - 2] != ':') d[n - 1] = 0;
            if (!lfn83(d, part, sh)) return;
            lstrcpyA(o + n, sh);
        }
        n = lstrlenA(o);
    }
    if (lstrlenA(o) < MAX_PATH && GetFileAttributesA(o) != 0xFFFFFFFFUL) lstrcpyA(t, o);
}
static void find_program(char *t)
{
    char f[MAX_PATH], *p = t + lstrlenA(t), *part; int ext = 0, dir = 0;
    if (GetFileAttributesA(t) == 0xFFFFFFFFUL) long_typed(t);
    if (GetFileAttributesA(t) != 0xFFFFFFFFUL && !(GetFileAttributesA(t) & FILE_ATTRIBUTE_DIRECTORY)) return;
    while (p > t) { p--; if (*p == '.' && !dir) ext = 1; if (*p == '\\' || *p == '/' || *p == ':') dir = 1; }
    if (!ext && lstrlenA(t) < MAX_PATH - 5) { lstrcpyA(f, t); lstrcatA(f, ".exe"); if (GetFileAttributesA(f) != 0xFFFFFFFFUL) { lstrcpyA(t, f); return; } }
    if (!dir && SearchPathA(NULL, t, ext ? NULL : ".exe", MAX_PATH, f, &part)) rex_strlcpy(t, f, MAX_PATH);
}
#ifdef REX_CONSOLE
static BOOL WINAPI ctrl_c(DWORD type) { return type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT; }      /* for the program, not for REXLDR */
#endif

/* The common "Open" dialog, for REXLDR started without a program.  The
 * structure is the one of Windows NT 3.1 / 95 (76 bytes); COMDLG32 is loaded
 * on demand.  Returns 0 when the user cancels. */
static int pick_program(char *out)
{
    typedef struct {
        DWORD lStructSize; HWND hwndOwner; HINSTANCE hInstance; LPCSTR lpstrFilter; LPSTR lpstrCustomFilter;
        DWORD nMaxCustFilter, nFilterIndex; LPSTR lpstrFile; DWORD nMaxFile; LPSTR lpstrFileTitle; DWORD nMaxFileTitle;
        LPCSTR lpstrInitialDir, lpstrTitle; DWORD Flags; WORD nFileOffset, nFileExtension; LPCSTR lpstrDefExt;
        LPARAM lCustData; void *lpfnHook; LPCSTR lpTemplateName;
    } OFN;
    typedef BOOL (WINAPI *P)(OFN *);
    HMODULE m = rexl_syslib("COMDLG32.DLL");
    P get = m ? (P)GetProcAddress(m, "GetOpenFileNameA") : NULL;
    OFN o;
    if (!get) die("Usage: REXLDR <program.exe> [arguments]\n\nNo program was given.");
    ZeroMemory(&o, sizeof o);
    out[0] = 0;
    o.lStructSize = sizeof o;
    o.lpstrFilter = "Programs and installers (*.exe)\0*.exe\0Packages (*.appx, *.msix, bundles)\0*.appx;*.msix;*.appxbundle;*.msixbundle\0All files (*.*)\0*.*\0";
    o.lpstrFile = out; o.nMaxFile = MAX_PATH;
    o.lpstrTitle = REX_NAME " - choose the program or installer to run";
    o.Flags = 0x00001000UL | 0x00000800UL | 0x00000004UL;     /* OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY */
    return get(&o) && out[0];
}

/* After a program was chosen in the dialog: an icon that starts it through
 * REXLDR next time - an item in the "RetroExtender" group of Program Manager
 * (NT 3.x), a Desktop shortcut elsewhere.  Asked once per choice. */
static void offer_shortcut(const char *self, const char *instdir, const char *target)
{
    char name[80], msg[400], ico[MAX_PATH], *dot;
    rex_strlcpy(name, rex_basename(target), sizeof name);
    dot = strrchr(name, '.'); if (dot) *dot = 0;
    wsprintfA(msg, "%.200s will be prepared and started.\n\nDo you also want an icon that starts it with RetroExtender next time?",
              rex_basename(target));
    if (MessageBoxA(NULL, msg, REX_NAME, MB_ICONQUESTION | MB_YESNO) != IDYES) return;
    if (rex_detect_shell(rex_detect_tier()) == REX_SHELL_PROGMAN) {
        char cmd[MAX_PATH * 2 + 8]; const char *q1 = strchr(self, ' ') ? "\"" : "", *q2 = strchr(target, ' ') ? "\"" : "";
        wsprintfA(cmd, "%s%s%s %s%s%s", q1, self, q1, q2, target, q2);
        /* Program Manager cannot read 32 bit icons: the program's own in 16 colours (rexicon.h), else RetroExtender's */
        rex_icon_name(instdir, target, 0, ico);
        if (!rex_icon_file(target, ico)) rex_path_join(instdir, "REX16.ICO", ico, MAX_PATH);
        if (GetFileAttributesA(ico) == 0xFFFFFFFF) rex_strlcpy(ico, self, MAX_PATH);
        if (rex_progman_begin("RetroExtender")) { rex_progman_additem(cmd, name, ico, 0); rex_progman_end(); }
    } else {
        char desk[MAX_PATH], lnk[MAX_PATH], ln[120], args[MAX_PATH + 4], dir[MAX_PATH];
        if (!rex_desktop_dir(desk, MAX_PATH)) return;
        wsprintfA(ln, "%s (RetroExtender).lnk", name);
        rex_path_join(desk, ln, lnk, MAX_PATH);
        wsprintfA(args, "\"%s\"", target);
        rex_dirname(target, dir, MAX_PATH);
        rex_make_lnk(lnk, self, args, dir, target, 0, "Started with RetroExtender");
    }
}

/* COM components later Windows bring and this one lacks (MSXML 3): ROSRT.INI's
 * [com] section names a DLL of ROSRT\ and one class id of it.  Where the
 * class is not registered - or registered to a file that is gone - the DLL
 * is copied to RetroExtender's COM\ folder, prepared there for this system
 * and registered (rexcom.c).  Looked at whenever REXLDR starts a program: one
 * registry key each.  The registry (Software\RetroExtender\Com) keeps the
 * list for REXUNINS.
 *   "{class},name": a DLL that is beside each program which uses it (OLE32,
 * OLEAUT32: the proxies of IStream, IDispatch ..., needed by calls between
 * processes) is registered with its bare name, so that a program gets the one
 * it has loaded and not a second one with its own state.  Only where the
 * system has no such DLL. */
int rexcom_register(const char *dll, const char *module, int del);
static int sys_has_dll(const char *dll)
{
    HMODULE m = GetModuleHandleA(dll);
    if (m) return 1;
    m = rexh_probe_load(dll, 1);
    if (m) FreeLibrary(m);
    return m != NULL;
}
/* 1: the DLL of ROSRT\ is not the one the prepared copy in COM\ was made from (RetroExtender was updated, the way of
 * preparing stayed the same: an updated system kept its old MSHTML.DLL).  Asked of the unprepared copy in COM\_REX\, which
 * keeps the date of its source; the date of the prepared one is this machine's clock, and that may be many years behind. */
static int other_source(const char *src, const char *cdir, const char *fn)
{
    char b[MAX_PATH], bd[MAX_PATH]; WIN32_FIND_DATAA a, c; HANDLE h; LONG d; FILETIME x, y;
    rex_path_join(cdir, "_REX", bd, MAX_PATH); rex_path_join(bd, fn, b, MAX_PATH);
    h = FindFirstFileA(src, &a); if (h == INVALID_HANDLE_VALUE) return 0; FindClose(h);
    h = FindFirstFileA(b, &c); if (h == INVALID_HANDLE_VALUE) return 0; FindClose(h);
    if (a.nFileSizeLow != c.nFileSizeLow) return 1;
    x = a.ftLastWriteTime; y = c.ftLastWriteTime;                  /* (FAT: two seconds) */
    d = (LONG)(x.dwHighDateTime - y.dwHighDateTime);
    if (d > 1 || d < -1) return 1;
    d = (LONG)((x.dwLowDateTime >> 8) - (y.dwLowDateTime >> 8)) + (d << 24);
    return d > 30000000L >> 8 || d < -(30000000L >> 8);
}
static int old_browser(void)
{
    static int r = -1; char p[MAX_PATH], f[MAX_PATH]; UINT n; int v;
    if (r < 0) { n = GetSystemDirectoryA(p, MAX_PATH - 16); r = 0; if (n && n < MAX_PATH - 16) { rex_path_join(p, "MSHTML.DLL", f, MAX_PATH); v = file_major(f); r = v > 0 && v < 6; } }
    return r;
}
static void com_servers(const char *instdir)
{
    char rdir[MAX_PATH], ini[MAX_PATH], cdir[MAX_PATH], keys[1024], *k;
    rex_path_join(instdir, "ROSRT", rdir, MAX_PATH);
    rex_path_join(rdir, "ROSRT.INI", ini, MAX_PATH);
    rex_path_join(instdir, "COM", cdir, MAX_PATH);
    if (GetFileAttributesA(ini) == 0xFFFFFFFFUL || !GetPrivateProfileStringA("com", NULL, "", keys, sizeof keys, ini)) return;
    prep_window("", 1);
    for (k = keys; *k; k += lstrlenA(k) + 1) {
        char cls[64], key[160], cur[MAX_PATH], src[MAX_PATH], dst[MAX_PATH], fn[64]; HKEY h; DWORD cb = sizeof cur, ty = 0, disp; int have = 0, spare;
        int byname;
        if (ini_str("com", k, "", cls, sizeof cls, ini) < 38) continue;
        byname = cls[38] == ',' && !rex_stricmp(cls + 39, "name"); cls[38] = 0;
        ini_str("file", k, k, fn, sizeof fn, ini);              /* (XAUDIO2_7.DLL is XAUDIO27.DLL: NT 3.1's FAT has no long names) */
        rex_path_join(rdir, fn, src, MAX_PATH);
        if (byname) { rex_strlcpy(dst, k, MAX_PATH); CharLowerA(dst); }
        else rex_path_join(cdir, fn, dst, MAX_PATH);
        cur[0] = 0;
        wsprintfA(key, "CLSID\\%s\\InprocServer32", cls);
        if (RegOpenKeyExA(HKEY_CLASSES_ROOT, key, 0, KEY_READ, &h) == ERROR_SUCCESS) {
            have = RegQueryValueExA(h, NULL, NULL, &ty, (BYTE *)cur, &cb) == ERROR_SUCCESS && cur[0];
            RegCloseKey(h);
        }
        /* the web browser control where the system's is Internet Explorer 4's or 5's: prepared, not registered (shimapi388.c takes it for programs of today) */
        spare = have && rex_stricmp(cur, dst) && old_browser() && (!rex_stricmp(k, "IEFRAME.DLL") || !rex_stricmp(k, "MSHTML.DLL") || !rex_stricmp(k, "JSCRIPT.DLL") || !rex_stricmp(k, "VBSCRIPT.DLL"));
        if (have && !spare && rex_stricmp(cur, dst)) {           /* the system's, or another product's */
            if (byname || ty == REG_EXPAND_SZ || cur[1] != ':' || GetFileAttributesA(cur) != 0xFFFFFFFFUL) continue;
            have = 0;
        }
        if (GetFileAttributesA(src) == 0xFFFFFFFFUL) continue;
        if (byname) { if (have || sys_has_dll(k)) continue; }
        else {
            int other = GetFileAttributesA(dst) != 0xFFFFFFFFUL && other_source(src, cdir, fn);
            if (have && !other && GetFileAttributesA(dst) != 0xFFFFFFFFUL && !older_than_shim(dst, instdir)) continue;
            CreateDirectoryA(cdir, NULL);
            if (other) {
                char bd[MAX_PATH], b[MAX_PATH];
                rex_path_join(cdir, "_REX", bd, MAX_PATH); rex_path_join(bd, fn, b, MAX_PATH);
                if (free_busy(dst, bd) && (SetFileAttributesA(b, FILE_ATTRIBUTE_NORMAL), DeleteFileA(b))) DeleteFileA(dst);
                ldr_trace("REXLDR COM server: another version", dst, GetFileAttributesA(dst), 0);
            }
            if (GetFileAttributesA(dst) == 0xFFFFFFFFUL && !CopyFileA(src, dst, FALSE)) { ldr_trace("REXLDR COM server: copy failed", dst, GetLastError(), 0); continue; }
            ldr_trace("REXLDR COM server", dst, (DWORD)prep_inplace(instdir, dst), (DWORD)have);
        }
        if (!have && rexcom_register(src, dst, 0) > 0 &&
            RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Com", 0, NULL, 0, KEY_WRITE, NULL, &h, &disp) == ERROR_SUCCESS) {
            RegSetValueExA(h, k, 0, REG_SZ, (const BYTE *)dst, (DWORD)lstrlenA(dst) + 1);
            RegCloseKey(h);
        }
    }
}
/* The Windows Installer's service: set-up programs ask the service controller
 * for "MSIServer" before they begin (.NET 4.8: "Setup cannot run, because the
 * Windows Installer Service is not available on this computer").  Where the
 * system has none it is RetroExtender's MSI\MSIEXEC.EXE /V, started on demand.
 * del: taken away again (REXUNINS), if it is this one */
static void msi_service(const char *instdir, int del)
{
    static const char key[] = "SYSTEM\\CurrentControlSet\\Services\\MSIServer";
    typedef SC_HANDLE (WINAPI *P_OM)(LPCSTR, LPCSTR, DWORD); typedef SC_HANDLE (WINAPI *P_OS)(SC_HANDLE, LPCSTR, DWORD); typedef BOOL (WINAPI *P_CL)(SC_HANDLE);
    typedef SC_HANDLE (WINAPI *P_CS)(SC_HANDLE, LPCSTR, LPCSTR, DWORD, DWORD, DWORD, DWORD, LPCSTR, LPCSTR, LPDWORD, LPCSTR, LPCSTR, LPCSTR);
    HMODULE a = GetModuleHandleA("ADVAPI32.DLL"); P_OM om; P_OS os; P_CS cs; P_CL cl; P_CL ds; SC_HANDLE m, s = NULL; HKEY k; char exe[MAX_PATH], cmd[MAX_PATH + 8], cur[MAX_PATH + 8]; DWORD cb = sizeof cur - 1, ty = 0; int have;
    if ((GetVersion() & 0x80000000UL) || !a) return;
    rex_path_join(instdir, "MSI\\MSIEXEC.EXE", exe, MAX_PATH); wsprintfA(cmd, strchr(exe, ' ') ? "\"%s\" /V" : "%s /V", exe);      /* (Windows NT 3.1's controller looks for a file with the quotation marks in its name) */
    have = RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k) == ERROR_SUCCESS; cur[0] = 0;
    if (have) { if (RegQueryValueExA(k, "ImagePath", NULL, &ty, (BYTE *)cur, &cb) != ERROR_SUCCESS) cb = 0; cur[cb < sizeof cur ? cb : sizeof cur - 1] = 0; RegCloseKey(k); }
    if (have && !del && lstrcmpiA(cur, cmd) && strstr(cur, "\\MSI\\MSIEXEC.EXE") && GetFileAttributesA(exe) != 0xFFFFFFFFUL) {      /* RetroExtender is in another folder now */
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS) { RegSetValueExA(k, "ImagePath", 0, REG_EXPAND_SZ, (BYTE *)cmd, (DWORD)lstrlenA(cmd) + 1); RegCloseKey(k); }
        rex_strlcpy(cur, cmd, sizeof cur);
    }
    if (have && !del) { if (!lstrcmpiA(cur, cmd) && GetFileAttributesA(exe) != 0xFFFFFFFFUL && !has_rex_section(exe)) prep_inplace(instdir, exe); return; }      /* (after an update; the controller starts it without REXLDR) */
    if (del ? !have || lstrcmpiA(cur, cmd) : GetFileAttributesA(exe) == 0xFFFFFFFFUL) return;
    om = (P_OM)GetProcAddress(a, "OpenSCManagerA"); os = (P_OS)GetProcAddress(a, "OpenServiceA"); cs = (P_CS)GetProcAddress(a, "CreateServiceA"); cl = (P_CL)GetProcAddress(a, "CloseServiceHandle"); ds = (P_CL)GetProcAddress(a, "DeleteService");
    if (!om || !os || !cs || !cl || !ds) return;
    m = om(NULL, NULL, del ? SC_MANAGER_CONNECT : SC_MANAGER_CREATE_SERVICE); if (!m) return;       /* (an ordinary user may not: the next administrator's program does it) */
    if (del) { s = os(m, "MSIServer", DELETE); if (s) ds(s); }
    else {
        int r = prep_inplace(instdir, exe);                                              /* (the controller starts it without REXLDR) */
        s = r <= 1 ? cs(m, "MSIServer", "Windows Installer", SERVICE_QUERY_CONFIG, SERVICE_WIN32_OWN_PROCESS, SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL, cmd, NULL, NULL, NULL, NULL, NULL) : NULL;
        ldr_trace("REXLDR: service of the Windows Installer", cmd, (DWORD)r, s ? 0 : GetLastError());
    }
    if (s) cl(s);
    cl(m);
}
/* Type libraries later Windows bring: OLE Automation's own (STDOLE2.TLB,
 * STDOLE32.TLB), which nearly every other type library refers to.  Without
 * them no call between processes can be made whose interface is described by
 * one (measured on NT 3.1: .NET's NGEN and its service, 80029C4A - "error
 * loading type library").  ROSRT.INI [typelib]: file={id},version,name */
static void type_libs(const char *instdir)
{
    char rdir[MAX_PATH], ini[MAX_PATH], keys[512], *k;
    rex_path_join(instdir, "ROSRT", rdir, MAX_PATH);
    rex_path_join(rdir, "ROSRT.INI", ini, MAX_PATH);
    if (GetFileAttributesA(ini) == 0xFFFFFFFFUL || !GetPrivateProfileStringA("typelib", NULL, "", keys, sizeof keys, ini)) return;
    for (k = keys; *k; k += lstrlenA(k) + 1) {
        char v[160], key[260], cur[MAX_PATH], src[MAX_PATH], dst[MAX_PATH], *ver, *nm; HKEY h; DWORD cb, disp, ty; int n;
        if (ini_str("typelib", k, "", v, sizeof v, ini) < 42 || v[38] != ',') continue;
        v[38] = 0; ver = v + 39;
        for (nm = ver; *nm && *nm != ','; nm++) ;
        if (*nm) *nm++ = 0;
        wsprintfA(key, "TypeLib\\%s\\%s\\0\\win32", v, ver); n = lstrlenA(key) - 8;
        if (RegOpenKeyExA(HKEY_CLASSES_ROOT, key, 0, KEY_READ, &h) == ERROR_SUCCESS) {
            cb = sizeof cur; cur[0] = 0; ty = 0;
            if (RegQueryValueExA(h, NULL, NULL, &ty, (BYTE *)cur, &cb) != ERROR_SUCCESS) cur[0] = 0;
            RegCloseKey(h);
            if (cur[0] && (cur[1] != ':' || GetFileAttributesA(cur) != 0xFFFFFFFFUL)) continue;          /* there is one */
        }
        rex_path_join(rdir, k, src, MAX_PATH);
        rex_path_join(instdir, "COM", dst, MAX_PATH); CreateDirectoryA(dst, NULL); rex_path_join(dst, k, dst, MAX_PATH);
        if (GetFileAttributesA(src) == 0xFFFFFFFFUL || (GetFileAttributesA(dst) == 0xFFFFFFFFUL && !CopyFileA(src, dst, FALSE))) continue;
        if (RegCreateKeyExA(HKEY_CLASSES_ROOT, key, 0, NULL, 0, KEY_WRITE, NULL, &h, &disp) != ERROR_SUCCESS) continue;
        RegSetValueExA(h, NULL, 0, REG_SZ, (const BYTE *)dst, (DWORD)lstrlenA(dst) + 1); RegCloseKey(h);
        key[n] = 0;                                                                /* ...\version */
        if (RegCreateKeyExA(HKEY_CLASSES_ROOT, key, 0, NULL, 0, KEY_WRITE, NULL, &h, &disp) == ERROR_SUCCESS) {
            RegSetValueExA(h, NULL, 0, REG_SZ, (const BYTE *)nm, (DWORD)lstrlenA(nm) + 1); RegCloseKey(h);
        }
        lstrcpyA(key + n, "\\FLAGS");
        if (RegCreateKeyExA(HKEY_CLASSES_ROOT, key, 0, NULL, 0, KEY_WRITE, NULL, &h, &disp) == ERROR_SUCCESS) { RegSetValueExA(h, NULL, 0, REG_SZ, (const BYTE *)"0", 2); RegCloseKey(h); }
        key[n] = 0;
        if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\TypeLib", 0, NULL, 0, KEY_WRITE, NULL, &h, &disp) == ERROR_SUCCESS) {
            RegSetValueExA(h, k, 0, REG_SZ, (const BYTE *)key, (DWORD)lstrlenA(key) + 1); RegCloseKey(h);
        }
        ldr_trace("REXLDR type library", dst, 0, 0);
    }
}
#define PG_LOG ldr_trace
#include "rexpage.h"
/* performance counters of products whose DLLs the system's own programs cannot
 * load (rexperf.h): LODCTR sees to that; those that were there before, or whose
 * library was entered later, are looked for here */
#include "rexperf.h"
static void perf_libs(void)
{
    HKEY root, k; char n[200], key[300]; DWORD i, v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 5) return;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services", 0, KEY_READ, &root) != ERROR_SUCCESS) return;
    for (i = 0; RegEnumKeyA(root, i, n, sizeof n) == ERROR_SUCCESS; i++) {
        wsprintfA(key, "%s\\Performance", n);
        if (RegOpenKeyExA(root, key, 0, KEY_READ | KEY_SET_VALUE, &k) != ERROR_SUCCESS) continue;
        if (rexpf_move(k)) ldr_trace("REXLDR: performance library kept from this system's programs", n, 0, 0);
        RegCloseKey(k);
    }
    RegCloseKey(root);
}
/* how many keys and values a key has.  NT 3.1 writes through every pointer without looking whether it is NULL: an access violation in RegQueryInfoKey */
static LONG key_counts(HKEY k, DWORD *keys, DWORD *values)
{ char c[MAX_PATH]; DWORD n = sizeof c, d[8]; FILETIME f; return RegQueryInfoKeyA(k, c, &n, NULL, keys, &d[0], &d[1], values, &d[2], &d[3], &d[4], &f); }
static void type_libs_out(void)
{
    static const char *const part[] = { "\\0\\win32", "\\0", "\\FLAGS", "" };
    HKEY h; char n[64], v[200], f[MAX_PATH]; DWORD cn, cv, i, j;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\TypeLib", 0, KEY_READ, &h) != ERROR_SUCCESS) return;
    for (i = 0; cn = sizeof n, cv = sizeof v, RegEnumValueA(h, i, n, &cn, NULL, NULL, (BYTE *)v, &cv) == ERROR_SUCCESS; i++) {
        HKEY k; DWORD ns = 1, nv = 1;
        for (j = 0; j < 4; j++) { wsprintfA(f, "%s%s", v, part[j]); RegDeleteKeyA(HKEY_CLASSES_ROOT, f); }
        for (j = (DWORD)lstrlenA(v); j && v[j] != '\\'; j--) ;                /* TypeLib\\{id}: when no version of it is left (Windows 9x takes keys in it along: look first) */
        if (j < 9) continue;
        v[j] = 0; if (RegOpenKeyExA(HKEY_CLASSES_ROOT, v, 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
        if (key_counts(k, &ns, &nv) != ERROR_SUCCESS) ns = 1;
        RegCloseKey(k); if (!ns && !nv) RegDeleteKeyA(HKEY_CLASSES_ROOT, v);
    }
    RegCloseKey(h);
    RegDeleteKeyA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\TypeLib");
}
/* MCI's film devices and their file types (REXSHIM, batch 281), as far as they are still RetroExtender's */
static void mci_out(void)
{
    static const char nt[] = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\"; HKEY h, k; char n[80], v[MAX_PATH + 16], w[MAX_PATH + 16], f[160], *q; DWORD cn, cv, i;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Mci", 0, KEY_READ, &h) != ERROR_SUCCESS) return;
    for (i = 0; cn = sizeof n, cv = sizeof v, RegEnumValueA(h, i, n, &cn, NULL, NULL, (BYTE *)v, &cv) == ERROR_SUCCESS; i++) {
        for (q = n; *q && *q != '\\'; q++) ;                    /* "MCI32\MPEGVideo" */
        if (!*q) continue;
        *q++ = 0; wsprintfA(f, "%s%s", nt, n);
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, f, 0, KEY_READ | KEY_WRITE, &k) != ERROR_SUCCESS) continue;
        cv = sizeof w;
        if (RegQueryValueExA(k, q, NULL, NULL, (BYTE *)w, &cv) == ERROR_SUCCESS && !rex_stricmp(v, w)) RegDeleteValueA(k, q);
        RegCloseKey(k);
    }
    RegCloseKey(h);
    RegDeleteKeyA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Mci");
}
static int same_file(const char *a, const char *b)
{
    HANDLE f = CreateFileA(a, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL), g = CreateFileA(b, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); int r = 0; static BYTE x[4096], y[4096]; DWORD n, m;
    if (f != INVALID_HANDLE_VALUE && g != INVALID_HANDLE_VALUE && GetFileSize(f, NULL) == GetFileSize(g, NULL))
        for (r = 1; r && ReadFile(f, x, sizeof x, &n, NULL) && n; ) if (!ReadFile(g, y, sizeof y, &m, NULL) || m != n || memcmp(x, y, n)) r = 0;
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    if (g != INVALID_HANDLE_VALUE) CloseHandle(g);
    return r;
}
/* the DLLs system_dll put into the system folder, where they are still ours (a set-up may have brought the real one) */
static void system_dll_out(const char *instdir)
{
    HKEY h; char n[64], v[MAX_PATH], src[MAX_PATH], dst[MAX_PATH], sd[MAX_PATH], vn[500]; DWORD cn, cv, i; int gone = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\SystemDll", 0, KEY_READ, &h) != ERROR_SUCCESS) return;
    for (i = 0; cn = sizeof n, cv = sizeof v, GetSystemDirectoryA(sd, MAX_PATH) && RegEnumValueA(h, i, n, &cn, NULL, NULL, (BYTE *)v, &cv) == ERROR_SUCCESS; i++) {
        wsprintfA(src, "%s\\ROSRT\\%s", instdir, v); rex_path_join(sd, n, dst, MAX_PATH);
        if (same_file(src, dst) && DeleteFileA(dst)) gone = 1;
    }
    RegCloseKey(h);
    RegDeleteKeyA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\SystemDll");
    if (!gone) return;                                          /* (the real one is there now: its registration stays) */
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\SystemReg", 0, KEY_READ, &h) != ERROR_SUCCESS) return;
    for (i = 0; RegEnumValueA(h, i, vn, (cn = sizeof vn, &cn), NULL, NULL, (BYTE *)v, (cv = sizeof v, &cv)) == ERROR_SUCCESS; i++) {
        char *q = strchr(vn, '|'); HKEY k;
        if (!q) continue;
        *q++ = 0;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, vn, 0, KEY_WRITE, &k) == ERROR_SUCCESS) { RegDeleteValueA(k, q); RegCloseKey(k); }
        if (!lstrcmpiA(v, "key")) RegDeleteKeyA(HKEY_LOCAL_MACHINE, vn);      /* (not when it has keys below it) */
    }
    RegCloseKey(h);
    RegDeleteKeyA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\SystemReg");
}
/* the Control Panel's applets as they were (cpl_standins): a stand-in without RetroExtender starts nothing.  Seen on
 * Windows NT 3.51: after Uninstall SYSTEM32\CONSOLE.CPL was still the stand-in, the original lay in SYSTEM32\_REX. */
static void cpl_out(void)
{
    char sys[MAX_PATH], rx[MAX_PATH], pat[MAX_PATH], f[MAX_PATH], o[MAX_PATH], n[16][16]; WIN32_FIND_DATAA fd; HANDLE h; int i, k = 0;
    if (!GetSystemDirectoryA(sys, MAX_PATH)) return;
    rex_path_join(sys, "_REX", rx, MAX_PATH); rex_path_join(rx, "*.CPL", pat, MAX_PATH);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do if (k < 16 && lstrlenA(fd.cFileName) < 16) lstrcpyA(n[k++], fd.cFileName); while (FindNextFileA(h, &fd));
    FindClose(h);
    for (i = 0; i < k; i++) {
        int kind;
        rex_path_join(sys, n[i], f, MAX_PATH); rex_path_join(rx, n[i], o, MAX_PATH);
        kind = cpl_kind(f);
        if (kind == 2) {                                         /* ours: the original in its place */
            SetFileAttributesA(f, FILE_ATTRIBUTE_NORMAL); SetFileAttributesA(o, FILE_ATTRIBUTE_NORMAL);
            if (!CopyFileA(o, f, FALSE)) { MoveFileExA(o, f, 1 | 4 /* MOVEFILE_REPLACE_EXISTING | MOVEFILE_DELAY_UNTIL_REBOOT */); continue; }      /* (open now) */
        }
        SetFileAttributesA(o, FILE_ATTRIBUTE_NORMAL); DeleteFileA(o);      /* (the product put a new one there, or took it away) */
    }
    SetFileAttributesA(rx, FILE_ATTRIBUTE_NORMAL); RemoveDirectoryA(rx);      /* (stays when there is something in it) */
}
/* REXLDR /UNREGCOM (REXUNINS): the classes registered above taken out again */
static void com_unregister(const char *instdir)
{
    HKEY h; char n[64], v[MAX_PATH], src[MAX_PATH], r[MAX_PATH], ini[MAX_PATH], fn[64]; DWORD cn, cv, i;
    type_libs_out(); mci_out(); system_dll_out(instdir);
    rex_path_join(instdir, "ROSRT", r, MAX_PATH); rex_path_join(r, "ROSRT.INI", ini, MAX_PATH);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Com", 0, KEY_READ, &h) != ERROR_SUCCESS) return;
    for (i = 0; cn = sizeof n, cv = sizeof v, RegEnumValueA(h, i, n, &cn, NULL, NULL, (BYTE *)v, &cv) == ERROR_SUCCESS; i++) {
        ini_str("file", n, n, fn, sizeof fn, ini);       /* (as com_servers found it: XAUDIO2_7.DLL is XAUDIO27.DLL; its classes stayed) */
        rex_path_join(r, fn, src, MAX_PATH);
        if (v[1] != ':' && sys_has_dll(n)) continue;     /* (by name, and the system has got one of its own since) */
        rexcom_register(src, v, 1);
    }
    RegCloseKey(h);
    RegDeleteKeyA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Com");
}

/* REXLDR /SETUP (REXSETUP, at the end of RetroExtender's own installation):
 * what the first program of all would have to wait for - the COM servers, the
 * type libraries, and the patched form of the runtime DLLs that go beside
 * every program (kept in ROSRT\_C).  Measured on Windows 95: more than half of
 * the minutes before the first window of the first program. */
static int prep_inplace(const char *instdir, const char *arg);
static void rex64_driver(const char *instdir, const char *verb);
static int prep_shared(const char *instdir)
{
    char t[MAX_PATH], f[MAX_PATH], g[MAX_PATH]; WIN32_FIND_DATAA d; HANDLE h, m; int is9x = (GetVersion() & 0x80000000UL) != 0;
    prep_window("", 1);
    rex_path_join(instdir, "ROSRT\\_T", t, MAX_PATH);
    rex_path_join(instdir, "REXNONE.EXE", f, MAX_PATH);                 /* (a program that needs nothing by itself) */
    if (GetFileAttributesA(f) != 0xFFFFFFFFUL && CreateDirectoryA(t, NULL)) {
        m = rexl_share_mutex("RetroExtenderPrepare");
        if (m) WaitForSingleObject(m, 600000);
        g_store_move = 1;
        deploy_rosrt(instdir, t, rex_detect_tier(), is9x, f);
        g_store_move = 0;
        if (m) { ReleaseMutex(m); CloseHandle(m); }
        rex_path_join(t, "*.*", g, MAX_PATH);
        h = FindFirstFileA(g, &d);
        if (h != INVALID_HANDLE_VALUE) {
            do if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { rex_path_join(t, d.cFileName, g, MAX_PATH); SetFileAttributesA(g, FILE_ATTRIBUTE_NORMAL); DeleteFileA(g); } while (FindNextFileA(h, &d));
            FindClose(h);
        }
        RemoveDirectoryA(t);
    }
    rex_path_join(instdir, "RT", t, MAX_PATH);                          /* after an update: what was asked for at run time (runtime_dll) */
    if (GetFileAttributesA(t) != 0xFFFFFFFFUL) {
        m = rexl_share_mutex("RetroExtenderPrepare");
        if (m) WaitForSingleObject(m, 600000);
        deploy_rosrt(instdir, t, rex_detect_tier(), is9x, NULL);
        deploy(instdir, t, "REXSHIM.DLL"); deploy(instdir, t, "REXCORE.DLL"); if (is9x) deploy(instdir, t, "REXUNI.DLL");
        if (m) { ReleaseMutex(m); CloseHandle(m); }
    }
    /* the tools of the command line (CMD\*.EXE): a user or a batch file starts them without REXLDR.  Unprepared,
     * REG.EXE said "entry point RegDeleteTreeW not found" on Windows NT 3.51, and only findstr and timeout loaded there */
    rex_path_join(instdir, "CMD", t, MAX_PATH);
    {   char n[24][16]; int k = 0, i;
        rex_path_join(t, "*.EXE", g, MAX_PATH);
        h = FindFirstFileA(g, &d);
        if (h != INVALID_HANDLE_VALUE) {
            do if (k < 24 && lstrlenA(d.cFileName) < 16) lstrcpyA(n[k++], d.cFileName); while (FindNextFileA(h, &d));
            FindClose(h);
        }
        for (i = 0; i < k; i++) {
            rex_path_join(t, n[i], f, MAX_PATH);
            m = rexl_share_mutex("RetroExtenderPrepare");
            if (m) WaitForSingleObject(m, 600000);
            deploy_rosrt(instdir, t, rex_detect_tier(), is9x, f);
            if (!i) { deploy(instdir, t, "REXSHIM.DLL"); deploy(instdir, t, "REXCORE.DLL"); if (is9x) deploy(instdir, t, "REXUNI.DLL"); }
            if (m) { ReleaseMutex(m); CloseHandle(m); }
            prep_inplace(instdir, f);
        }
    }
    com_servers(instdir); type_libs(instdir); perf_libs(); msi_service(instdir, 0);
    {   static const char *const own[] = { "REXDW.DLL", "REXNET.DLL" }; int i;      /* (bound on first use otherwise) */
        for (i = 0; i < 2; i++) { rex_path_join(instdir, own[i], f, MAX_PATH); if (GetFileAttributesA(f) != 0xFFFFFFFFUL) prep_inplace(instdir, f); }
    }
    rex64_driver(instdir, "/SETUP");
    rexg_end();
    ldr_trace("REXLDR: prepared what all programs share", instdir, 0, 0);
    return 0;
}

/* the system's own MSIEXEC (its system folder only: one lying in the current
 * folder - a package's, or RetroExtender's test copy - is not the system's) */
static int sys_msiexec(char *out)
{
    char d[MAX_PATH];
    if (!GetSystemDirectoryA(d, MAX_PATH)) return 0;
    rex_path_join(d, "MSIEXEC.EXE", out, MAX_PATH);
    return GetFileAttributesA(out) != 0xFFFFFFFFUL;
}
/* Windows Installer records how to remove a product as "MsiExec.exe /X{...}"
 * (UninstallString, ModifyPath).  Where the system has no MSIEXEC that runs
 * nothing from Add/Remove Programs; after ReactOS's has installed, such
 * entries name RetroExtender's: "<REXLDR>" "<REX>\MSI\MSIEXEC.EXE" /X{...}. */
static int msi_schema(const char *pkg)                                       /* the version a package wants: 200, 500 ... ; 0: not known */
{
    typedef UINT (WINAPI *PS_)(ULONG, LPCSTR, UINT, ULONG *); typedef UINT (WINAPI *PG_)(ULONG, UINT, UINT *, INT *, FILETIME *, LPSTR, LPDWORD); typedef UINT (WINAPI *PC_)(ULONG);
    char d[MAX_PATH], f[MAX_PATH]; HMODULE m; PS_ ps; PG_ pg; PC_ pc; DWORD cb = MAX_PATH; ULONG h = 0; UINT ty = 0; INT n = 0; FILETIME ft;
    if (!GetSystemDirectoryA(d, MAX_PATH)) return 0;
    rex_path_join(d, "MSI.DLL", f, MAX_PATH); m = LoadLibraryA(f); if (!m) return 0;
    ps = (PS_)GetProcAddress(m, "MsiGetSummaryInformationA"); pg = (PG_)GetProcAddress(m, "MsiSummaryInfoGetPropertyA"); pc = (PC_)GetProcAddress(m, "MsiCloseHandle");
    if (ps && pg && pc && !ps(0, pkg, 0, &h)) { if (pg(h, 14 /* PID_PAGECOUNT */, &ty, &n, &ft, d, &cb)) n = 0; pc(h); }
    FreeLibrary(m);
    return n;
}
/* The copy of its package a product was recorded with, where Windows Installer 2.0 and later keep it (RetroExtender's too);
 * the 1.1 of Windows 2000 has another place and knows nothing of it (measured: Java 8, "MsiExec.exe /I{...}" stayed) */
static int msi_kept_package(const char *code, char *out, DWORD cap)
{
    static const BYTE ORD[32] = { 8,7,6,5,4,3,2,1, 13,12,11,10, 18,17,16,15, 21,20, 23,22, 26,25, 28,27, 30,29, 32,31, 34,33, 36,35 };
    HKEY u, k; char sid[128], sub[260]; DWORD i, cb, ty; int j, r = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Windows\\CurrentVersion\\Installer\\UserData", 0, KEY_READ, &u) != ERROR_SUCCESS) return 0;
    for (i = 0; !r && RegEnumKeyA(u, i, sid, sizeof sid) == ERROR_SUCCESS; i++) {
        lstrcpyA(sub, sid); lstrcatA(sub, "\\Products\\"); cb = (DWORD)lstrlenA(sub);
        for (j = 0; j < 32; j++) sub[cb + j] = code[ORD[j]];
        lstrcpyA(sub + cb + 32, "\\InstallProperties");
        if (RegOpenKeyExA(u, sub, 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
        cb = cap - 1; r = RegQueryValueExA(k, "LocalPackage", NULL, &ty, (BYTE *)out, &cb) == ERROR_SUCCESS && cb > 1 && (ty == REG_SZ || ty == REG_EXPAND_SZ);
        if (r) out[cb] = 0;
        RegCloseKey(k);
    }
    RegCloseKey(u);
    return r;
}
/* 1: the product was installed from a package the system's older Windows Installer cannot open (its schema, "200", "500") */
static int msi_not_for_system(const char *code)
{
    typedef UINT (WINAPI *PI_)(LPCSTR, LPCSTR, LPSTR, LPDWORD); char d[MAX_PATH], f[MAX_PATH], g[40]; HMODULE m; PI_ pi; DWORD cb = MAX_PATH; int r = 0;
    if (code[0] != '{' || lstrlenA(code) < 38 || !GetSystemDirectoryA(d, MAX_PATH)) return 0;
    memcpy(g, code, 38); g[38] = 0;
    rex_path_join(d, "MSI.DLL", f, MAX_PATH); m = LoadLibraryA(f); if (!m) return 0;
    pi = (PI_)GetProcAddress(m, "MsiGetProductInfoA");
    if ((pi && !pi(g, "LocalPackage", f, &cb) && f[0]) || msi_kept_package(g, f, MAX_PATH)) r = msi_schema(f) >= (old_installer() + 1) * 100;
    FreeLibrary(m);
    return r;
}
/* Does this Control Panel ask the system's Windows Installer for its list (Windows 2000 and later)?  It takes no notice of
 * UninstallString then: Java 8, installed by RetroExtender's, could not be removed ("a network resource that is unavailable",
 * the 1.1 of Windows 2000).  Such a product gets an entry of its own, "{...}.REX", with commands that work; the product's own
 * key stays as it is and is marked SystemComponent, which hides the line that does not. */
static int msi_control_panel(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) >= 5; }
static int msi_own_entry(HKEY root, const char *code, const char *self, const char *tool)
{
    HKEY k, n; char sub[64], name[300], cmd[MAX_PATH * 2 + 80]; BYTE *v; DWORD i, cn, cb, ty, one = 1, sys = 0; int had;
    rex_strlcpy(sub, code, 40); lstrcatA(sub, ".REX");
    had = RegOpenKeyExA(root, sub, 0, KEY_READ, &n) == ERROR_SUCCESS; if (had) RegCloseKey(n);
    if (RegOpenKeyExA(root, code, 0, KEY_READ | KEY_WRITE, &k) != ERROR_SUCCESS) return 0;
    cb = sizeof sys; if (RegQueryValueExA(k, "SystemComponent", NULL, &ty, (BYTE *)&sys, &cb) == ERROR_SUCCESS && sys && !had) { RegCloseKey(k); return 0; }     /* hidden by its maker */
    v = (BYTE *)LocalAlloc(LMEM_FIXED, 4096);
    if (!v || RegCreateKeyA(root, sub, &n) != ERROR_SUCCESS) { if (v) LocalFree(v); RegCloseKey(k); return 0; }
    for (i = 0; cn = sizeof name, cb = 4096, RegEnumValueA(k, i, name, &cn, NULL, &ty, v, &cb) != ERROR_NO_MORE_ITEMS && i < 200; i++)
        if (cb <= 4096 && lstrcmpiA(name, "WindowsInstaller") && lstrcmpiA(name, "SystemComponent")) RegSetValueExA(n, name, 0, ty, v, cb);
    LocalFree(v);
    wsprintfA(cmd, "\"%s\" \"%s\" /X%s", self, tool, code); RegSetValueExA(n, "UninstallString", 0, REG_SZ, (const BYTE *)cmd, (DWORD)lstrlenA(cmd) + 1);
    wsprintfA(cmd, "\"%s\" \"%s\" /I%s", self, tool, code); RegSetValueExA(n, "ModifyPath", 0, REG_SZ, (const BYTE *)cmd, (DWORD)lstrlenA(cmd) + 1);
    RegSetValueExA(k, "SystemComponent", 0, REG_DWORD, (const BYTE *)&one, sizeof one);
    RegCloseKey(n); RegCloseKey(k);
    ldr_trace("REXLDR Windows Installer: an entry of its own", sub, 0, 0);
    return 1;
}
static void msi_uninst_fix(const char *self, const char *instdir)
{
    static const char *vals[] = { "UninstallString", "ModifyPath" };
    HKEY root, k; char sub[260], v[1024], nv[1500], tool[MAX_PATH]; DWORD i, j, cb, ty; int n;
    int old = old_installer();
    if (sys_msiexec(tool) && !old) return;           /* the system's runs them */
    rex_path_join(instdir, "MSI\\MSIEXEC.EXE", tool, MAX_PATH);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall", 0,
                      KEY_READ | KEY_WRITE, &root) != ERROR_SUCCESS) return;
    for (i = 0; RegEnumKeyA(root, i, sub, sizeof sub) == ERROR_SUCCESS; i++) {
        n = lstrlenA(sub);
        if (n == 42 && sub[0] == '{' && !lstrcmpA(sub + 38, ".REX")) {       /* ... whose product is gone */
            lstrcpyA(v, sub); v[38] = 0;
            if (RegOpenKeyExA(root, v, 0, KEY_READ, &k) == ERROR_SUCCESS) RegCloseKey(k);
            else if (RegDeleteKeyA(root, sub) == ERROR_SUCCESS) i--;
            continue;
        }
        if (RegOpenKeyExA(root, sub, 0, KEY_READ | KEY_WRITE, &k) != ERROR_SUCCESS) continue;
        /* Add/Remove Programs before Windows 2000 does not know SystemComponent and lists every entry that has a name and an
         * UninstallString: the 18 part packages of Office 2007 stood there on Windows NT 4.0 */
        cb = sizeof j; j = 0; ty = 0;
        if (LOBYTE(LOWORD(GetVersion())) < 5 && RegQueryValueExA(k, "SystemComponent", NULL, &ty, (BYTE *)&j, &cb) == ERROR_SUCCESS && ty == REG_DWORD && j &&
            (cb = sizeof v - 1, RegQueryValueExA(k, vals[0], NULL, &ty, (BYTE *)v, &cb) == ERROR_SUCCESS) && (ty == REG_SZ || ty == REG_EXPAND_SZ)) {
            v[cb] = 0;
            if ((!rexl_strnicmp(v, "MsiExec.exe ", 12) && (!old || msi_not_for_system(sub))) || strstr(v, tool)) { RegDeleteValueA(k, vals[0]); ldr_trace("REXLDR: a part of a product, not in the list", sub, 0, 0); }
        }
        for (j = 0; j < 2; j++) {
            cb = sizeof v - 1; ty = 0;               /* (REG_EXPAND_SZ, written without its end mark) */
            if (RegQueryValueExA(k, vals[j], NULL, &ty, (BYTE *)v, &cb) != ERROR_SUCCESS || (ty != REG_SZ && ty != REG_EXPAND_SZ)) continue;
            v[cb] = 0;
            if (rexl_strnicmp(v, "MsiExec.exe ", 12) != 0 || (old && !msi_not_for_system(sub))) continue;
            if (old && msi_control_panel()) { msi_own_entry(root, sub, self, tool); break; }
            wsprintfA(nv, "\"%s\" \"%s\" %s", self, tool, v + 12);
            RegSetValueExA(k, vals[j], 0, REG_SZ, (const BYTE *)nv, (DWORD)lstrlenA(nv) + 1);
            ldr_trace("REXLDR Windows Installer entry", sub, j, 0);
        }
        RegCloseKey(k);
    }
    RegCloseKey(root);
}

/* The program a removal entry names is started by Control Panel, not by REXLDR.  Office 2007's is a file the set-up had put on the
 * disk itself, and Windows 2000 said "The specified program requires a newer version of Windows": Office could not be removed.  After
 * a program of RetroExtender's that wrote such entries (rexcore.c uninst_new) the programs they name are prepared, as the targets of
 * its shortcuts are (shimapi51.c).  SINCE: when that program was started; entries written before are not its.  Windows 95 to Me keep
 * no times: there it is every program that wants a later Windows than this one and so could not be started at all. */
static int wants_later(const char *f)
{
    BYTE b[1024]; DWORD n = 0, pe, v = GetVersion(); int r = 0; HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, b, sizeof b, &n, NULL) && n >= 0x100 && b[0] == 'M' && b[1] == 'Z' && (pe = *(DWORD *)(b + 0x3C)) < n - 0x80)
        r = *(WORD *)(b + pe + 24 + 48) > LOBYTE(LOWORD(v)) || (*(WORD *)(b + pe + 24 + 48) == LOBYTE(LOWORD(v)) && *(WORD *)(b + pe + 24 + 50) > HIBYTE(LOWORD(v)));
    CloseHandle(h);
    return r;
}
/* The program a command line names */
static void cmd_prog(const char *p, char *f)
{
    int n;
    while (*p == ' ') p++;
    if (*p == '"') { for (p++, n = 0; p[n] && p[n] != '"' && n < MAX_PATH - 1; n++) f[n] = p[n]; f[n] = 0; return; }
    for (n = 0, f[0] = 0; p[n] && n < MAX_PATH - 1; ) {         /* (a path with blanks and no quotation marks: up to the first program there is) */
        f[n] = p[n]; f[++n] = 0;
        if ((p[n] == ' ' || !p[n]) && n > 4 && !lstrcmpiA(f + n - 4, ".exe") && GetFileAttributesA(f) != 0xFFFFFFFFUL) break;
    }
}
/* an installed program (not the system's, not RetroExtender's) */
static int own_prog(const char *f, const char *win, const char *instdir)
{
    int n = lstrlenA(f);
    return n >= 7 && f[1] == ':' && !lstrcmpiA(f + n - 4, ".exe") && GetFileAttributesA(f) != 0xFFFFFFFFUL && !under_dir(f, win) && !under_dir(f, instdir);
}
/* It, or a DLL beside it, asks for a library or a function this Windows does not have (a prepared file asks RetroExtender for them) */
static int lacks_here(const char *f, int depth)
{
    char *im = rexpe_import_dlls(f), *n, *q, *p, dir[MAX_PATH], x[MAX_PATH]; HMODULE m; int r = 0;
    rex_dirname(f, dir, MAX_PATH);
    for (q = im; q && *q && !r; q += lstrlenA(q) + 1) {
        if (rex_runtime(q)) continue;
        rex_path_join(dir, q, x, MAX_PATH);
        if (GetFileAttributesA(x) != 0xFFFFFFFFUL) { if (depth < 3 && !has_rex_section(x)) r = lacks_here(x, depth + 1); continue; }
        m = GetModuleHandleA(q); if (!m) m = rexh_probe_load(q, 1);
        if (!m) { r = 1; break; }
        n = rexpe_import_names(f, q);
        for (p = n; p && *p && !r; p += lstrlenA(p) + 1) if (!GetProcAddress(m, *p == '#' ? (LPCSTR)(ULONG_PTR)atoi(p + 1) : p)) r = 1;
        free(n);
    }
    free(im);
    return r;
}
/* The programs that shall start with Windows: Office 2007's GrooveMonitor.exe came with "SHGetFolderLocation could not be located in
 * SHELL32.dll" at every start of Windows NT 4.0.  Looked at when the key was written since the installation began: a file that is new,
 * or that cannot start here (Windows Installer gives its files the time of creation the package has). */
static void run_prep(const char *instdir, const char *win, const FILETIME *from)
{
    static const char *const keys[] = { "Run", "RunOnce", "RunServices" }; char sub[80], name[260], v[1024], f[MAX_PATH]; HKEY k; DWORD i, cn, cv, ty; int t, j, q; FILETIME at;
    for (t = 0; t < 2; t++) for (j = 0; j < 3; j++) {
        wsprintfA(sub, "Software\\Microsoft\\Windows\\CurrentVersion\\%s", keys[j]);
        if (RegOpenKeyExA(t ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE, sub, 0, KEY_READ | KEY_SET_VALUE, &k) != ERROR_SUCCESS) continue;
        memset(&at, 0, sizeof at); RegQueryInfoKeyA(k, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &at);     /* (no time on Windows 9x) */
        for (i = 0; !(at.dwHighDateTime && CompareFileTime(&at, from) < 0) && (cn = sizeof name, cv = sizeof v - 1, ty = 0, RegEnumValueA(k, i, name, &cn, NULL, &ty, (BYTE *)v, &cv) == ERROR_SUCCESS); i++) {
            WIN32_FIND_DATAA d; HANDLE h;
            if (ty != REG_SZ && ty != REG_EXPAND_SZ) continue;
            v[cv] = 0; cmd_prog(v, f);
            if (!own_prog(f, win, instdir) || (h = FindFirstFileA(f, &d)) == INVALID_HANDLE_VALUE) continue;
            FindClose(h);
            if (has_rex_section(f) || !((from->dwHighDateTime && CompareFileTime(&d.ftCreationTime, from) >= 0) || wants_later(f) || lacks_here(f, 0))) continue;
            prep_window(f, 0); q = prep_inplace(instdir, f);
            ldr_trace("REXLDR: a program that starts with Windows is prepared", f, (DWORD)q, 0);
        }
        RegCloseKey(k);
    }
}
static void uninst_prep(const char *instdir, const char *since)
{
    static const char *const vals[] = { "UninstallString", "ModifyPath" }; char win[MAX_PATH], sub[260], v[1024], f[MAX_PATH]; HKEY root, k; DWORD i, cb, ty; int t, j, n; FILETIME from, at;
    from.dwHighDateTime = from.dwLowDateTime = 0; while (*since == ' ') since++;
    for (n = 0; since[n] && n < 16; n++) {                                      /* 16 digits of the time */
        char c = since[n]; DWORD x = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : 0;
        if (n < 8) from.dwHighDateTime = from.dwHighDateTime << 4 | x; else from.dwLowDateTime = from.dwLowDateTime << 4 | x;
    }
    if (!GetWindowsDirectoryA(win, MAX_PATH)) return;
    for (t = 0; t < 2; t++) {
        if (RegOpenKeyExA(t ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall", 0, KEY_READ, &root) != ERROR_SUCCESS) continue;
        for (i = 0; cb = sizeof sub, memset(&at, 0, sizeof at), RegEnumKeyExA(root, i, sub, &cb, NULL, NULL, NULL, &at) == ERROR_SUCCESS; i++) {
            if (at.dwHighDateTime && CompareFileTime(&at, &from) < 0) continue;
            if (RegOpenKeyExA(root, sub, 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
            for (j = 0; j < 2; j++) {
                cb = sizeof v - 1; ty = 0;
                if (RegQueryValueExA(k, vals[j], NULL, &ty, (BYTE *)v, &cb) != ERROR_SUCCESS || (ty != REG_SZ && ty != REG_EXPAND_SZ)) continue;
                v[cb] = 0; cmd_prog(v, f);
                if (!own_prog(f, win, instdir) || has_rex_section(f)) continue;
                if (!at.dwHighDateTime && !wants_later(f)) continue;
                prep_window(f, 0); n = prep_inplace(instdir, f);
                ldr_trace("REXLDR: the program a removal entry names is prepared", f, (DWORD)n, 0);
            }
            RegCloseKey(k);
        }
        RegCloseKey(root);
    }
    run_prep(instdir, win, &from);
}

/* a console program (subsystem 3)? */
static int console_exe(const char *f)
{
    BYTE b[1024]; DWORD n = 0, pe; int r = 0; HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, b, sizeof b, &n, NULL) && n >= 0x100 && b[0] == 'M' && b[1] == 'Z' && (pe = *(DWORD *)(b + 0x3C)) < n - 0x80) r = *(WORD *)(b + pe + 24 + 68) == 3;
    CloseHandle(h);
    return r;
}
/* A program for another kind of processor: what to call it, or NULL (GameMaker's
 * newer games are 64-bit only: Deltarune's demo was prepared, and then "Failed
 * to start the patched application" was all REXLDR said) */
static const char *other_machine(const char *f)
{
    BYTE b[1024]; DWORD n = 0, pe; WORD m = 0; HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    typedef BOOL (WINAPI *W64)(HANDLE, BOOL *); W64 w; BOOL on = FALSE;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    if (ReadFile(h, b, sizeof b, &n, NULL) && n >= 0x40 && b[0] == 'M' && b[1] == 'Z') {
        pe = *(DWORD *)(b + 0x3C);
        if (pe > n - 8) { if (SetFilePointer(h, (LONG)pe, NULL, FILE_BEGIN) != pe || !ReadFile(h, b, 8, &n, NULL) || n != 8) pe = 0xFFFFFFFFUL; else pe = 0; }
        if (pe != 0xFFFFFFFFUL && *(DWORD *)(b + pe) == IMAGE_NT_SIGNATURE) m = *(WORD *)(b + pe + 4);
    }
    CloseHandle(h);
    if (m != 0x8664 && m != 0x200 && m != 0xAA64) return NULL;
    w = (W64)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "IsWow64Process");
    if (w && w(GetCurrentProcess(), &on) && on) return NULL;      /* a 64-bit Windows decides itself */
    return m == 0x8664 ? "x64" : m == 0x200 ? "Itanium" : "ARM64";
}
/* "REXLDR program > file" in a command window: the program gets the file, as if it had been started itself */
static BOOL std_handles(STARTUPINFOA *si)
{
    static const DWORD id[3] = { STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, STD_ERROR_HANDLE }; HANDLE h[3]; int i, any = 0;
    if (GetVersion() & 0x80000000UL) return FALSE;               /* (9x gives a windowed program none) */
    for (i = 0; i < 3; i++) {
        DWORD t = 0; h[i] = GetStdHandle(id[i]);
        if (h[i] && h[i] != INVALID_HANDLE_VALUE) t = GetFileType(h[i]);
        if (t == FILE_TYPE_DISK || t == FILE_TYPE_PIPE) any = 1;
    }
    if (!any) return FALSE;
    si->dwFlags |= STARTF_USESTDHANDLES; si->hStdInput = h[0]; si->hStdOutput = h[1]; si->hStdError = h[2];
    return TRUE;
}

/* An x64 program on a 32-bit Windows: REX64\ runs it (src/rex64, docs/REX64.md) - its code on the processor itself where that has
 * long mode and REX64.SYS could be started (Windows NT), else in an interpreter (always on 95, 98 and ME).  Nothing is written beside the program.  Returns its exit code. */
static void rex64_mark(const char *file);
static DWORD rex64_run(const char *self, const char *instdir, const char *target, const char *targdir, const char *args, int nested)
{
    char x[MAX_PATH], d[MAX_PATH], cur[MAX_PATH], own[MAX_PATH], m[MAX_PATH + 300], *cmd; STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD code = 0; int con = console_exe(target), inh = 0, k;
    rex_path_join(instdir, "REX64\\SYSTEM64\\NTDLL.DLL", x, MAX_PATH);
    rex_path_join(instdir, con ? "REX64\\REX64.EXE" : "REX64\\REX64W.EXE", d, MAX_PATH);
    if (GetFileAttributesA(x) == 0xFFFFFFFFUL || GetFileAttributesA(d) == 0xFFFFFFFFUL) {
        wsprintfA(m, "%s is a 64-bit program (x64).\n\nRetroExtender's part for such programs, the folder REX64, is not there. Install RetroExtender again.", rex_basename(target));
        die(m);
    }
    rex64_mark(d);
    k = lstrlenA(d) + lstrlenA(target) + (args ? lstrlenA(args) : 0) + 16;
    cmd = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)k); if (!cmd) die("Not enough memory.");
    lstrcpyA(cmd, "\""); lstrcatA(cmd, d); lstrcatA(cmd, "\" \""); lstrcatA(cmd, target); lstrcatA(cmd, "\""); if (args && *args) { lstrcatA(cmd, " "); lstrcatA(cmd, args); }
    rex_strlcpy(own, instdir, MAX_PATH); k = lstrlenA(own); if (k > 3 && own[k - 1] == '\\') own[k - 1] = 0;
    if (!nested && GetCurrentDirectoryA(MAX_PATH, cur) && !lstrcmpiA(cur, own) && targdir[0]) SetCurrentDirectoryA(targdir);     /* (as for every program, see WinMain) */
    SetEnvironmentVariableA("REX_LDR", self); SetEnvironmentVariableA("REX_PROFILE", NULL); g_starter[0] = 0;
    ZeroMemory(&si, sizeof si); si.cb = sizeof si; ZeroMemory(&pi, sizeof pi);
#ifdef REX_CONSOLE
    if (con) { SetConsoleCtrlHandler(ctrl_c, TRUE); inh = 1; } else
#endif
    inh = std_handles(&si);
    ldr_trace("REXLDR: an x64 program, by REX64", target, (DWORD)con, 0);
    if (!CreateProcessA(d, cmd, NULL, NULL, inh, 0, NULL, NULL, &si, &pi)) no_start(target);
    CloseHandle(pi.hThread);
    if (!con) bring_front(&pi);
    if (nested || con || inh) { rexldr_wait(pi.hProcess); if (!GetExitCodeProcess(pi.hProcess, &code)) code = 0; }
    CloseHandle(pi.hProcess);
    return code;
}
/* REX64.EXE and REX64W.EXE are made for Windows NT 3.10, which starts nothing newer.  Windows 4.0 and later draw the dialogs of a program
 * marked so as Windows 3.1 did - bold letters, white fields (seen on XP: PuTTY) - and an x64 program expects the opposite: the
 * installed files are marked with the version of this Windows. */
static void rex64_mark(const char *file)
{
    DWORD v = GetVersion(), n, pe, a; WORD w[6]; HANDLE h; BYTE b[0x40];
    if (v & 0x80000000UL) return;
    h = CreateFileA(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    if (!ReadFile(h, b, 0x40, &n, NULL) || n != 0x40 || *(WORD *)b != 0x5A4D) { CloseHandle(h); return; }
    pe = *(DWORD *)(b + 0x3C); SetFilePointer(h, (LONG)(pe + 24 + 40), NULL, FILE_BEGIN);          /* OS, image, subsystem version: two words each */
    if (!ReadFile(h, w, 12, &n, NULL) || n != 12) n = 0;
    CloseHandle(h);
    if (n != 12 || (w[4] == 3) == (LOBYTE(LOWORD(v)) < 4)) return;     /* right already (a folder can be shared by an NT 3.x and a newer Windows: then back to 3.10) */
    if (LOBYTE(LOWORD(v)) < 4) v = MAKELONG(MAKEWORD(3, 10), 0);
    w[0] = w[4] = LOBYTE(LOWORD(v)); w[1] = w[5] = HIBYTE(LOWORD(v));
    a = GetFileAttributesA(file); if (a != 0xFFFFFFFFUL && (a & FILE_ATTRIBUTE_READONLY)) SetFileAttributesA(file, a & ~FILE_ATTRIBUTE_READONLY);
    h = CreateFileA(file, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { ldr_trace("REXLDR: not marked with this Windows' version (in use, or no right to)", file, GetLastError(), 0); return; }
    SetFilePointer(h, (LONG)(pe + 24 + 40), NULL, FILE_BEGIN); WriteFile(h, w, 12, &n, NULL); CloseHandle(h);
    ldr_trace("REXLDR: marked with this Windows' version", file, w[4], w[5]);
}
/* REX64.SYS put in place (Setup) or taken away (Uninstall): REX64W /SETUP, /UNSETUP */
static void rex64_driver(const char *instdir, const char *verb)
{
    char x[MAX_PATH], c[MAX_PATH + 16]; STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD code = 0xFFFFFFFFUL;
    if (GetVersion() & 0x80000000UL) return;
    rex_path_join(instdir, "REX64\\REX64W.EXE", x, MAX_PATH);
    if (GetFileAttributesA(x) == 0xFFFFFFFFUL) return;
    if (!lstrcmpA(verb, "/SETUP")) { rex64_mark(x); rex_path_join(instdir, "REX64\\REX64.EXE", c, MAX_PATH); rex64_mark(c); }
    wsprintfA(c, "\"%s\" %s", x, verb); ZeroMemory(&si, sizeof si); si.cb = sizeof si;
    if (!CreateProcessA(x, c, NULL, NULL, FALSE, 0, NULL, instdir, &si, &pi)) return;
    if (WaitForSingleObject(pi.hProcess, 60000) == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    ldr_trace("REXLDR: the driver for x64 programs (0: ready, 1: the processor has no long mode, 2: not in place)", verb, code, 0);
}
#include "rexexpl.h"

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmdline, int show)
{
    char self[MAX_PATH], instdir[MAX_PATH];
    char target[MAX_PATH], targdir[MAX_PATH], base[MAX_PATH];
    char twindir[MAX_PATH], twin[MAX_PATH], profile[MAX_PATH];
    char shimsrc[MAX_PATH], shimdst[MAX_PATH], coresrc[MAX_PATH], coredst[MAX_PATH];
    char cmd[2048];
    const char *args;
    rex_ini *ini = NULL;
    int force_core = 1, auto_redir = 1, uni_redir = -1;    /* defaults as in PROFILE-FORMAT.md */
    int inplace = 0, nested, msi = 0, store;
    rex_tier_t tier;
    STARTUPINFOA si; PROCESS_INFORMATION pi;
    (void)prev; (void)show;
    note_starter();

    GetModuleFileNameA(NULL, self, MAX_PATH);
    rex_dirname(self, instdir, MAX_PATH);
#ifdef REX_CONSOLE
    rex_path_join(instdir, "REXLDR.EXE", self, MAX_PATH);     /* what is written down for programs is the Windows one */
#endif
    /* started by a program RetroExtender runs (REXCORE's redirections: a
     * system tool, a program to prepare): that program waits for this
     * process and reads its exit code, so REXLDR waits for the real one and
     * passes its code on (an installer starting "msiexec /i ..." checks it) */
    /* (REX_HOST: it comes from Explorer or another host of a prepared DLL, which waits for nobody; rexcore.c ldr_from_registry) */
    if (GetEnvironmentVariableA("REX_HOST", cmd, 8) > 0) { SetEnvironmentVariableA("REX_HOST", NULL); SetEnvironmentVariableA("REX_LDR", NULL); }
    nested = GetEnvironmentVariableA("REX_LDR", cmd, sizeof cmd) > 0;
    g_nested = nested;

    {   /* where RetroExtender is, for prepared programs started without REXLDR
         * (from their own icon): REXCORE reads it when REX_LDR is not set.
         * Written when there is none yet or the one recorded is gone. */
        HKEY k; DWORD disp, cb, ty; char old[MAX_PATH];
        if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender", 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &k, &disp) == ERROR_SUCCESS) {
            cb = sizeof old; ty = 0; old[0] = 0;
            if (RegQueryValueExA(k, "Loader", NULL, &ty, (BYTE *)old, &cb) != ERROR_SUCCESS || ty != REG_SZ ||
                GetFileAttributesA(old) == 0xFFFFFFFF)
                RegSetValueExA(k, "Loader", 0, REG_SZ, (const BYTE *)self, (DWORD)lstrlenA(self) + 1);
            RegCloseKey(k);
        }
    }

    {   /* Windows NT 3.x has no "Program Files": installers read where it is
         * from HKLM\Software\Microsoft\Windows\CurrentVersion ProgramFilesDir
         * (7-Zip's falls back on C:\, Inno Setup's on its own guess).  Where
         * the value is missing it is written - <system drive>\Program Files,
         * CommonFilesDir below it, as Windows 95 / NT 4.0 set them - and
         * marked (RetroExtender "MadeProgramFilesDir"), so REXUNINS takes
         * them back out. */
        HKEY k, r; DWORD cb = 0, ty = 0, disp;
        if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Windows\\CurrentVersion", 0, NULL, 0,
                            KEY_READ | KEY_WRITE, NULL, &k, &disp) == ERROR_SUCCESS) {
            if (RegQueryValueExA(k, "ProgramFilesDir", NULL, &ty, NULL, &cb) != ERROR_SUCCESS) {
                char pf[MAX_PATH], cf[MAX_PATH];
                if (GetWindowsDirectoryA(pf, MAX_PATH) >= 2 && pf[1] == ':') {
                    lstrcpyA(pf + 2, "\\Program Files");
                    lstrcpyA(cf, pf); lstrcatA(cf, "\\Common Files");
                    RegSetValueExA(k, "ProgramFilesDir", 0, REG_SZ, (const BYTE *)pf, (DWORD)lstrlenA(pf) + 1);
                    cb = 0;
                    if (RegQueryValueExA(k, "CommonFilesDir", NULL, &ty, NULL, &cb) != ERROR_SUCCESS)
                        RegSetValueExA(k, "CommonFilesDir", 0, REG_SZ, (const BYTE *)cf, (DWORD)lstrlenA(cf) + 1);
                    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender", 0, NULL, 0, KEY_WRITE, NULL, &r, &disp) == ERROR_SUCCESS) {
                        DWORD one = 1;
                        RegSetValueExA(r, "MadeProgramFilesDir", 0, REG_DWORD, (const BYTE *)&one, sizeof one);
                        RegCloseKey(r);
                    }
                }
            }
            RegCloseKey(k);
        }
    }

    {   /* Which DirectX is there?  Set-up programs read it from HKLM\Software\Microsoft\DirectX (or ask DxDiag's
         * provider, DXDIAGN.DLL).  A system that has none gets RetroExtender's (REXDX.DLL: up to 9.0c); marked, so that
         * REXUNINS takes it back out. */
        HKEY k, r; DWORD cb = 0, ty = 0, disp; char dx[MAX_PATH]; static const char ver[] = "4.09.00.0904"; static const BYTE inst[8] = { 0, 0, 0, 9, 0, 0, 0, 0 };
        rex_path_join(instdir, "REXDX.DLL", dx, MAX_PATH);
        if (GetFileAttributesA(dx) != 0xFFFFFFFFUL && RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\DirectX", 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &k, &disp) == ERROR_SUCCESS) {
            if (RegQueryValueExA(k, "Version", NULL, &ty, NULL, &cb) != ERROR_SUCCESS && RegSetValueExA(k, "Version", 0, REG_SZ, (const BYTE *)ver, sizeof ver) == ERROR_SUCCESS) {
                RegSetValueExA(k, "InstalledVersion", 0, REG_BINARY, inst, sizeof inst);
                if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender", 0, NULL, 0, KEY_WRITE, NULL, &r, &disp) == ERROR_SUCCESS) {
                    DWORD one = 1;
                    RegSetValueExA(r, "MadeDirectXVersion", 0, REG_DWORD, (const BYTE *)&one, sizeof one); RegCloseKey(r);
                }
            }
            RegCloseKey(k);
        }
    }

    {   /* The keyboard layouts: Windows NT 3.1 lists them as values of Control\\Keyboard Layout ("00000409" = KBDUS.DLL),
         * every later system as keys of Control\\Keyboard Layouts with "Layout File".  GTK 3 reads the tables of the keys
         * from that file; without it no key means anything in its windows (QEMU 7.2).  Made from the system's own list. */
        static const char lk[] = "SYSTEM\\CurrentControlSet\\Control\\Keyboard Layouts"; char ol[sizeof lk]; HKEY o, k, r; DWORD disp, i;
        lstrcpyA(ol, lk); ol[sizeof lk - 2] = 0;                    /* (without the s) */
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, lk, 0, KEY_READ, &k) == ERROR_SUCCESS) RegCloseKey(k);
        else if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, ol, 0, KEY_READ, &o) == ERROR_SUCCESS) {
            if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, lk, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &k, &disp) == ERROR_SUCCESS) {
                for (i = 0; ; i++) {
                    char n[40], f[MAX_PATH], t[80]; DWORD cn = sizeof n, cf = sizeof f - 1, ty = 0, id = 0; int j; HKEY e;
                    LONG rc = RegEnumValueA(o, i, n, &cn, NULL, &ty, (BYTE *)f, &cf);
                    if (rc == ERROR_MORE_DATA) continue;
                    if (rc != ERROR_SUCCESS) break;
                    f[cf] = 0;
                    for (j = 0; n[j]; j++) { int c = n[j] | 32; if (c >= '0' && c <= '9') c -= '0'; else if (c >= 'a' && c <= 'f') c -= 'a' - 10; else break; id = id << 4 | (DWORD)c; }
                    if (n[j] || j != 8 || ty != REG_SZ || !f[0]) continue;
                    if (LOWORD(id) == 0x0409) lstrcpyA(t, "US");
                    else {                                          /* (NT 3.1 has no GetLocaleInfoA) */
                        typedef int (WINAPI *LI)(LCID, LCTYPE, LPWSTR, int); LI li = (LI)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetLocaleInfoW"); WCHAR w[40];
                        if (!li || li(LOWORD(id), 0x1001 /* LOCALE_SENGLANGUAGE */, w, 40) <= 0 || !WideCharToMultiByte(CP_ACP, 0, w, -1, t, sizeof t, NULL, NULL)) lstrcpyA(t, n);
                    }
                    if (RegCreateKeyExA(k, n, 0, NULL, 0, KEY_WRITE, NULL, &e, &disp) == ERROR_SUCCESS) {
                        RegSetValueExA(e, "Layout File", 0, REG_SZ, (const BYTE *)f, (DWORD)lstrlenA(f) + 1);
                        RegSetValueExA(e, "Layout Text", 0, REG_SZ, (const BYTE *)t, (DWORD)lstrlenA(t) + 1); RegCloseKey(e);
                    }
                }
                RegCloseKey(k);
                if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender", 0, NULL, 0, KEY_WRITE, NULL, &r, &disp) == ERROR_SUCCESS) {
                    DWORD one = 1;
                    RegSetValueExA(r, "MadeKeyboardLayouts", 0, REG_DWORD, (const BYTE *)&one, sizeof one); RegCloseKey(r);
                }
            }
            RegCloseKey(o);
        }
    }

    {   /* REXLDR /PAGE <megabytes>: the service that REXCORE starts for a moment (rexpage.h) */
        const char *p = cmdline;
        while (*p == ' ' || *p == '\t') p++;
        if (rexl_strnicmp(p, "/PAGE ", 6) == 0) ExitProcess((UINT)pg_service((DWORD)atoi(p + 6)));
    }
    {   /* REXLDR /PREPSYS <driver.sys>: called by REXSHIM, src/loader/rexsys.c */
        const char *p = cmdline;
        while (*p == ' ' || *p == '\t') p++;
        if (rexl_strnicmp(p, "/PREPSYS ", 9) == 0) {
            char f[MAX_PATH]; int n = 0;
            p += 9;
            while (*p == ' ') p++;
            if (*p == '"') { p++; while (*p && *p != '"' && n < MAX_PATH - 1) f[n++] = *p++; }
            else while (*p && n < MAX_PATH - 1) f[n++] = *p++;
            while (n > 0 && f[n - 1] == ' ') n--;
            f[n] = 0;
            ExitProcess((UINT)rexsys_prep(instdir, f));
        }
    }
    {   /* REXLDR /SVCWATCH <process> <service>: started by REXSHIM beside a service program (shimapi118.c) */
        const char *p = cmdline;
        while (*p == ' ' || *p == '\t') p++;
        if (rexl_strnicmp(p, "/SVCWATCH ", 10) == 0) {
            DWORD pid = 0;
            for (p += 10; *p >= '0' && *p <= '9'; p++) pid = pid * 10 + (DWORD)(*p - '0');
            while (*p == ' ') p++;
            ExitProcess((UINT)rexwatch(pid, p));
        }
    }
    {   /* REXLDR /SHADOW <file>: called by REXSHIM's INF installation, see shadow_file() */
        const char *p = cmdline;
        while (*p == ' ' || *p == '\t') p++;
        if (rexl_strnicmp(p, "/SHADOW ", 8) == 0) {
            char f[MAX_PATH]; int n = 0;
            p += 8;
            while (*p == ' ') p++;
            if (*p == '"') { p++; while (*p && *p != '"' && n < MAX_PATH - 1) f[n++] = *p++; }
            else while (*p && n < MAX_PATH - 1) f[n++] = *p++;
            while (n > 0 && f[n - 1] == ' ') n--;
            f[n] = 0;
            n = shadow_file(instdir, f);
            cpl_standins(instdir, self);                         /* (an INF put an applet there) */
            ExitProcess((UINT)n);
        }
    }
    {   /* REXLDR /CPL: called by REXSHIM when a program wrote a *.CPL to the system folder */
        const char *p = cmdline;
        while (*p == ' ' || *p == '\t') p++;
        if (rexl_strnicmp(p, "/CPL", 4) == 0 && (!p[4] || p[4] == ' ')) { cpl_standins(instdir, self); ExitProcess(0); }
    }
    {   /* REXLDR /NOTE <id>: see rexnote.h */
        const char *p = cmdline;
        while (*p == ' ' || *p == '\t') p++;
        if (rexl_strnicmp(p, "/NOTE ", 6) == 0) {
            char f[16]; int n = 0;
            for (p += 6; *p == ' '; p++) ;
            while (*p && *p != ' ' && n < 15) f[n++] = *p++;
            f[n] = 0; ExitProcess((UINT)note_box(instdir, f));
        }
    }
    {   /* REXLDR /RT <name.dll>: called by REXCORE, see runtime_dll() */
        const char *p = cmdline;
        while (*p == ' ' || *p == '\t') p++;
        if (rexl_strnicmp(p, "/RT ", 4) == 0) {
            char f[MAX_PATH]; int n = 0;
            for (p += 4; *p == ' ' || *p == '"'; p++) ;
            while (*p && *p != '"' && *p != ' ' && n < MAX_PATH - 1) f[n++] = *p++;
            f[n] = 0;
            prep_window("", 1);
            ExitProcess((UINT)runtime_dll(instdir, f));
        }
    }
    {   /* REXLDR /PREP <file>: called by REXCORE, see prep_inplace() */
        const char *p = cmdline;
        while (*p == ' ' || *p == '\t') p++;
        if (rexl_strnicmp(p, "/PREP ", 6) == 0) {
            char f[MAX_PATH]; int n = 0;
            p += 6;
            while (*p == ' ') p++;
            if (*p == '"') { p++; while (*p && *p != '"' && n < MAX_PATH - 1) f[n++] = *p++; }
            else while (*p && n < MAX_PATH - 1) f[n++] = *p++;
            while (n > 0 && f[n - 1] == ' ') n--;
            f[n] = 0;
            prep_window(f, 0);
            n = prep_inplace(instdir, f);
            ExitProcess((UINT)n);
        }
    }

    {   /* REXLDR /MSIFIX <when it was started>: a program that used RetroExtender's Windows Installer, or wrote removal entries, has ended (REXCORE) */
        const char *p = cmdline;
        while (*p == ' ' || *p == '\t') p++;
        if (rexl_strnicmp(p, "/MSIFIX", 7) == 0) { Sleep(500); msi_uninst_fix(self, instdir); uninst_prep(instdir, p + 7); ExitProcess(0); }
    }
    {   /* REXLDR /FRESH <file>: called by REXCORE, see fresh_copy() */
        const char *p = cmdline;
        while (*p == ' ' || *p == '\t') p++;
        if (rexl_strnicmp(p, "/FRESH ", 7) == 0) {
            char f[MAX_PATH]; int n = 0;
            for (p += 7; *p == ' ' || *p == '"'; p++) ;
            while (*p && *p != '"' && n < MAX_PATH - 1) f[n++] = *p++;
            f[n] = 0;
            ExitProcess(fresh_copy(f) ? 0 : 2);
        }
    }

    {   /* packages (rexpkg.c): REXLDR /UNPKG <folder>, REXLDR /PKGQ <package> */
        char *p = cmdline; int un, i;
        while (*p == ' ' || *p == '\t') p++;
        un = rexl_strnicmp(p, "/UNPKG ", 7) == 0;
        if (un || rexl_strnicmp(p, "/PKGQ ", 6) == 0) {
            for (p += 6; *p == ' ' || *p == '"'; p++) ;
            rex_strlcpy(target, p, MAX_PATH); for (i = lstrlenA(target); i > 3 && (target[i - 1] == '"' || target[i - 1] == ' ' || target[i - 1] == '\\'); i--) target[i - 1] = 0;
            ExitProcess(un ? (UINT)rexpkg_remove(self, target) : (UINT)!rexpkg_install(self, instdir, target, 1, base));
        }
    }
    {
        const char *p = cmdline;
        while (*p == ' ' || *p == '\t') p++;
        if (rexl_strnicmp(p, "/UNREGCOM", 9) == 0) { cpl_out(); com_unregister(instdir); msi_service(instdir, 1); rex64_driver(instdir, "/UNSETUP"); ExitProcess(0); }
        if (rexl_strnicmp(p, "/SETUP", 6) == 0) { int r = prep_shared(instdir); shadow_renew(instdir); ExitProcess((UINT)r); }
    }

    /* --- split the command line into <target> and the remaining args --- */
    {
        char *p = cmdline; char *t = target; int q = 0;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '"') { q = 1; p++; }
        while (*p && (q ? *p != '"' : (*p != ' ' && *p != '\t')))
            *t++ = *p++;
        *t = '\0';
        if (q && *p == '"') p++;
        while (*p == ' ' || *p == '\t') p++;
        args = p;
        /* a path with blanks and no quotation marks (File, Run: REXLDR C:\Program Files\7-Zip\7zFM.exe): the
         * shortest beginning that is a program, the way CreateProcess looks for it */
        if (!q && *p && (strchr(target, '\\') || strchr(target, ':'))) {
            const char *b = cmdline, *e = p; char c[MAX_PATH], f[MAX_PATH]; DWORD a;
            while (*b == ' ' || *b == '\t') b++;
            rex_strlcpy(f, target, MAX_PATH); find_program(f); a = GetFileAttributesA(f);
            while ((a == 0xFFFFFFFFUL || (a & FILE_ATTRIBUTE_DIRECTORY)) && *e) {
                while (*e && *e != ' ' && *e != '\t') e++;
                if (e - b >= MAX_PATH - 5) break;
                memcpy(c, b, (size_t)(e - b)); c[e - b] = 0;
                rex_strlcpy(f, c, MAX_PATH); find_program(f); a = GetFileAttributesA(f);
                while (*e == ' ' || *e == '\t') e++;
                if (a != 0xFFFFFFFFUL && !(a & FILE_ATTRIBUTE_DIRECTORY)) { rex_strlcpy(target, c, MAX_PATH); args = (char *)e; }
            }
        }
    }
    if (target[0] == '\0') {
#ifdef REX_CONSOLE
        die("which program?   REXLDR <program> [arguments]");
#endif
        /* started with no program (the "RetroExtender" icon): ask for one */
        if (!pick_program(target)) return 0;
        args = "";
        offer_shortcut(self, instdir, target);
    }

    cpl_standins(instdir, self);
    find_program(target);
    deploy_shared(instdir);
    /* resolve to a full path */
    {
        char *fp;
        if (GetFullPathNameA(target, MAX_PATH, targdir, &fp) == 0)
            die("Cannot resolve the target path.");
        rex_strlcpy(target, targdir, MAX_PATH);
        if (GetFileAttributesA(target) == 0xFFFFFFFFUL) {       /* (nothing is written beside a name that is no file) */
            char m[MAX_PATH + 40]; wsprintfA(m, "Cannot find the program:\n%s", target); die(m);
        }
        long_name(target, NULL);
    }
    {   /* a batch file: the system's command interpreter runs it - on Windows NT a prepared copy of it, so what it starts runs
         * with RetroExtender too (rexcore.c script_line) */
        int n = lstrlenA(target); char sh[MAX_PATH]; static char bc[2048];
        if (n > 4 && (!lstrcmpiA(target + n - 4, ".bat") || !lstrcmpiA(target + n - 4, ".cmd"))) {
            if (n + lstrlenA(args) + MAX_PATH + 16 > (int)sizeof bc) die("The command line is too long.");
            /* Windows NT 3.x, scripts that NT 4.0's CMD.EXE does not know all of (rexbat.h), and .CMD files on 95, 98 and ME: RetroExtender's interpreter, which knows today's scripts and has what they call
             * prepared (rexcore.c, shell_line) */
            rex_path_join(instdir, "CMD\\RXCMD.EXE", sh, MAX_PATH);
            if ((!(GetVersion() & 0x80000000UL) ? LOBYTE(LOWORD(GetVersion())) == 3 || (LOBYTE(LOWORD(GetVersion())) == 4 && bat_newer(target)) : !lstrcmpiA(target + n - 4, ".cmd")) && GetFileAttributesA(sh) != 0xFFFFFFFFUL && !(GetEnvironmentVariableA("REX_CMD", bc, 8) == 1 && bc[0] == '0')) {
                wsprintfA(bc, "/c \"\"%s\"%s%s\"", target, *args ? " " : "", args);
                rex_strlcpy(target, sh, MAX_PATH); args = bc;
                ldr_trace("REXLDR batch file -> RetroExtender's command interpreter", bc, 0, 0);
                goto shell_ready;
            }
            if (!GetEnvironmentVariableA("COMSPEC", sh, MAX_PATH)) lstrcpyA(sh, GetVersion() & 0x80000000UL ? "COMMAND.COM" : "CMD.EXE");
            if (!(GetVersion() & 0x80000000UL)) {
                char sc[MAX_PATH], sd[MAX_PATH];
                if (GetSystemDirectoryA(sc, MAX_PATH - 10)) {
                    lstrcatA(sc, "\\CMD.EXE");
                    if (!shadow_file(instdir, sc)) { rex_path_join(instdir, "SHADOW", sd, MAX_PATH); rex_path_join(sd, "CMD.EXE", sh, MAX_PATH); SetEnvironmentVariableA("REX_LDR", self); }
                }
            }
            { typedef DWORD (WINAPI *P)(LPCSTR, LPSTR, DWORD); P f = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetShortPathNameA"); char t[MAX_PATH]; DWORD k = f ? f(target, t, MAX_PATH) : 0; if (k && k < MAX_PATH) lstrcpyA(target, t); }      /* (COMMAND.COM: no quotes) */
            wsprintfA(bc, "%s /c %s%s%s", sh, target, *args ? " " : "", args);
            ZeroMemory(&si, sizeof si); si.cb = sizeof si;
            if (!CreateProcessA(NULL, bc, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) die("The command interpreter did not start.");
            CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
            return 0;
        }
    }
shell_ready:
    store = 0;
    {   /* a Windows Installer package (REXLDR x.msi - the "RetroExtender" icon,
         * File Manager's association): the system's MSIEXEC installs it where
         * there is one, else ReactOS's in MSI\ through RetroExtender
         * (measured on NT 3.1: a Visual C++ runtime package installed) */
        static char margs[2048];
        int n = lstrlenA(target), patch = n > 4 && !lstrcmpiA(target + n - 4, ".msp");
        /* the FAT disks of Windows NT 3.1 have three letters of a name's ending: X.MSI can be an .msix or .msixbundle, which is a ZIP file */
        if (n > 4 && !lstrcmpiA(target + n - 4, ".msi")) { HANDLE z = CreateFileA(target, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); char h[4]; DWORD g = 0; if (z != INVALID_HANDLE_VALUE) { if (ReadFile(z, h, 4, &g, NULL) && g == 4 && h[0] == 'P' && h[1] == 'K' && h[2] == 3 && h[3] == 4) store = 1; CloseHandle(z); } }
        if (n > 4 && !store && (patch || !lstrcmpiA(target + n - 4, ".msi"))) {
            char sys[MAX_PATH];
            if ((int)(lstrlenA(target) + lstrlenA(args)) + 16 > (int)sizeof margs) die("The command line is too long.");
            wsprintfA(margs, "%s \"%s\"%s%s", patch ? "/p" : "/i", target, *args ? " " : "", args);
            if (sys_msiexec(sys) && !(old_installer() && msi_schema(target) >= (old_installer() + 1) * 100)) {
                wsprintfA(cmd, "\"%s\" %s", sys, margs);
                ZeroMemory(&si, sizeof si); si.cb = sizeof si;
                if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) die("Windows Installer did not start.");
                CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
                return 0;
            }
            rex_path_join(instdir, "MSI\\MSIEXEC.EXE", target, MAX_PATH);
            if (GetFileAttributesA(target) == 0xFFFFFFFFUL) die("RetroExtender's Windows Installer (MSI\\MSIEXEC.EXE) is missing.");
            args = margs;
            msi = 1;
            ldr_trace("REXLDR package -> Windows Installer", margs, 0, 0);
        }
    }
    {   /* a compiled HTML help file: the system's HH.EXE, else RetroExtender's */
        static char hargs[1024]; int n = lstrlenA(target); char sys[MAX_PATH], *fp;
        if (n > 4 && n < 800 && !lstrcmpiA(target + n - 4, ".chm")) {
            wsprintfA(hargs, "\"%s\"", target);
            if (SearchPathA(NULL, "hh.exe", NULL, MAX_PATH, sys, &fp) && rexl_windows_file(sys)) {
                wsprintfA(cmd, "\"%s\" %s", sys, hargs);
                ZeroMemory(&si, sizeof si); si.cb = sizeof si;
                if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return 0; }
            }
            rex_path_join(instdir, "HH\\HH.EXE", target, MAX_PATH); args = hargs;
            if (GetFileAttributesA(target) == 0xFFFFFFFFUL) die("RetroExtender's help program (HH\\HH.EXE) is missing.");
        }
    }
    {   /* a package of today's Windows (rexpkg.c), or its manifest in a folder that is unpacked already */
        static const char *const px[] = { ".appx", ".msix", ".appxbundle", ".msixbundle", ".eappx", ".emsix", ".eappxbundle", ".emsixbundle", ".app", ".msb" }; const char *b = rex_basename(target), *e = strrchr(b, '.'); int i, pk = store;
        for (i = 0; e && i < 10; i++) if (!lstrcmpiA(e, px[i])) pk = 1;
        if (e && !pk && (!lstrcmpiA(b, "AppxManifest.xml") || !lstrcmpiA(b, "APPXMA~1.XML") || !lstrcmpiA(b, "REXAPPX.XML"))) pk = 2;
        if (pk) {
            char x[MAX_PATH];
            if (!(pk == 1 ? rexpkg_install(self, instdir, target, 0, x) : rexpkg_folder(self, instdir, target, x))) return 0;
            rex_strlcpy(target, x, MAX_PATH);
        }
    }
    {   /* a 16-bit starter with a 32-bit engine this system refuses (rexis5.c) */
        DWORD rc = 0; if (rexis5_run(self, target, args, &rc)) return (int)rc;
    }
    {   /* a program of the Windows folder that RetroExtender keeps a prepared
         * copy of (REXLDR /SHADOW): the copy runs */
        char sh[MAX_PATH], sd[MAX_PATH];
        if (rexl_windows_file(target)) {
            rex_path_join(instdir, "SHADOW", sd, MAX_PATH);
            rex_path_join(sd, rex_basename(target), sh, MAX_PATH);
            if (GetFileAttributesA(sh) != 0xFFFFFFFFUL && !shadow_file(instdir, target)) {
                ldr_trace("REXLDR runs the prepared copy", sh, 0, 0);
                rex_strlcpy(target, sh, MAX_PATH);
            }
        }
    }
    rex_dirname(target, targdir, MAX_PATH);
    rex_strlcpy(base, rex_basename(target), MAX_PATH);
    {
        const char *om = other_machine(target);
        if (om && !lstrcmpA(om, "x64")) return (int)rex64_run(self, instdir, target, targdir, args, nested);
        if (om) {
            char t[MAX_PATH + 256];
            wsprintfA(t, "%s is a 64-bit program (%s).\n\nThis Windows is a 32-bit one and cannot run it, with or without RetroExtender. Look for the program's 32-bit (x86) version.", base, om);
            die(t);
        }
    }
    if (!rex_stricmp(targdir, instdir) && !rex_stricmp(base, "REXRUND.EXE")) {
        /* it runs other programs' DLLs, and those load their runtime from
         * the folder of the running program first: not from RetroExtender's
         * own (whose copies are for REXLDR and REXCFG), but from a folder of
         * its own, where the runtime is put and kept up to date like beside
         * any program (measured on NT 3.1: "memchr could not be located in
         * NTDLL.DLL" from an MSVCRT.DLL there).  As MSI\MSIEXEC.EXE. */
        char rd[MAX_PATH], rt[MAX_PATH];
        rex_path_join(instdir, "RUND", rd, MAX_PATH);
        CreateDirectoryA(rd, NULL);
        rex_path_join(rd, base, rt, MAX_PATH);
        if (!file_newer(rt, target)) {
            char bk[MAX_PATH];
            rex_path_join(rd, "_REX\\REXRUND.EXE", bk, MAX_PATH);
            SetFileAttributesA(rt, FILE_ATTRIBUTE_NORMAL);
            if (CopyFileA(target, rt, FALSE)) DeleteFileA(bk);
        }
        if (GetFileAttributesA(rt) != 0xFFFFFFFFUL) { rex_strlcpy(target, rt, MAX_PATH); rex_strlcpy(targdir, rd, MAX_PATH); }
    }

    /* profile <target>.RXP */
    rex_replace_ext(target, REX_PROFILE_EXT, profile, MAX_PATH);
    if (no_profile(profile)) {
        /* a program started through REXLDR with no profile of its own gets
         * one: its description's settings if RetroExtender knows the
         * program, else the defaults (make_profile).  The programs this one
         * starts inherit the profile (REX_PROFILE), an installer's real
         * setup included. */
        SetEnvironmentVariableA("REX_PROFILE", NULL); g_starter[0] = 0;
        make_profile(instdir, target, profile, rex_detect_tier());
    } else {
        old_mode(instdir, target, profile);
    }
    system_again(instdir, profile);
    ini = rex_ini_load(profile);
    if (ini) {
        force_core  = rex_ini_get_bool(ini, REX_PROFILE_SECTION, "ForceCore", 1);
        auto_redir  = rex_ini_get_bool(ini, REX_PROFILE_SECTION, "AutoRedirect", 1);
        uni_redir   = (int)rex_ini_get_long(ini, REX_PROFILE_SECTION, "UniRedirect", -1);
    }
    /* UniRedirect: explicit 0/1, or auto (-1) => on only for the Win9x host */
    tier = rex_detect_tier();
    if (uni_redir < 0) uni_redir = (tier == REX_TIER_WIN9X);

    /* A program is prepared in its own folder (the original is kept in
     * _REX\) and runs from there: a twin in _REX\ finds neither the DLLs of
     * its folder ("Unable To Locate DLL mozglue.dll" - Firefox on NT 3.1)
     * nor the data files it reads beside its own path (Notepad++ 8.9 on NT
     * 3.51: "Load langs.xml failed!", it looked for langs.model.xml in
     * _REX\).  The twin stays for a folder that cannot be written (a CD),
     * and for a profile that asks for it (InPlace=0). */
    if (has_own_dlls(targdir) || !ini || rex_ini_get_bool(ini, REX_PROFILE_SECTION, "InPlace", 1)) {
        int prc;
        prep_window(target, 0);
        g_prep_ini = ini; g_prep_force = force_core; g_prep_auto = auto_redir; g_prep_uni = uni_redir; g_prep_set = 1;
        prc = prep_inplace(instdir, target);
        ldr_trace("REXLDR in place", target, (DWORD)prc, 0);
        if (g_nofit) ExitProcess(ERROR_DISK_FULL);           /* (it was said; as it is, it cannot run here) */
        if (prc == 0 || prc == 1) { inplace = 1; goto launch; }
        if (prc == 5) {                                      /* on a CD: its copy runs, and is told it is the original */
            char cd[MAX_PATH];
            if (rexcd_dir(target, instdir, cd)) {
                rex_path_join(cd, base, twin, MAX_PATH);
                if (GetFileAttributesA(twin) != 0xFFFFFFFFUL) {
                    if (ini) rex_ini_free(ini);
                    rex_replace_ext(twin, REX_PROFILE_EXT, profile, MAX_PATH); old_mode(instdir, twin, profile); ini = rex_ini_load(profile);
                    g_prep_ini = ini;                         /* (what is prepared later asks it too) */
                    inplace = 2; goto launch;
                }
            }
        }
        /* refused (system folder) or not writable: the twin below */
    }

    /* twin path  <targdir>\_REX\<base> */
    rex_path_join(targdir, "_REX", twindir, MAX_PATH);
    CreateDirectoryA(twindir, NULL);
    rex_path_join(twindir, base, twin, MAX_PATH);

    /* deploy runtime DLLs next to the twin */
    rex_path_join(instdir, "REXSHIM.DLL", shimsrc, MAX_PATH);
    rex_path_join(twindir, "REXSHIM.DLL", shimdst, MAX_PATH);
    CopyFileA(shimsrc, shimdst, FALSE);
    if (force_core) {
        rex_path_join(instdir, "REXCORE.DLL", coresrc, MAX_PATH);
        rex_path_join(twindir, "REXCORE.DLL", coredst, MAX_PATH);
        CopyFileA(coresrc, coredst, FALSE);
    }

    deploy_rosrt(instdir, twindir, tier, tier == REX_TIER_WIN9X, target);

    /* (re)patch the twin if missing or stale */
    if (!file_newer(twin, target) || !file_newer(twin, shimsrc) || !file_newer(twin, self)) {   /* (also after an update of RetroExtender) */
        char err[200];
        int rc = patch_one(target, twin, ini, instdir, twindir, force_core, auto_redir, uni_redir, tier, err, sizeof err);
        if (rc != REXPE_OK && rc != REXPE_ERR_NOTFOUND) {
            char m[300 + MAX_PATH];
            DWORD sc, bs, fc = 1, tc; char rt[4];
            wsprintfA(m, "Could not prepare %s:\n%s\n(%s)", target, rexpe_strerror(rc), err);
            if (rc == REXPE_ERR_WRITE) {                      /* the usual reason, in plain words (C runtime functions keep no Windows error) */
                rt[0] = instdir[0]; rt[1] = ':'; rt[2] = '\\'; rt[3] = 0;
                if (instdir[1] == ':' && GetDiskFreeSpaceA(rt, &sc, &bs, &fc, &tc) && (fc / 2) * ((sc * bs) / 512) < 40UL * 1024) wsprintfA(m, "There is not enough free space on drive %s to prepare\n%s.\n\nFree some space (at least 40 MB) and start the program again.", rt, target);
            }
            die(m);
        }
        if (rc == REXPE_ERR_NOTFOUND)       /* nothing to redirect: run as-is */
            CopyFileA(target, twin, FALSE);
        else to_disk(twin);
    }

launch:
    if (inplace == 1) rex_strlcpy(twin, target, MAX_PATH);
    {   /* Program Manager's File / Run makes the started program's folder the
         * current one.  That was REXLDR's own, where no program expects to be
         * (measured on NT 3.1: a game that starts "./GameModule.elb" ended at
         * once, another one did not find its settings).  A folder somebody
         * chose - a shortcut's, a command prompt's - stays. */
        char cur[MAX_PATH], own[MAX_PATH]; int k;
        rex_strlcpy(own, instdir, MAX_PATH); k = lstrlenA(own); if (k > 3 && own[k - 1] == '\\') own[k - 1] = 0;
        if (inplace && !nested && GetCurrentDirectoryA(MAX_PATH, cur) && !lstrcmpiA(cur, own) && targdir[0] && lstrcmpiA(targdir, own)) {
            SetCurrentDirectoryA(targdir); ldr_trace("REXLDR: the program's own folder is the current one", targdir, 0, 0);
        }
    }
    if (!nested) { g_beside = 1; com_servers(instdir); type_libs(instdir); perf_libs(); msi_service(instdir, 0); g_beside = 0; }
    if (!nested) explorer_set(self, instdir, target, targdir);
    rexg_end();
    if (!nested) {
        int simd = rex_simd_start();
        if (simd) ldr_trace(simd == 1 ? "REXLDR: WINSIMD was not running - started" : "REXLDR: WINSIMD is not running and could not be started", "", GetLastError(), 0);
#ifndef REX_CONSOLE
        if (simd == 2) MessageBoxA(NULL, "WINSIMD, the driver that switches the processor's SSE instructions on, is installed but not running.\n\n"
            "Many programs of today end at once without it. Restart Windows, then start the program again. The program is tried now all the same.", REX_NAME, MB_ICONWARNING | MB_OK);
#endif
    }
    /* the programs this one starts, and the DLLs it loads at run time, are
     * prepared the same way on demand by REXCORE (REX_LDR names this file) */
    SetEnvironmentVariableA("REX_LDR", self);

    /* environment + launch */
    temp_room(inplace == 2 ? target : twin, ini);
    SetEnvironmentVariableA("REX_PROFILE", profile); rex_strlcpy(g_starter, profile, MAX_PATH);
    if (args && *args) wsprintfA(cmd, "\"%s\" %s", inplace == 2 ? target : twin, args);
    else               wsprintfA(cmd, "\"%s\" ", inplace == 2 ? target : twin);     /* the blank: as Explorer starts a program ("%1" %*). PopCap's trial games look
                                                                                    * for it behind the name, and passed the quotation mark on without it */

    ZeroMemory(&si, sizeof si); si.cb = sizeof si;
    ZeroMemory(&pi, sizeof pi);
#ifdef REX_CONSOLE
    {   /* a text program: in this console, with its input and output; its exit code is this program's */
        int con = is_console(twin), inh = !con && std_handles(&si); DWORD code = 0;     /* (a window program that writes into a file or a pipe: VS Code and other Electron programs as Node.js) */
        if (con) SetConsoleCtrlHandler(ctrl_c, TRUE);
        if (!CreateProcessA(twin, cmd, NULL, NULL, TRUE, rexpp_flags(0), NULL, inplace ? NULL : twindir, &si, &pi) &&
            (GetLastError() != ERROR_BAD_EXE_FORMAT || !fresh_copy(twin) || !CreateProcessA(twin, cmd, NULL, NULL, TRUE, rexpp_flags(0), NULL, inplace ? NULL : twindir, &si, &pi))) no_start(twin);
        note_start(&pi);
        CloseHandle(pi.hThread);
        if (con || nested || inh) { rexldr_wait(pi.hProcess); if (!GetExitCodeProcess(pi.hProcess, &code)) code = 0; }
        CloseHandle(pi.hProcess);
        if (ini) rex_ini_free(ini);
        return (int)code;
    }
#endif
    {
        BOOL inh = std_handles(&si);
        /* twin as lpApplicationName: NT 3.1's CreateProcess does not unquote argv[0] */
        if (!CreateProcessA(twin, cmd, NULL, NULL, inh, rexpp_flags(0), NULL, inplace ? NULL : twindir, &si, &pi) &&
            (GetLastError() != ERROR_BAD_EXE_FORMAT || !fresh_copy(twin) || !CreateProcessA(twin, cmd, NULL, NULL, inh, rexpp_flags(0), NULL, inplace ? NULL : twindir, &si, &pi)))
            no_start(twin);
        note_start(&pi);
        /* a command file that starts a console program goes on when that has
         * ended, and looks at its exit code */
        if (inh || console_exe(twin)) nested = 1;
    }
    if (!nested) note_start_box(self, profile);
    bring_front(&pi);
    CloseHandle(pi.hThread);
    {
        DWORD code = 0;
        char rd[MAX_PATH];
        int rosmsi;
        rex_path_join(instdir, "MSI", rd, MAX_PATH);
        rosmsi = msi || (!lstrcmpiA(base, "MSIEXEC.EXE") && under_dir(target, rd));
        if (nested || rosmsi) {
            rexldr_wait(pi.hProcess);
            if (!GetExitCodeProcess(pi.hProcess, &code)) code = 0;
            if (rosmsi) msi_uninst_fix(self, instdir);
        }
        CloseHandle(pi.hProcess);
        if (ini) rex_ini_free(ini);
        return (int)code;
    }
}

#ifdef REX_CONSOLE
int main(void)
{
    char *c = GetCommandLineA();
    if (*c == '"') { c++; while (*c && *c != '"') c++; if (*c) c++; } else while (*c && *c != ' ' && *c != '\t') c++;
    while (*c == ' ' || *c == '\t') c++;
    return WinMain(GetModuleHandleA(NULL), NULL, c, SW_SHOWNORMAL);
}
#endif
