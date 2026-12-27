/*
 * nftest.c - RetroExtender guest probe: the names of files as they were written (batches 90, 164, 220)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     NFTEST.EXE OUT [REXSHIM.DLL [PARTS]]      PARTS: 1 lists, 2 native lists, 4 native questions, 8 renaming, 16 OpenFile
 *
 * A folder with long names, small letters and capitals, listed with
 * FindFirstFile and natively (each folder class, small buffers, masks), files
 * asked about natively, OpenFile and _lcreat.
 */
#include "rxt.h"
#include <stddef.h>
#include <stdlib.h>

typedef struct { LONG st; ULONG_PTR info; } IOSB;
typedef struct { USHORT n, max; WCHAR *s; } US;
typedef HANDLE (WINAPI *PCF)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef BOOL (WINAPI *PCD)(LPCWSTR, LPSECURITY_ATTRIBUTES);
typedef HANDLE (WINAPI *PFF)(LPCWSTR, WIN32_FIND_DATAW *);
typedef BOOL (WINAPI *PFN)(HANDLE, WIN32_FIND_DATAW *);
typedef BOOL (WINAPI *PH)(HANDLE);
typedef BOOL (WINAPI *PS)(LPCWSTR);
typedef BOOL (WINAPI *PMV)(LPCWSTR, LPCWSTR);
typedef LONG (WINAPI *PQD)(HANDLE, HANDLE, PVOID, PVOID, IOSB *, PVOID, ULONG, int, BOOLEAN, US *, BOOLEAN);
typedef LONG (WINAPI *PQI)(HANDLE, IOSB *, PVOID, ULONG, int);
typedef BOOL (WINAPI *PGI)(HANDLE, BY_HANDLE_FILE_INFORMATION *);
typedef DWORD (WINAPI *PLP)(LPCWSTR, LPWSTR, DWORD);
typedef HFILE (WINAPI *POF)(LPCSTR, LPOFSTRUCT, UINT);
typedef HFILE (WINAPI *PLC)(LPCSTR, int);

static PCF cf; static PCD cd; static PFF ff; static PFN fn; static PH fc, ch; static PS del, rd; static PMV mv; static PQD qd; static PQI qi; static PGI gi; static PLP glp;
static WCHAR g_dir[MAX_PATH]; static const char *const NAMES[] = { "readme.txt", "src", "MixEd.Txt", "UPPER.TXT", "A long name.html", "json", ".gitignore", "a.b.c", NULL };

static WCHAR *in(const char *n)
{
    static WCHAR b[4][MAX_PATH]; static int k; WCHAR *w = b[k++ & 3]; int i = lstrlenW(g_dir);
    lstrcpyW(w, g_dir); if (*n) { w[i++] = '\\'; while ((w[i++] = (WCHAR)(BYTE)*n++) != 0) ; }
    return w;
}
static char *an(const WCHAR *w) { static char b[4][MAX_PATH]; static int k; char *a = b[k++ & 3]; int i; for (i = 0; (a[i] = (char)w[i]) != 0; i++) ; return a; }
static void make(const char *n) { HANDLE h = cf(in(n), GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL); DWORD w; OK3(h != INVALID_HANDLE_VALUE, "%s: not made, %lu", n, GetLastError()); if (h != INVALID_HANDLE_VALUE) { WriteFile(h, "12345", 5, &w, NULL); ch(h); } }
static int has(const char *mask, const char *name)
{
    WIN32_FIND_DATAW fd; HANDLE h = ff(in(mask), &fd); int r = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    do if (!strcmp(an(fd.cFileName), name)) r++; while (fn(h, &fd));
    fc(h);
    return r;
}
static HANDLE folder(void) { return cf(g_dir, GENERIC_READ, 7, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL); }
static const int HEAD[][2] = { { 1, 64 }, { 2, 68 }, { 3, 94 }, { 12, 12 }, { 37, 104 }, { 38, 80 }, { 60, 88 }, { 63, 114 } };

