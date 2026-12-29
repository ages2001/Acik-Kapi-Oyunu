/*
 * rexdwsys.c - RetroExtender DirectWrite (REXDW.DLL): what Wine's dwrite expects from the system
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine's dwrite assumes a Windows 7 class system in three places.  This file
 * answers them with what every target of RetroExtender has:
 *
 *  1. The system font collection.  Wine reads the font list from
 *     HKLM\Software\Microsoft\Windows NT\CurrentVersion\Fonts and expects
 *     file names relative to <windows>\Fonts.  Older systems differ:
 *       - Windows 95/98/ME keep the list under ...\Windows\CurrentVersion\Fonts;
 *       - Windows NT 3.x lists .FOT files (the "font resource" stubs made by
 *         CreateScalableFontResource) that live in <windows>\SYSTEM; the
 *         TrueType file is named inside the stub (NE resource type 0xCC);
 *       - a file without a path may be in <windows>\Fonts, the system
 *         directory or <windows>\SYSTEM.
 *     rexdw_system_font_paths() returns the TrueType/OpenType files of all
 *     of these, plus the fonts of RetroExtender's REXFONTS folder that
 *     REXSHIM gives GDI there: all of them before Windows 2000, the
 *     stand-ins for Segoe UI and its signs (REXUI*, REXSYM, SEG*) on
 *     2000 and XP.  The folder is beside REXDW.DLL, or some folders up
 *     (REX64\SYSTEM64), or beside the loader (REX_LDR).
 *
 *  2. GetFontRealizationInfo / GetFontFileInfo / GetFontFileData.  These
 *     undocumented gdi32 functions (Vista and later) tell dwrite which font
 *     file a device context's font comes from; IDWriteGdiInterop::
 *     CreateFontFaceFromHdc is built on them.  Here they are implemented
 *     with GetFontData(): the selected font's file is read into memory once
 *     and served as a "memory font" (empty path).
 *
 *  3. wcstok_s, which the msvcrt.dll of these systems does not export
 *     (compat/rexdw_pre.h maps the name to rexdw_wcstok_s).
 *
 * Only ANSI system calls are used, so the file behaves the same on the
 * DOS-based and the NT-based hosts.
 */
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/* ------------------------------------------------------------------ */
/* 1. system font files                                                 */
/* ------------------------------------------------------------------ */

