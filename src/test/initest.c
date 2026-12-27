/*
 * initest.c - RetroExtender probe: profile (.INI) files in UTF-16
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * INITEST output-file [s]
 * INITEST output-file s|h w FILE SECTION KEY VALUE [SECTION KEY VALUE ...]
 *
 * Writes one INI file in UTF-16LE with a byte order mark and one in ANSI
 * (next to the output file), then reads both with GetPrivateProfileIntW /
 * StringW / StringA / SectionW, adds a key with WritePrivateProfileStringW
 * and shows how the file starts afterwards.  With "s" the functions come
 * from REXSHIM.DLL in the probe's folder, otherwise from KERNEL32.
 * Installers made with Unicode NSIS keep their page descriptions in such
 * files (InstallOptions: ioSpecial.ini).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *out;
static HMODULE dll;
static FARPROC fn(const char *name)
{
    FARPROC f = dll ? GetProcAddress(dll, name) : NULL;
    if (!f) f = GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), name);
    return f;
}
typedef UINT (WINAPI *P_INTW)(LPCWSTR, LPCWSTR, INT, LPCWSTR);
typedef DWORD (WINAPI *P_STRW)(LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR, DWORD, LPCWSTR);
typedef DWORD (WINAPI *P_STRA)(LPCSTR, LPCSTR, LPCSTR, LPSTR, DWORD, LPCSTR);
typedef DWORD (WINAPI *P_SECW)(LPCWSTR, LPWSTR, DWORD, LPCWSTR);
typedef BOOL (WINAPI *P_WRW)(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR);
typedef DWORD (WINAPI *P_SECA)(LPCSTR, LPSTR, DWORD, LPCSTR);
typedef UINT (WINAPI *P_INTA)(LPCSTR, LPCSTR, INT, LPCSTR);
typedef BOOL (WINAPI *P_WRA)(LPCSTR, LPCSTR, LPCSTR, LPCSTR);

static const WCHAR BODY[] = L"[Settings]\r\nNumFields=3\r\nRect=1044\r\n[Field 1]\r\nType=bitmap\r\nText=\x011Fi\x015F.bmp\r\nLeft=0\r\n";

static void head(const char *path)
{
    FILE *f = fopen(path, "rb"); unsigned char b[16]; int n, i; long sz;
    if (!f) { fprintf(out, "  file: cannot open\n"); return; }
    n = (int)fread(b, 1, sizeof b, f); fseek(f, 0, SEEK_END); sz = ftell(f); fclose(f);
    fprintf(out, "  file: %ld bytes, starts", sz);
    for (i = 0; i < n; i++) fprintf(out, " %02X", b[i]);
    fprintf(out, "\n");
}
static void narrow(const WCHAR *w, char *a, int cap)
{
    int i;
    for (i = 0; w[i] && i < cap - 1; i++) a[i] = w[i] < 0x80 ? (char)w[i] : '?';
    a[i] = 0;
}
static void one(const char *path, const char *what)
{
    WCHAR wp[MAX_PATH], w[128], sec[256]; char a[128], t[128]; DWORD n; UINT v; BOOL ok; int i;
    P_INTW gi = (P_INTW)fn("GetPrivateProfileIntW"); P_STRW gs = (P_STRW)fn("GetPrivateProfileStringW");
    P_STRA ga = (P_STRA)fn("GetPrivateProfileStringA"); P_SECW gx = (P_SECW)fn("GetPrivateProfileSectionW");
    P_WRW wr = (P_WRW)fn("WritePrivateProfileStringW");
    MultiByteToWideChar(CP_ACP, 0, path, -1, wp, MAX_PATH);
    fprintf(out, "%s: %s\n", what, path);
    head(path);
    v = gi(L"Settings", L"NumFields", -1, wp);
    fprintf(out, "  GetPrivateProfileIntW(Settings, NumFields) = %d (3 expected)\n", (int)v);
    w[0] = 0; n = gs(L"Field 1", L"Type", L"(default)", w, 128, wp); narrow(w, t, sizeof t);
    fprintf(out, "  GetPrivateProfileStringW(Field 1, Type) = %lu '%s' (6 'bitmap' expected)\n", n, t);
    w[0] = 0; n = gs(L"Field 1", L"Text", L"", w, 128, wp);
    fprintf(out, "  GetPrivateProfileStringW(Field 1, Text) = %lu chars:", n);
    for (i = 0; i < (int)n && i < 8; i++) fprintf(out, " %04X", w[i]);
    fprintf(out, "\n");
    a[0] = 0; n = ga("Settings", "Rect", "(default)", a, sizeof a, path);
    fprintf(out, "  GetPrivateProfileStringA(Settings, Rect) = %lu '%s' (4 '1044' expected)\n", n, a);
    memset(sec, 0, sizeof sec); n = gx(L"Settings", sec, 256, wp); narrow(sec, t, sizeof t);
    fprintf(out, "  GetPrivateProfileSectionW(Settings) = %lu, first '%s'\n", n, t);
    SetLastError(0); ok = wr(L"Settings", L"RTL", L"0", wp);
    fprintf(out, "  WritePrivateProfileStringW(Settings, RTL, 0) = %d err=%lu\n", ok, GetLastError());
    wr(NULL, NULL, NULL, wp);
    head(path);
    v = gi(L"Settings", L"RTL", -1, wp);
    fprintf(out, "  read back RTL = %d (0 expected), NumFields = %d (3 expected)\n", (int)v, (int)gi(L"Settings", L"NumFields", -1, wp));
}
/* section names and structures (Windows 95 / NT 4.0; NT 3.1 has neither) */
typedef DWORD (WINAPI *P_SNW)(LPWSTR, DWORD, LPCWSTR);
typedef DWORD (WINAPI *P_SNA)(LPSTR, DWORD, LPCSTR);
typedef BOOL (WINAPI *P_STW)(LPCWSTR, LPCWSTR, LPVOID, UINT, LPCWSTR);
typedef BOOL (WINAPI *P_STA)(LPCSTR, LPCSTR, LPVOID, UINT, LPCSTR);
static void listw(const char *what, DWORD r, const WCHAR *w, DWORD n)
{
    DWORD i;
    fprintf(out, "  %s = %lu:", what, r);
    for (i = 0; i < n; i++) if (w[i]) fputc(w[i] < 0x80 ? (char)w[i] : '?', out); else fprintf(out, "|");
    fprintf(out, "\n");
}
static void names(const char *path)
{
    P_SNW nw = (P_SNW)fn("GetPrivateProfileSectionNamesW"); P_SNA na = (P_SNA)fn("GetPrivateProfileSectionNamesA");
    P_STW rw = (P_STW)fn("GetPrivateProfileStructW"), ww = (P_STW)fn("WritePrivateProfileStructW");
    P_STA ra = (P_STA)fn("GetPrivateProfileStructA"), wa = (P_STA)fn("WritePrivateProfileStructA");
    P_WRW wr = (P_WRW)fn("WritePrivateProfileStringW");
    WCHAR wp[MAX_PATH], w[64]; char a[64]; BYTE d[5], b[8]; DWORD r; BOOL ok; int i;
    MultiByteToWideChar(CP_ACP, 0, path, -1, wp, MAX_PATH);
    if (!nw || !na || !rw || !ww || !ra || !wa) { fprintf(out, "  section names, structures: not exported here\n"); return; }
    memset(w, 0x55, sizeof w); r = nw(w, 64, wp); listw("GetPrivateProfileSectionNamesW, 64 characters", r, w, 20);
    memset(w, 0x55, sizeof w); r = nw(w, 12, wp); listw("GetPrivateProfileSectionNamesW, 12 characters", r, w, 12);
    memset(a, 0x55, sizeof a); r = na(a, 64, path); for (i = 0; i < 64; i++) w[i] = (BYTE)a[i]; listw("GetPrivateProfileSectionNamesA, 64 characters", r, w, 20);
    d[0] = 1; d[1] = 0xAB; d[2] = 0xFF; d[3] = 0; d[4] = 0x80;
    SetLastError(0); ok = ww(L"Place", L"Window", d, 5, wp); fprintf(out, "  WritePrivateProfileStructW = %d err=%lu\n", ok, GetLastError());
    { P_STRA ga = (P_STRA)fn("GetPrivateProfileStringA"); a[0] = 0; ga("Place", "Window", "", a, sizeof a, path); fprintf(out, "  as text '%s' (01ABFF00802B expected)\n", a); }
    memset(b, 0, sizeof b); SetLastError(0); ok = rw(L"Place", L"Window", b, 5, wp); fprintf(out, "  GetPrivateProfileStructW = %d err=%lu %s\n", ok, GetLastError(), memcmp(b, d, 5) ? "differs" : "equal");
    memset(b, 0, sizeof b); SetLastError(0); ok = ra("Place", "Window", b, 5, path); fprintf(out, "  GetPrivateProfileStructA = %d err=%lu %s\n", ok, GetLastError(), memcmp(b, d, 5) ? "differs" : "equal");
    SetLastError(0); ok = ra("Place", "Window", b, 4, path); fprintf(out, "  ... with 4 bytes = %d err=%lu\n", ok, GetLastError());
    wr(L"Place", L"Window", L"01ABFF00802C", wp);
    SetLastError(0); ok = ra("Place", "Window", b, 5, path); fprintf(out, "  ... with a wrong sum = %d err=%lu\n", ok, GetLastError());
    SetLastError(0); ok = wa("Place", "Window", NULL, 0, path); { P_STRA ga = (P_STRA)fn("GetPrivateProfileStringA"); a[0] = 0; ga("Place", "Window", "gone", a, sizeof a, path); fprintf(out, "  WritePrivateProfileStructA(no data) = %d, the key is '%s'\n", ok, a); }
}
/* a file whose keys stand under "[]" (Mario Forever's options): the section's name is "" */
static void noname(const char *dir)
{
    char p[MAX_PATH], t[128]; FILE *f; DWORD n; int i; UINT v; BOOL ok;
    P_STRA ga = (P_STRA)fn("GetPrivateProfileStringA"); P_SECA gx = (P_SECA)fn("GetPrivateProfileSectionA");
    P_INTA gi = (P_INTA)fn("GetPrivateProfileIntA"); P_WRA wr = (P_WRA)fn("WritePrivateProfileStringA");
    static const char *body[3] = { "[]\r\nright=Right\r\nscroll=7\r\n[Next]\r\nright=no\r\n", "right=Right\r\nscroll=7\r\n[Next]\r\nright=no\r\n", "[Next]\r\nright=no\r\n" };
    static const char *what[3] = { "keys under []", "keys before any section", "no such section" };
    for (i = 0; i < 3; i++) {
        sprintf(p, "%sINITE%d.INI", dir, i); f = fopen(p, "wb"); if (!f) return; fwrite(body[i], 1, strlen(body[i]), f); fclose(f);
        fprintf(out, "%s: %s\n", what[i], p);
        t[0] = 0; SetLastError(0); n = ga("", "right", "(absent)", t, sizeof t, p); fprintf(out, "  GetPrivateProfileStringA(\"\", right) = %lu '%s' err=%lu\n", n, t, GetLastError());
        v = gi("", "scroll", -1, p); fprintf(out, "  GetPrivateProfileIntA(\"\", scroll) = %d\n", (int)v);
        memset(t, 0, sizeof t); n = gx("", t, sizeof t, p); fprintf(out, "  GetPrivateProfileSectionA(\"\") = %lu, first '%s'\n", n, t);
        ok = wr("", "left", "Left", p); t[0] = 0; n = ga("", "left", "(absent)", t, sizeof t, p); fprintf(out, "  WritePrivateProfileStringA(\"\", left) = %d, read back '%s'\n", ok, t);
        t[0] = 0; f = fopen(p, "rb"); if (f) { n = fread(t, 1, sizeof t - 1, f); t[n] = 0; fclose(f); } for (n = 0; t[n]; n++) if (t[n] == 13 || t[n] == 10) t[n] = t[n] == 13 ? '|' : ' '; fprintf(out, "  the file now: %s\n", t);
    }
}
int main(int argc, char **argv)
{
    char dir[MAX_PATH], pu[MAX_PATH], pa[MAX_PATH], *p; FILE *f; char ab[256]; int i;
    if (argc < 2 || (out = fopen(argv[1], "w")) == NULL) return 2;
    if (argc > 2 && argv[2][0] == 's') {
        char m[MAX_PATH];
        GetModuleFileNameA(NULL, m, sizeof m); p = strrchr(m, '\\'); if (p) lstrcpyA(p + 1, "REXSHIM.DLL");
        dll = LoadLibraryA(m);
    }
    fprintf(out, "INITEST version %08lx %s\n", GetVersion(), dll ? "REXSHIM loaded" : "host KERNEL32");
    if (argc >= 7 && argv[3][0] == 'w') {
        /* INITEST out s|h w FILE SECTION KEY VALUE [SECTION KEY VALUE ...]: set keys in an existing file, read them back */
        WCHAR wf[MAX_PATH], ws[64], wk[64], wv[128], wb[128]; char t[128]; int a;
        P_WRW wr = (P_WRW)fn("WritePrivateProfileStringW"); P_STRW gs = (P_STRW)fn("GetPrivateProfileStringW");
        MultiByteToWideChar(CP_ACP, 0, argv[4], -1, wf, MAX_PATH);
        head(argv[4]);
        for (a = 5; a + 2 < argc; a += 3) {
            BOOL ok; DWORD n;
            MultiByteToWideChar(CP_ACP, 0, argv[a], -1, ws, 64); MultiByteToWideChar(CP_ACP, 0, argv[a + 1], -1, wk, 64);
            MultiByteToWideChar(CP_ACP, 0, argv[a + 2], -1, wv, 128);
            SetLastError(0); ok = wr(ws, wk, wv, wf);
            fprintf(out, "  write [%s] %s=%s -> %d err=%lu\n", argv[a], argv[a + 1], argv[a + 2], ok, GetLastError());
            wb[0] = 0; n = gs(ws, wk, L"(absent)", wb, 128, wf); narrow(wb, t, sizeof t);
            fprintf(out, "  read back = %lu '%s'\n", n, t);
        }
        head(argv[4]);
        fprintf(out, "done\n"); fclose(out);
        return 0;
    }
    lstrcpyA(dir, argv[1]); p = strrchr(dir, '\\'); if (p) p[1] = 0; else dir[0] = 0;
    wsprintfA(pu, "%sINIU.INI", dir); wsprintfA(pa, "%sINIA.INI", dir);
    f = fopen(pu, "wb"); if (f) { fwrite("\xFF\xFE", 1, 2, f); fwrite(BODY, sizeof(WCHAR), sizeof BODY / sizeof(WCHAR) - 1, f); fclose(f); }
    for (i = 0; BODY[i]; i++) ab[i] = BODY[i] < 0x80 ? (char)BODY[i] : 'x';
    ab[i] = 0;
    f = fopen(pa, "wb"); if (f) { fwrite(ab, 1, i, f); fclose(f); }
    one(pu, "UTF-16LE with byte order mark");
    names(pu);
    one(pa, "ANSI");
    names(pa);
    noname(dir);
    fprintf(out, "done\n");
    fclose(out);
    return 0;
}