static void native_list(void)
{
    int c, k, pass; IOSB io; LONG st; union { LARGE_INTEGER x; BYTE b[4096]; } u; char nm[MAX_PATH]; US m; WCHAR mask[16]; HANDLE h, f; BY_HANDLE_FILE_INFORMATION fi; DWORD id;
    for (c = 0; c < (int)(sizeof HEAD / sizeof HEAD[0]); c++) for (pass = 0; pass < 3; pass++) {
        int hd = HEAD[c][1], cls = HEAD[c][0], total = 0, seen[8], calls = 0; ULONG size = pass == 0 ? sizeof u : pass == 1 ? 700 : (ULONG)hd + 2;
        for (k = 0; k < 8; k++) seen[k] = 0;
        h = folder(); if (!OK2(h != INVALID_HANDLE_VALUE, "folder not opened: %lu", GetLastError())) return;
        for (;;) {
            BYTE *p = u.b; memset(&u, 0xCC, sizeof u);
            st = qd(h, NULL, NULL, NULL, &io, &u, size, cls, FALSE, NULL, (BOOLEAN)(calls == 0));
            if (++calls > 40) break;
            if (st == (LONG)0x80000005UL) { if (pass != 2) OK3(0, "class %d pass %d: overflow", cls, pass); total++; continue; }
            if (st < 0) break;
            for (;;) {
                DWORD nl = *(DWORD *)(p + (hd == 12 ? 8 : 60)); int i;
                for (i = 0; i < (int)(nl / 2) && i < MAX_PATH - 1; i++) nm[i] = (char)*(WCHAR *)(p + hd + 2 * i);
                nm[i] = 0; total++;
                for (k = 0; NAMES[k]; k++) if (!strcmp(nm, NAMES[k])) seen[k]++;
                if (hd != 12 && !strcmp(nm, "readme.txt")) { OK3(*(DWORD *)(p + 40) == 5, "class %d: size %lu", cls, *(DWORD *)(p + 40)); }
                if ((hd == 104 || hd == 80 || hd == 88 || hd == 114) && !strcmp(nm, "readme.txt")) {
                    id = *(DWORD *)(p + (hd == 104 ? 96 : 72));
                    f = cf(in("readme.txt"), 0, 7, NULL, OPEN_EXISTING, 0, NULL); memset(&fi, 0, sizeof fi); gi(f, &fi); ch(f);
                    OK4(id == fi.nFileIndexLow, "class %d: number %lx, the file says %lx", cls, id, fi.nFileIndexLow);
                }
                if (hd == 94 && !strcmp(nm, "A long name.html")) OK3(p[68] >= 8 && p[68] <= 24, "class %d: short name of %d bytes", cls, p[68]);
                if (!*(DWORD *)p) break;
                p += *(DWORD *)p;
            }
        }
        OK4(st == (LONG)0x80000006UL, "class %d pass %d ends with %lx", cls, pass, st);
        OK4(total == 10, "class %d pass %d: %d names", cls, pass, total);
        if (pass != 2) for (k = 0; NAMES[k]; k++) OK4(seen[k] == 1, "class %d: %s %d times", cls, NAMES[k], seen[k]);
        ch(h);
    }
    /* a mask, one entry at a time, from the start again */
    lstrcpyW(mask, L"*.txt"); m.s = mask; m.n = m.max = 10;
    h = folder();
    for (pass = 0; pass < 2; pass++) {
        for (k = 0; k < 20; k++) {
            st = qd(h, NULL, NULL, NULL, &io, &u, sizeof u, 3, TRUE, &m, (BOOLEAN)(k == 0));
            if (st < 0) break;
            OK2(*(DWORD *)u.b == 0, "single entry: next %lu", *(DWORD *)u.b);
        }
        OK3(k == 3 && st == (LONG)0x80000006UL, "*.txt: %d names, %lx", k, st);
    }
    ch(h);
    lstrcpyW(mask, L"*.nix"); h = folder();
    st = qd(h, NULL, NULL, NULL, &io, &u, sizeof u, 1, FALSE, &m, FALSE);
    OK2(st == (LONG)0xC000000FUL, "no such name: %lx", st);
    st = qd(h, NULL, NULL, NULL, &io, &u, 32, 1, FALSE, NULL, FALSE);
    OK2(st == (LONG)0xC0000004UL, "short buffer: %lx", st);
    st = qd(h, NULL, NULL, NULL, &io, &u, sizeof u, 4711, FALSE, NULL, FALSE);
    OK2(st == (LONG)0xC0000003UL || st == (LONG)0xC000000DUL, "class 4711: %lx", st);
    ch(h);
}
static void native_file(void)
{
    union { LARGE_INTEGER x[32]; BYTE b[256]; DWORD d[64]; } u; IOSB io; LONG st; HANDLE h = cf(in("A long name.html"), GENERIC_READ, 7, NULL, OPEN_EXISTING, 0, NULL); BY_HANDLE_FILE_INFORMATION fi; char nm[128]; int i;
    if (!OK2(h != INVALID_HANDLE_VALUE, "not opened: %lu", GetLastError())) return;
    memset(&fi, 0, sizeof fi); gi(h, &fi);
    st = qi(h, &io, &u, sizeof u, 9);
    for (i = 0; i < (int)(u.d[0] / 2) && i < 127; i++) nm[i] = (char)*(WCHAR *)(u.b + 4 + 2 * i); nm[i] = 0;
    OK3(st == 0 && i > 16 && nm[0] == '\\' && !strcmp(nm + i - 16, "A long name.html"), "name: %lx %s", st, nm);
    st = qi(h, &io, &u, 16, 9);
    OK3(st == (LONG)0x80000005UL && u.d[0] == (DWORD)i * 2, "name, short buffer: %lx %lu", st, u.d[0]);
    st = qi(h, &io, &u, sizeof u, 21);
    for (i = 0; st == 0 && i < (int)(u.d[0] / 2) && i < 127; i++) nm[i] = (char)*(WCHAR *)(u.b + 4 + 2 * i); nm[i] = 0;
    OK3(st == 0 && strchr(nm, '~') && i <= 12, "8.3 name: %lx %s", st, nm);
    st = qi(h, &io, &u, sizeof u, 28); OK3(st == 0 && u.d[0] == 5, "compression: %lx %lu", st, u.d[0]);
    st = qi(h, &io, &u, sizeof u, 34); OK4(st == 0 && u.d[10] == 5 && u.d[12] == fi.dwFileAttributes, "network open: %lx %lu %lx", st, u.d[10], u.d[12]);
    OK2(!memcmp(u.b + 16, &fi.ftLastWriteTime, 8), "network open: time %d", 0);
    st = qi(h, &io, &u, sizeof u, 35); OK4(st == 0 && u.d[0] == fi.dwFileAttributes && u.d[1] == 0, "attributes, tag: %lx %lx %lx", st, u.d[0], u.d[1]);
    st = qi(h, &io, &u, sizeof u, 54); OK4(st == 0 && u.d[0] == 1 && u.d[1] == 1, "links: %lx %lu %lu", st, u.d[0], u.d[1]);
    st = qi(h, &io, &u, sizeof u, 59); OK4(st == 0 && u.d[0] == fi.dwVolumeSerialNumber && u.d[2] == fi.nFileIndexLow, "numbers: %lx %lx %lx", st, u.d[0], u.d[2]);
    st = qi(h, &io, &u, sizeof u, 68); OK4(st == 0 && u.d[0] == fi.nFileIndexLow && u.d[12] == 5, "stat: %lx %lx %lu", st, u.d[0], u.d[12]);
    if (!st) OK4(u.d[14] == fi.dwFileAttributes && u.d[16] == 1 && (u.d[17] & 1), "stat: %lx, %lu links, access %lx", u.d[14], u.d[16], u.d[17]);
    st = qi(h, &io, &u, 1, 35); OK2(st == (LONG)0xC0000004UL, "attributes, short buffer: %lx", st);
    st = qi(h, &io, &u, sizeof u, 4711); OK2(st == (LONG)0xC0000003UL || st == (LONG)0xC000000DUL, "class 4711: %lx", st);
    ch(h);
}
int main(int argc, char **argv)
{
    WCHAR t[MAX_PATH], l[MAX_PATH]; WIN32_FIND_DATAW fd; HANDLE h; int k, n; POF of; PLC lc; OFSTRUCT o; char a[MAX_PATH]; HFILE x; DWORD d, t0; int parts = argc > 3 ? atoi(argv[3]) : 31;
    static const struct { const char *mask; int n; } MASKS[] = { { "*.*", 10 }, { "*", 10 }, { "*.", 5 }, { "*.t?t", 3 }, { "*.tx", 0 }, { "?rc", 1 }, { "SRC", 1 }, { "readme.*", 1 }, { "*.b.c", 1 }, { "*.HTM*", 1 }, { "json?", 1 }, { "????", 4 } };
    if (t_begin(argc, argv)) return 1;
    cf = (PCF)t_fn("CreateFileW"); cd = (PCD)t_fn("CreateDirectoryW"); ff = (PFF)t_fn("FindFirstFileW"); fn = (PFN)t_fn("FindNextFileW"); fc = (PH)t_fn("FindClose"); ch = (PH)t_fn("CloseHandle");
    del = (PS)t_fn("DeleteFileW"); rd = (PS)t_fn("RemoveDirectoryW"); mv = (PMV)t_fn("MoveFileW"); qd = (PQD)t_fn("NtQueryDirectoryFile"); qi = (PQI)t_fn("NtQueryInformationFile");
    gi = (PGI)t_fn("GetFileInformationByHandle"); glp = (PLP)t_fn("GetLongPathNameW"); of = (POF)t_fn("OpenFile"); lc = (PLC)t_fn("_lcreat");
    if (t_missing) return t_end("NFTEST");
    GetTempPathW(MAX_PATH, t); n = lstrlenW(t); lstrcpyW(g_dir, t); lstrcpyW(g_dir + n, L"nf dir");
    for (k = 0; NAMES[k]; k++) { del(in(NAMES[k])); rd(in(NAMES[k])); }
    rd(g_dir);
    if (!OK2(cd(g_dir, NULL), "folder: %lu", GetLastError())) return t_end("NFTEST");
    for (k = 0; NAMES[k]; k++) if (!strcmp(NAMES[k], "src") || !strcmp(NAMES[k], "json")) OK3(cd(in(NAMES[k]), NULL), "%s: %lu", NAMES[k], GetLastError()); else make(NAMES[k]);
    t0 = GetTickCount(); t_say("listed");
    if (parts & 1) for (k = 0; NAMES[k]; k++) {
        OK3(has("*", NAMES[k]) == 1, "%s: %d times", NAMES[k], has("*", NAMES[k]));
        h = ff(in(NAMES[k]), &fd);
        if (OK3(h != INVALID_HANDLE_VALUE, "%s: not found, %lu", NAMES[k], GetLastError())) { OK3(!strcmp(an(fd.cFileName), NAMES[k]), "asked for %s, got %s", NAMES[k], an(fd.cFileName)); fc(h); }
        d = glp(in(NAMES[k]), l, MAX_PATH); OK3(d && !strcmp(an(l + lstrlenW(l) - strlen(NAMES[k])), NAMES[k]), "long path of %s: %s", NAMES[k], an(l));
    }
    h = ff(in("README.TXT"), &fd); if (OK1(h != INVALID_HANDLE_VALUE, "README.TXT not found")) { OK2(!strcmp(an(fd.cFileName), "readme.txt"), "README.TXT is %s", an(fd.cFileName)); OK2(!fd.cAlternateFileName[0], "with the 8.3 name %s", an(fd.cAlternateFileName)); fc(h); }
    h = ff(in("A long name.html"), &fd); if (h != INVALID_HANDLE_VALUE) { OK1(fd.cAlternateFileName[0], "no 8.3 name"); fc(h); }
    if (parts & 1) for (k = 0; k < (int)(sizeof MASKS / sizeof MASKS[0]); k++) {
        n = 0; h = ff(in(MASKS[k].mask), &fd);
        if (h != INVALID_HANDLE_VALUE) { do n++; while (fn(h, &fd)); fc(h); }
        OK4(n == MASKS[k].n, "%s: %d names, not %d", MASKS[k].mask, n, MASKS[k].n);
    }
    t_say("native %lu", GetTickCount() - t0); if (parts & 2) native_list(); if (parts & 4) native_file();
    t_say("renamed %lu", GetTickCount() - t0);
    if (parts & 8) {
    OK2(mv(in("readme.txt"), in("Readme.TXT")), "other letters: %lu", GetLastError()); OK1(has("*", "Readme.TXT") == 1 && !has("*", "readme.txt"), "readme.txt has not become Readme.TXT");
    OK2(mv(in("Readme.TXT"), in("NEW.TXT")), "NEW.TXT: %lu", GetLastError()); OK1(has("*", "NEW.TXT") == 1, "NEW.TXT not there");
    OK2(mv(in("NEW.TXT"), in("readme.txt")), "back: %lu", GetLastError()); OK1(has("*", "readme.txt") == 1, "readme.txt not there");
    OK2(del(in("readme.txt")), "deleted: %lu", GetLastError()); make("README.TXT"); OK1(has("*", "README.TXT") == 1, "a new README.TXT does not have its letters");
    OK2(mv(in("README.TXT"), in("readme.txt")), "small letters: %lu", GetLastError()); OK1(has("*", "readme.txt") == 1, "README.TXT has not become readme.txt");
    }
    t_say("OpenFile %lu", GetTickCount() - t0);
    if (parts & 16) {
    lstrcpyA(a, an(in("made by lcreat.txt"))); x = lc(a, 0); OK2(x != HFILE_ERROR, "_lcreat: %lu", GetLastError()); if (x != HFILE_ERROR) ch((HANDLE)x);
    OK1(has("*", "made by lcreat.txt") == 1, "not in the list");
    memset(&o, 0, sizeof o); x = of(a, &o, OF_READ); OK2(x != HFILE_ERROR, "OpenFile: %lu", GetLastError()); if (x != HFILE_ERROR) ch((HANDLE)x);
    OK2(!lstrcmpiA(o.szPathName, a), "the path in it: %s", o.szPathName);
    x = of("nonsense", &o, OF_REOPEN | OF_READ); OK3(x != HFILE_ERROR, "opened again: %lu %s", GetLastError(), o.szPathName); if (x != HFILE_ERROR) ch((HANDLE)x);
    OK1(of(a, &o, OF_EXIST) != HFILE_ERROR, "OF_EXIST"); OK1(of(a, &o, OF_DELETE) != HFILE_ERROR, "OF_DELETE"); OK1(!has("*", "made by lcreat.txt"), "still in the list");
    lstrcpyA(a, an(in("json"))); x = of(a, &o, OF_CREATE); OK1(x == HFILE_ERROR, "a file in the place of a folder"); OK1(has("*", "json") == 1, "json lost its letters");
    }
    for (k = 0; NAMES[k]; k++) if (!del(in(NAMES[k]))) OK3(rd(in(NAMES[k])), "%s not removed: %lu", NAMES[k], GetLastError());
    OK2(rd(g_dir), "folder not removed: %lu", GetLastError()); t_say("done %lu", GetTickCount() - t0);
    return t_end("NFTEST");
}