static int exists_a(const char *p)
{
    DWORD a = GetFileAttributesA(p);
    return a != 0xFFFFFFFFUL && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static int has_dir(const char *p)
{
    for (; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') return 1;
    return 0;
}

static int ext_is(const char *p, const char *ext)      /* ext with the dot, upper case */
{
    size_t n = strlen(p), e = strlen(ext), i;
    if (n < e) return 0;
    for (i = 0; i < e; i++) {
        char c = p[n - e + i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        if (c != ext[i]) return 0;
    }
    return 1;
}

/* a bare file name -> the first of the usual font places that has it */
static int locate(const char *name, const char *first_dir, char *out)
{
    char win[MAX_PATH], sys[MAX_PATH];
    const char *dirs[5]; const char *subs[5]; int n = 0, i;

    if (has_dir(name)) {
        if (strlen(name) >= MAX_PATH) return 0;
        strcpy(out, name);
        return exists_a(out);
    }
    if (!GetWindowsDirectoryA(win, MAX_PATH - 16)) win[0] = 0;
    if (!GetSystemDirectoryA(sys, MAX_PATH - 16)) sys[0] = 0;
    if (first_dir && *first_dir) { dirs[n] = first_dir; subs[n++] = ""; }
    if (win[0]) { dirs[n] = win; subs[n++] = "\\Fonts"; }
    if (sys[0]) { dirs[n] = sys; subs[n++] = ""; }
    if (win[0]) { dirs[n] = win; subs[n++] = "\\SYSTEM"; }
    if (win[0]) { dirs[n] = win; subs[n++] = ""; }
    for (i = 0; i < n; i++) {
        if (strlen(dirs[i]) + strlen(subs[i]) + strlen(name) + 2 > MAX_PATH) continue;
        strcpy(out, dirs[i]); strcat(out, subs[i]);
        if (out[0] && out[strlen(out) - 1] != '\\') strcat(out, "\\");
        strcat(out, name);
        if (exists_a(out)) return 1;
    }
    return 0;
}

/* the TrueType file a .FOT stub stands for: NE resource of type 0xCC */
static int fot_target(const char *fot, char *name, int cap)
{
    HANDLE h; BYTE b[4096]; DWORD got = 0, ne, rs, p; int sh, ok = 0;

    h = CreateFileA(fot, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (!ReadFile(h, b, sizeof b, &got, NULL)) got = 0;
    CloseHandle(h);
    if (got < 0x40 || b[0] != 'M' || b[1] != 'Z') return 0;
    ne = b[0x3C] | (b[0x3D] << 8) | ((DWORD)b[0x3E] << 16) | ((DWORD)b[0x3F] << 24);
    if (ne + 0x28 > got || b[ne] != 'N' || b[ne + 1] != 'E') return 0;
    rs = ne + (b[ne + 0x24] | (b[ne + 0x25] << 8));
    if (rs + 2 > got) return 0;
    sh = b[rs] | (b[rs + 1] << 8);
    if (sh > 12) return 0;
    for (p = rs + 2; p + 8 <= got; ) {
        DWORD type = b[p] | (b[p + 1] << 8), cnt = b[p + 2] | (b[p + 3] << 8), i;
        if (!type) break;
        p += 8;
        for (i = 0; i < cnt && p + 12 <= got; i++, p += 12) {
            DWORD off = (DWORD)(b[p] | (b[p + 1] << 8)) << sh, len = (DWORD)(b[p + 2] | (b[p + 3] << 8)) << sh, k;
            if (type != 0x80CC || ok || off >= got) continue;
            for (k = 0; k < len && off + k < got && k < (DWORD)cap - 1 && b[off + k]; k++) name[k] = (char)b[off + k];
            name[k] = 0;
            ok = k > 0;
        }
    }
    return ok;
}

struct pathlist { WCHAR **v; unsigned n, cap; };

static void add_path(struct pathlist *l, const char *path)
{
    WCHAR w[MAX_PATH], **nv; unsigned i; size_t len;

    if (!ext_is(path, ".TTF") && !ext_is(path, ".TTC") && !ext_is(path, ".OTF")) return;
    if (!MultiByteToWideChar(CP_ACP, 0, path, -1, w, MAX_PATH)) return;
    for (i = 0; i < l->n; i++) if (!_wcsicmp(l->v[i], w)) return;
    if (l->n == l->cap) {
        unsigned nc = l->cap ? l->cap * 2 : 64;
        if (!(nv = realloc(l->v, nc * sizeof *nv))) return;
        l->v = nv; l->cap = nc;
    }
    len = (wcslen(w) + 1) * sizeof(WCHAR);
    if (!(l->v[l->n] = malloc(len))) return;
    memcpy(l->v[l->n++], w, len);
}

static void add_registered(struct pathlist *l, const char *value)
{
    char path[MAX_PATH], ttf[MAX_PATH], dir[MAX_PATH]; int i;

    if (!*value || strlen(value) >= MAX_PATH) return;
    if (!locate(value, NULL, path)) return;
    if (ext_is(path, ".FOT")) {
        if (!fot_target(path, ttf, sizeof ttf)) return;
        strcpy(dir, path);
        for (i = (int)strlen(dir) - 1; i >= 0 && dir[i] != '\\' && dir[i] != '/'; i--) ;
        dir[i < 0 ? 0 : i] = 0;
        if (!locate(ttf, dir, path)) return;
    }
    add_path(l, path);
}

static const char *const fonts_keys[] = {
    "Software\\Microsoft\\Windows NT\\CurrentVersion\\Fonts",
    "Software\\Microsoft\\Windows\\CurrentVersion\\Fonts",
};

/* when the font list last changed.  dwrite builds its system font set when
 * this is newer than what it has (it starts with zero); Windows 95/98/ME
 * keep no time for registry keys, so "never" becomes "once". */
void rexdw_system_fonts_mtime(FILETIME *mtime)
{
    HKEY k = NULL; int i;

    memset(mtime, 0, sizeof *mtime);
    for (i = 0; i < 2; i++)
        if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, fonts_keys[i], 0, KEY_READ, &k) && k) {
            FILETIME ft; memset(&ft, 0, sizeof ft);
            if (!RegQueryInfoKeyA(k, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &ft) &&
                CompareFileTime(&ft, mtime) > 0) *mtime = ft;
            RegCloseKey(k); k = NULL;
        }
    if (!mtime->dwLowDateTime && !mtime->dwHighDateTime) mtime->dwLowDateTime = 1;
}

extern IMAGE_DOS_HEADER __ImageBase;

/* The Windows version this really is.  In a package REXDW.DLL is bound like
 * the program's own files, so GetVersion gives it the compatibility mode's
 * version (Firefox 115 runs in Windows 7 mode); REXCORE knows the real one. */
static DWORD host_version(void)
{
    typedef DWORD (WINAPI *HV)(void);
    HMODULE core = GetModuleHandleA("REXCORE.DLL");
    HV hv = core ? (HV)GetProcAddress(core, "RexHostVersion") : NULL;
#ifdef _WIN64
    /* (an x64 program on 32-bit Windows, REX64: there is no REXCORE, and it is told "10" - fonts that Windows has itself come first anyway) */
    if (!hv) return 5;
#endif
    return hv ? hv() : GetVersion();
}

/* has this Windows a font with Chinese or Japanese signs of its own?  (2000 and XP: only when East Asian languages are installed) */
static int has_cjk(const struct pathlist *l)
{
    static const WCHAR *const f[] = { L"SIMSUN", L"MSYH", L"MINGLIU", L"MSJH", L"MSGOTHIC", L"MSMINCHO", L"MEIRYO", L"GULIM", L"BATANG", L"MALGUN" }; unsigned i, k, n;
    for (i = 0; i < l->n; i++) {
        const WCHAR *p = l->v[i], *q = p; while (*p) if (*p++ == '\\') q = p;
        for (k = 0; k < sizeof f / sizeof *f; k++) { for (n = 0; f[k][n] && (q[n] == f[k][n] || (q[n] >= 'a' && q[n] <= 'z' && q[n] - 32 == f[k][n])); n++) ; if (!f[k][n]) return 1; }
    }
    return 0;
}

static int begins(const char *s, const char *t) { while (*t) { char c = *s++; if (c >= 'a' && c <= 'z') c -= 32; if (c != *t++) return 0; } return 1; }
static int rex_fontdir(char *dir)                              /* RetroExtender's REXFONTS folder, with \ at the end */
{
    int n, up;

    n = (int)GetModuleFileNameA((HMODULE)&__ImageBase, dir, MAX_PATH - 24);
    for (up = 0; up < 3 && n > 0; up++) {
        while (n > 0 && dir[n - 1] != '\\') n--;
        if (n <= 0) break;
        strcpy(dir + n, "REXFONTS");
        if (GetFileAttributesA(dir) != 0xFFFFFFFFUL) { strcat(dir, "\\"); return 1; }
        dir[--n] = 0;
    }
    n = (int)GetEnvironmentVariableA("REX_LDR", dir, MAX_PATH - 24);
    if (n <= 0 || n >= MAX_PATH - 24) return 0;
    while (n > 0 && dir[n - 1] != '\\') n--;
    if (n <= 0) return 0;
    strcpy(dir + n, "REXFONTS");
    if (GetFileAttributesA(dir) == 0xFFFFFFFFUL) return 0;
    strcat(dir, "\\");
    return 1;
}

HRESULT rexdw_system_font_paths(WCHAR ***ret, unsigned int *ret_count)
{
    struct pathlist l; int i; DWORD v = host_version();

    memset(&l, 0, sizeof l);
    for (i = 0; i < 2; i++) {
        HKEY k; DWORD idx;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, fonts_keys[i], 0, KEY_READ, &k) || !k) continue;
        for (idx = 0; ; idx++) {
            char name[512], data[MAX_PATH * 2]; DWORD nn = sizeof name, dn = sizeof data - 1, type = 0; LONG r;
            r = RegEnumValueA(k, idx, name, &nn, NULL, &type, (BYTE *)data, &dn);
            if (r == ERROR_MORE_DATA) continue;
            if (r) break;
            data[dn < sizeof data ? dn : sizeof data - 1] = 0;
            if (type == REG_SZ && name[0] != '@') add_registered(&l, data);
        }
        RegCloseKey(k);
    }
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 6) {
        char dir[MAX_PATH], pat[MAX_PATH], path[MAX_PATH]; WIN32_FIND_DATAA fd; HANDLE f; int few = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 5 && l.n >= 20, cjk = has_cjk(&l);
        if (rex_fontdir(dir)) {
            strcpy(pat, dir); strcat(pat, "*.TTF");
            f = FindFirstFileA(pat, &fd);
            if (f != INVALID_HANDLE_VALUE) {
                do {
                    if (few && !begins(fd.cFileName, "REXUI") && !begins(fd.cFileName, "REXSY") && !begins(fd.cFileName, "SEG") && (cjk || !begins(fd.cFileName, "WQY"))) continue;
                    if (strlen(dir) + strlen(fd.cFileName) < MAX_PATH) {
                        strcpy(path, dir); strcat(path, fd.cFileName);
                        add_path(&l, path);
                    }
                } while (FindNextFileA(f, &fd));
                FindClose(f);
            }
        }
    }
    *ret = l.v;
    *ret_count = l.n;
    return S_OK;
}

/* ------------------------------------------------------------------ */
/* 2. the font file behind a device context's font                      */
/* ------------------------------------------------------------------ */

struct font_realization_info
{
    DWORD size;
    DWORD flags;
    DWORD cache_num;
    DWORD instance_id;
    DWORD file_count;
    WORD  face_index;
    WORD  simulations;
};

struct font_fileinfo
{
    FILETIME writetime;
    LARGE_INTEGER size;
    WCHAR path[1];
};

static struct fontblob { BYTE *data; DWORD size; } *g_blobs;
static unsigned g_nblobs, g_capblobs;
static CRITICAL_SECTION g_blob_cs;

void rexdw_dbg_init(void);         /* rexdw.c */
void rexdw_sys_init(void)            /* called once, from the DLL entry point (rexdwcrt.c) */
{
    rexdw_dbg_init();
    InitializeCriticalSection(&g_blob_cs);
}

#define TAG(a,b,c,d) ((DWORD)(BYTE)(a) | ((DWORD)(BYTE)(b) << 8) | ((DWORD)(BYTE)(c) << 16) | ((DWORD)(BYTE)(d) << 24))
static DWORD be32(const BYTE *p) { return ((DWORD)p[0] << 24) | ((DWORD)p[1] << 16) | ((DWORD)p[2] << 8) | p[3]; }
static WORD  be16(const BYTE *p) { return (WORD)((p[0] << 8) | p[1]); }

/* table `tag` (big-endian text order) of the face whose directory is at `dir` */
static const BYTE *find_table(const BYTE *d, DWORD size, DWORD dir, const char *tag, DWORD *len)
{
    DWORD n, i;
    if (dir + 12 > size) return NULL;
    n = be16(d + dir + 4);
    for (i = 0; i < n && dir + 12 + (i + 1) * 16 <= size; i++) {
        const BYTE *r = d + dir + 12 + i * 16;
        if (!memcmp(r, tag, 4)) {
            DWORD off = be32(r + 8), l = be32(r + 12);
            if (off > size || l > size - off) return NULL;
            *len = l;
            return d + off;
        }
    }
    return NULL;
}

BOOL WINAPI GetFontRealizationInfo(HDC hdc, struct font_realization_info *info)
{
    DWORD size, table = TAG('t','t','c','f'), dir = 0; BYTE *data; unsigned i, id = 0; WORD face = 0, sim = 0;
    TEXTMETRICA tm; const BYTE *os2; DWORD os2len;

    if (!info) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    size = GetFontData(hdc, table, 0, NULL, 0);
    if (size == GDI_ERROR) { table = 0; size = GetFontData(hdc, 0, 0, NULL, 0); }
    if (size == GDI_ERROR || size < 12) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }   /* not a TrueType font */
    if (!(data = malloc(size))) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    if (GetFontData(hdc, table, 0, data, size) != size) { free(data); SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }

    if (table && size >= 16 && !memcmp(data, "ttcf", 4)) {
        /* which face of the collection: the one whose 'name' table is the selected font's */
        DWORD nfaces = be32(data + 8), want, k; BYTE *name = NULL;
        want = GetFontData(hdc, TAG('n','a','m','e'), 0, NULL, 0);
        if (want != GDI_ERROR && want && (name = malloc(want)) && GetFontData(hdc, TAG('n','a','m','e'), 0, name, want) != want) { free(name); name = NULL; }
        dir = size >= 16 ? be32(data + 12) : 0;
        for (k = 0; name && k < nfaces && 12 + (k + 1) * 4 <= size; k++) {
            DWORD d = be32(data + 12 + k * 4), l = 0; const BYTE *t = find_table(data, size, d, "name", &l);
            if (t && l == want && !memcmp(t, name, want)) { face = (WORD)k; dir = d; break; }
        }
        free(name);
    }
    /* simulations: bold or italic asked of a face that is neither */
    if (GetTextMetricsA(hdc, &tm) && (os2 = find_table(data, size, dir, "OS/2", &os2len)) && os2len >= 64) {
        WORD weight = be16(os2 + 4), sel = be16(os2 + 62);
        if (tm.tmWeight >= 600 && weight < 600 && !(sel & 0x20)) sim |= 1;   /* DWRITE_FONT_SIMULATIONS_BOLD */
        if (tm.tmItalic && !(sel & 0x01)) sim |= 2;                        /* DWRITE_FONT_SIMULATIONS_OBLIQUE */
    }

    EnterCriticalSection(&g_blob_cs);
    for (i = 0; i < g_nblobs; i++)
        if (g_blobs[i].size == size && !memcmp(g_blobs[i].data, data, size)) { id = i + 1; break; }
    if (!id) {
        if (g_nblobs == g_capblobs) {
            unsigned nc = g_capblobs ? g_capblobs * 2 : 16;
            struct fontblob *nb = realloc(g_blobs, nc * sizeof *nb);
            if (nb) { g_blobs = nb; g_capblobs = nc; }
        }
        if (g_nblobs < g_capblobs) {
            g_blobs[g_nblobs].data = data; g_blobs[g_nblobs].size = size;
            id = ++g_nblobs; data = NULL;
        }
    }
    LeaveCriticalSection(&g_blob_cs);
    free(data);
    if (!id) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }

    info->flags = 0;
    info->cache_num = id;
    info->instance_id = id;
    if (info->size >= sizeof *info) {
        info->file_count = 1;
        info->face_index = face;
        info->simulations = sim;
    }
    return TRUE;
}

BOOL WINAPI GetFontFileInfo(DWORD instance_id, DWORD file_index, struct font_fileinfo *info, SIZE_T size, SIZE_T *needed)
{
    DWORD fsize = 0; int ok = 0;

    EnterCriticalSection(&g_blob_cs);
    if (instance_id && instance_id <= g_nblobs && !file_index) { fsize = g_blobs[instance_id - 1].size; ok = 1; }
    LeaveCriticalSection(&g_blob_cs);
    if (!ok) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (needed) *needed = sizeof *info;
    if (!info || size < sizeof *info) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    memset(info, 0, sizeof *info);
    info->size.QuadPart = fsize;       /* path stays empty: a font kept in memory */
    return TRUE;
}

BOOL WINAPI GetFontFileData(DWORD instance_id, DWORD file_index, UINT64 offset, void *buff, SIZE_T buff_size)
{
    BOOL ok = FALSE;

    EnterCriticalSection(&g_blob_cs);
    if (instance_id && instance_id <= g_nblobs && !file_index) {
        struct fontblob *b = &g_blobs[instance_id - 1];
        if (offset <= b->size && buff_size <= b->size - offset) {
            memcpy(buff, b->data + (size_t)offset, buff_size);
            ok = TRUE;
        }
    }
    LeaveCriticalSection(&g_blob_cs);
    if (!ok) SetLastError(ERROR_INVALID_PARAMETER);
    return ok;
}

/* ------------------------------------------------------------------ */
/* 3. C runtime                                                         */
/* ------------------------------------------------------------------ */

wchar_t *rexdw_wcstok_s(wchar_t *str, const wchar_t *delim, wchar_t **ctx)
{
    wchar_t *ret;

    if (!delim || !ctx || (!str && !*ctx)) return NULL;
    if (!str) str = *ctx;
    while (*str && wcschr(delim, *str)) str++;
    if (!*str) { *ctx = str; return NULL; }
    ret = str++;
    while (*str && !wcschr(delim, *str)) str++;
    if (*str) *str++ = 0;
    *ctx = str;
    return ret;
}
