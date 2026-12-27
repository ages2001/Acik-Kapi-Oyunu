/*
 * nsptest.c - the shell's namespace: the desktop folder, My Computer, a
 *             folder of files, through IShellFolder
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     NSPTEST [OUT.TXT]           through REXLDR on Windows NT 3.x (which has no shell of that kind)
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef BYTE *PIDL; typedef const BYTE *CPIDL;
typedef struct { UINT t; union { LPWSTR w; UINT off; char c[MAX_PATH]; } u; } SR;
typedef struct { int fmt, cx; SR s; } DET;
#define V(o, n) ((*(void ***)(o))[n])
typedef HRESULT (WINAPI *F_QI)(void *, const void *, void **); typedef ULONG (WINAPI *F_RL)(void *); typedef HRESULT (WINAPI *F_PDN)(void *, HWND, void *, LPWSTR, ULONG *, PIDL *, DWORD *);
typedef HRESULT (WINAPI *F_EN)(void *, HWND, DWORD, void **); typedef HRESULT (WINAPI *F_BO)(void *, CPIDL, void *, const void *, void **); typedef HRESULT (WINAPI *F_CMP)(void *, LPARAM, CPIDL, CPIDL);
typedef HRESULT (WINAPI *F_AT)(void *, UINT, CPIDL *, DWORD *); typedef HRESULT (WINAPI *F_UI)(void *, HWND, UINT, CPIDL *, const void *, UINT *, void **); typedef HRESULT (WINAPI *F_DN)(void *, CPIDL, DWORD, SR *); typedef HRESULT (WINAPI *F_SN)(void *, HWND, CPIDL, LPCWSTR, DWORD, PIDL *);
typedef HRESULT (WINAPI *F_NX)(void *, ULONG, PIDL *, ULONG *); typedef HRESULT (WINAPI *F_SK)(void *, ULONG); typedef HRESULT (WINAPI *F_RS)(void *); typedef HRESULT (WINAPI *F_CL)(void *, void **); typedef HRESULT (WINAPI *F_DET)(void *, CPIDL, UINT, DET *);
typedef HRESULT (WINAPI *F_LOC)(void *, UINT, LPWSTR, UINT, int *, UINT *); typedef HRESULT (WINAPI *F_XT)(void *, LPCWSTR, UINT, HICON *, HICON *, UINT); typedef HRESULT (WINAPI *F_RD)(void *, void *, ULONG, ULONG *); typedef HRESULT (WINAPI *F_CF)(void *, PIDL *);
static const BYTE I_SF[16] = { 0xE6, 0x14, 2, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46 }, I_SF2[16] = { 0x8C, 0xF6, 0xF2, 0x93, 0x1B, 0x1D, 0xD3, 0x11, 0xA3, 0x0E, 0, 0xC0, 0x4F, 0x79, 0xAB, 0xD1 }, I_XI[16] = { 0xFA, 0x14, 2, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46 },
    I_STM[16] = { 0x0C, 0, 0, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46 }, I_PF2[16] = { 0xF0, 0xD9, 0xC3, 0x1A, 0x5C, 0x17, 0xD1, 0x11, 0x95, 0xBE, 0, 0x60, 0x97, 0x97, 0xEA, 0x4F };
static FILE *g_o; static int g_ok, g_bad; static HRESULT (WINAPI *p_desk)(void **); static HRESULT (WINAPI *p_loc)(HWND, int, PIDL *); static BOOL (WINAPI *p_path)(CPIDL, LPSTR); static void (WINAPI *p_free)(void *); static HRESULT (WINAPI *p_btp)(CPIDL, const void *, void **, CPIDL *);
static DWORD (WINAPI *p_sfi)(LPCSTR, DWORD, void *, UINT, UINT);
static void chk(const char *t, int ok, const char *more) { if (ok) g_ok++; else g_bad++; fprintf(g_o, "%-6s %s%s%s\n", ok ? "ok" : "FAILED", t, more[0] ? ": " : "", more); fflush(g_o); }
static char *name(void *sf, CPIDL p, DWORD fl)                          /* a display name in the ANSI character set */
{
    static char b[8][MAX_PATH]; static int k; char *o = b[k = (k + 1) & 7]; SR s; HRESULT hr;
    memset(&s, 0, sizeof s); hr = ((F_DN)V(sf, 11))(sf, p, fl, &s);
    if (hr) sprintf(o, "error %08lX", hr); else if (s.t == 0) { WideCharToMultiByte(CP_ACP, 0, s.u.w, -1, o, MAX_PATH, NULL, NULL); p_free(s.u.w); } else if (s.t == 2) lstrcpyA(o, s.u.c); else lstrcpyA(o, (const char *)p + s.u.off);
    return o;
}
static void rel(void *o) { if (o) ((F_RL)V(o, 2))(o); }
static void mkfile(const char *d, const char *n, int size) { char p[MAX_PATH], b[2000]; HANDLE h; DWORD w; sprintf(p, "%s\\%s", d, n); memset(b, 'x', sizeof b); h = CreateFileA(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); if (h != INVALID_HANDLE_VALUE) { WriteFile(h, b, size, &w, NULL); CloseHandle(h); } }
static HRESULT parse(void *sf, const char *n, PIDL *p, DWORD *at) { WCHAR w[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, n, -1, w, MAX_PATH); return ((F_PDN)V(sf, 3))(sf, NULL, NULL, w, NULL, p, at); }
static int list(void *sf, DWORD fl, PIDL *o, int max, char *t)
{
    void *e = NULL; int n = 0; HRESULT hr = ((F_EN)V(sf, 4))(sf, NULL, fl, &e); ULONG g; t[0] = 0;
    if (hr || !e) { sprintf(t, "EnumObjects %08lX", hr); return -1; }
    while (n < max && ((F_NX)V(e, 3))(e, 1, &o[n], &g) == S_OK && g == 1) { if (strlen(t) < 400) { strcat(t, n ? "|" : ""); strcat(t, name(sf, o[n], 1)); } n++; }
    rel(e); return n;
}
static int byname(void *sf, PIDL *p, int n, const char *s) { int i; for (i = 0; i < n; i++) if (!lstrcmpiA(name(sf, p[i], 0x8001), s)) return i; return -1; }

int main(int argc, char **argv)
{
    HMODULE sh = LoadLibraryA("SHELL32.DLL"), ol = LoadLibraryA("OLE32.DLL"); void *desk = NULL, *dir = NULL, *comp = NULL, *x = NULL; PIDL p = NULL, q = NULL, l[64]; HRESULT hr; char t[600], d[MAX_PATH], b[MAX_PATH]; int n, i, a, z, h2; DWORD at; CPIDL c1[2]; LPSTR f; ULONG g;
    typedef HRESULT (WINAPI *F_CI)(void *); F_CI ci = (F_CI)GetProcAddress(ol, "CoInitialize"); BYTE fi[400];
    g_o = fopen(argc > 1 ? argv[1] : "NSPTEST.TXT", "w"); if (!g_o) return 2;
    if (ci) ci(NULL);
    p_desk = (void *)GetProcAddress(sh, "SHGetDesktopFolder"); p_loc = (void *)GetProcAddress(sh, "SHGetSpecialFolderLocation"); p_path = (void *)GetProcAddress(sh, "SHGetPathFromIDListA"); p_free = (void *)GetProcAddress(ol, "CoTaskMemFree"); p_btp = (void *)GetProcAddress(sh, "SHBindToParent"); p_sfi = (void *)GetProcAddress(sh, "SHGetFileInfoA");
    if (!p_desk || !p_loc || !p_path || !p_free) { fprintf(g_o, "functions missing: %p %p %p %p\n", p_desk, p_loc, p_path, p_free); return 2; }
    hr = p_desk(&desk); sprintf(t, "%08lX", hr); chk("SHGetDesktopFolder", hr == S_OK && desk, t); if (!desk) return 1;
    chk("the desktop's name", strcmp(name(desk, NULL, 0), "") != 0, name(desk, NULL, 0));
    hr = p_loc(NULL, 0x11, &p); chk("My Computer's list", hr == S_OK && p && *(WORD *)p, "");
    if (p) { at = 0xF0000000UL; c1[0] = p; hr = ((F_AT)V(desk, 9))(desk, 1, c1, &at); sprintf(t, "%s, attributes %08lX", name(desk, p, 0), at); chk("My Computer in the desktop", hr == S_OK && (at & 0xB0000000UL) == 0xB0000000UL && !(at & 0x40000000UL), t); chk("its name for parsing", !lstrcmpiA(name(desk, p, 0x8000), "::{20D04FE0-3AEA-1069-A2D8-08002B30309D}"), name(desk, p, 0x8000)); hr = ((F_BO)V(desk, 5))(desk, p, NULL, I_SF, &comp); }
    chk("My Computer as a folder", hr == S_OK && comp, "");
    n = list(desk, 0x60, l, 64, t); a = byname(desk, l, n, "::{20D04FE0-3AEA-1069-A2D8-08002B30309D}"); chk("My Computer among the desktop's objects", n > 0 && a >= 0 && p && (((F_CMP)V(desk, 7))(desk, 0, l[a], p) & 0xFFFF) == 0, t);
    if (comp) { n = list(comp, 0x20, l, 64, t); a = byname(comp, l, n, "C:\\"); chk("drive C: in My Computer", n > 0 && a >= 0, t); if (a >= 0) { char *k = name(comp, l[a], 0); chk("the name of drive C:", strstr(k, "(C:)") != NULL, k); hr = ((F_BO)V(comp, 5))(comp, l[a], NULL, I_SF, &x); n = hr ? -1 : list(x, 0x20, l, 64, t); chk("folders on drive C:", n > 0, t); rel(x); } n = list(comp, 0x40, l, 64, t); chk("no files in My Computer", n == 0, t); }
    /* a folder of our own */
    GetTempPathA(MAX_PATH, d); strcat(d, "NSPT"); CreateDirectoryA(d, NULL); sprintf(b, "%s\\ZSUB", d); CreateDirectoryA(b, NULL); sprintf(b, "%s\\ZSUB\\DEEP", d); CreateDirectoryA(b, NULL); mkfile(d, "B.TXT", 10); mkfile(d, "A.DAT", 2000); mkfile(d, "HID.TXT", 5); sprintf(b, "%s\\HID.TXT", d); SetFileAttributesA(b, FILE_ATTRIBUTE_HIDDEN); GetFullPathNameA(d, MAX_PATH, b, &f); lstrcpyA(d, b);
    p = NULL; at = 0xE0000000UL; hr = parse(desk, d, &p, &at); sprintf(t, "%08lX, attributes %08lX", hr, at); chk("a path parsed", hr == S_OK && p && (at & 0xE0000000UL) == 0xE0000000UL, t); if (!p) return 1;
    b[0] = 0; chk("its path", p_path(p, b) && !lstrcmpiA(b, d), b);
    { typedef BOOL (WINAPI *F_IP)(CPIDL, CPIDL, BOOL); F_IP ip = (F_IP)GetProcAddress(sh, "ILIsParent"); if (!ip) ip = (F_IP)GetProcAddress(sh, (LPCSTR)23); p_loc(NULL, 0x11, &q); chk("My Computer is above it", ip && ip(q, p, FALSE) && !ip(q, p, TRUE) && !ip(p, q, FALSE), ""); }
    hr = parse(desk, "C:\\no\\such\\file.txt", &q, NULL); sprintf(t, "%08lX", hr); chk("a path that is not there", hr < 0, t);
    hr = ((F_BO)V(desk, 5))(desk, p, NULL, I_SF, &dir); sprintf(t, "%08lX", hr); chk("bound to the folder", hr == S_OK && dir, t); if (!dir) return 1;
    { void *pf = NULL; PIDL c = NULL; hr = ((F_QI)V(dir, 0))(dir, I_PF2, &pf); if (!hr) hr = ((F_CF)V(pf, 5))(pf, &c); b[0] = 0; chk("IPersistFolder2", !hr && c && p_path(c, b) && !lstrcmpiA(b, d), b); rel(pf); }
    n = list(dir, 0x60, l, 64, t); chk("three visible objects", n == 3, t); n = list(dir, 0xE0, l, 64, t); chk("four with the hidden one", n == 4, t); { char u[600]; h2 = list(dir, 0x20, l + 32, 8, u); chk("one of them a folder", h2 == 1 && !lstrcmpiA(name(dir, l[32], 1), "ZSUB"), u); }
    a = byname(dir, l, n, "A.DAT"); i = byname(dir, l, n, "B.TXT"); z = byname(dir, l, n, "ZSUB"); if (a < 0 || i < 0 || z < 0) { chk("names for parsing in the folder", 0, name(dir, l[0], 0x8001)); return 1; }
#define CMP(x, y, c) ((short)(((F_CMP)V(dir, 7))(dir, c, l[x], l[y]) & 0xFFFF))
    sprintf(t, "a:b %d b:a %d z:a %d a:a %d size b:a %d", CMP(a, i, 0), CMP(i, a, 0), CMP(z, a, 0), CMP(a, a, 0), CMP(i, a, 1)); chk("the order", CMP(a, i, 0) < 0 && CMP(i, a, 0) > 0 && CMP(z, a, 0) < 0 && !CMP(a, a, 0) && CMP(i, a, 1) < 0, t);
    sprintf(b, "%s\\A.DAT", d); chk("the full name", !lstrcmpiA(name(dir, l[a], 0x8000), b), name(dir, l[a], 0x8000)); at = 0xFFFFFFFFUL & ~0x01000000UL; c1[0] = l[a]; hr = ((F_AT)V(dir, 9))(dir, 1, c1, &at); sprintf(t, "%08lX", at); chk("a file's attributes", !hr && (at & 0x60000000UL) == 0x40000000UL && (at & 0x37) == 0x37, t);
    at = 0xF0000000UL; c1[0] = l[z]; hr = ((F_AT)V(dir, 9))(dir, 1, c1, &at); sprintf(t, "%08lX", at); chk("a folder's attributes", !hr && (at & 0xF0000000UL) == 0xF0000000UL, t); at = 0x60000000UL; c1[0] = l[a]; c1[1] = l[z]; hr = ((F_AT)V(dir, 9))(dir, 2, c1, &at); sprintf(t, "%08lX", at); chk("what both have", !hr && (at & 0x60000000UL) == 0x40000000UL, t);
    { void *s2 = NULL; DET e; char v[4][120]; int k; hr = ((F_QI)V(dir, 0))(dir, I_SF2, &s2); chk("IShellFolder2", !hr && s2, ""); if (s2) { for (k = 0; k < 4; k++) { v[k][0] = 0; memset(&e, 0, sizeof e); hr = ((F_DET)V(s2, 18))(s2, NULL, k, &e); if (!hr) { if (e.s.t == 0) { WideCharToMultiByte(CP_ACP, 0, e.s.u.w, -1, v[k], 120, NULL, NULL); p_free(e.s.u.w); } else lstrcpyA(v[k], e.s.u.c); } } sprintf(t, "%s, %s, %s, %s", v[0], v[1], v[2], v[3]); chk("the columns", v[0][0] && v[3][0], t);
        for (k = 0; k < 4; k++) { v[k][0] = 0; memset(&e, 0, sizeof e); hr = ((F_DET)V(s2, 18))(s2, l[a], k, &e); if (!hr) { if (e.s.t == 0) { WideCharToMultiByte(CP_ACP, 0, e.s.u.w, -1, v[k], 120, NULL, NULL); p_free(e.s.u.w); } else lstrcpyA(v[k], e.s.u.c); } } sprintf(t, "%s, %s, %s, %s", v[0], v[1], v[2], v[3]); chk("a file's columns", !lstrcmpiA(v[0], "A.DAT") && v[1][0] && v[2][0] && v[3][0], t); hr = ((F_DET)V(s2, 18))(s2, NULL, 400, &e); chk("no column 400", hr < 0, ""); rel(s2); } }
    { void *xi = NULL; WCHAR w[MAX_PATH]; int ix = 0; UINT fl = 0; HICON lg = NULL, sm = NULL; for (i = 0; i < 2; i++) { c1[0] = l[i ? z : a]; hr = ((F_UI)V(dir, 10))(dir, NULL, 1, c1, I_XI, NULL, &xi); if (!hr) { hr = ((F_LOC)V(xi, 3))(xi, 1, w, MAX_PATH, &ix, &fl); sprintf(t, "%08lX index %d flags %X", hr, ix, fl); chk(i ? "a folder's icon: place" : "a file's icon: place", hr == S_OK, t); lg = sm = NULL; hr = ((F_XT)V(xi, 4))(xi, w, ix, &lg, &sm, 16 << 16 | 32); if (hr == S_FALSE) { typedef HICON (WINAPI *F_EI)(HINSTANCE, LPCWSTR, UINT); F_EI ei = (F_EI)GetProcAddress(sh, "ExtractIconW"); lg = sm = ei ? ei(NULL, w, ix) : NULL; } chk(i ? "a folder's icon" : "a file's icon", lg && sm, ""); rel(xi); xi = NULL; } else chk("IExtractIcon", 0, ""); } }
    { void *st = NULL; char r[32]; memset(r, 0, sizeof r); hr = ((F_BO)V(dir, 5))(dir, l[byname(dir, l, n, "B.TXT")], NULL, I_STM, &st); if (hr) hr = ((F_BO)V(dir, 6))(dir, l[byname(dir, l, n, "B.TXT")], NULL, I_STM, &st); g = 0; if (!hr) ((F_RD)V(st, 3))(st, r, 20, &g); sprintf(t, "%08lX, %lu bytes", hr, g); chk("a file as a stream", !hr && g == 10 && r[9] == 'x', t); rel(st); }
    { PIDL s = NULL; void *sub = NULL; hr = ((F_BO)V(dir, 5))(dir, l[a], NULL, I_SF, &sub); chk("a file is no folder", hr < 0 && !sub, ""); hr = parse(dir, "ZSUB\\DEEP", &s, NULL); chk("a path below the folder", !hr && s && *(WORD *)s && *(WORD *)(s + *(WORD *)s), ""); if (s) { hr = ((F_BO)V(dir, 5))(dir, s, NULL, I_SF, &sub); chk("bound two levels down", !hr && sub, ""); rel(sub); } }
    { void *par = NULL; CPIDL last = NULL; PIDL full = NULL; sprintf(b, "%s\\B.TXT", d); parse(desk, b, &full, NULL); hr = p_btp ? p_btp(full, I_SF, &par, &last) : E_NOTIMPL; chk("SHBindToParent", !hr && par && !lstrcmpiA(name(par, last, 1), "B.TXT"), par ? name(par, last, 1) : ""); rel(par); }
    { PIDL r = NULL; hr = ((F_SN)V(dir, 12))(dir, NULL, l[byname(dir, l, n, "B.TXT")], L"NEW.TXT", 1, &r); sprintf(b, "%s\\NEW.TXT", d); chk("renamed", !hr && GetFileAttributesA(b) != 0xFFFFFFFFUL && r && !lstrcmpiA(name(dir, r, 1), "NEW.TXT"), ""); }
    { void *e = NULL, *c = NULL; PIDL r[2]; ULONG k = 9; int o1, o2, o3; hr = ((F_EN)V(dir, 4))(dir, NULL, 0xE0, &e); o1 = ((F_SK)V(e, 4))(e, 2) == S_OK && ((F_CL)V(e, 6))(e, &c) == S_OK && c; o2 = o1 && ((F_NX)V(c, 3))(c, 1, r, &k) == S_OK && k == 1; o3 = o2 && ((F_NX)V(e, 3))(e, 1, r + 1, NULL) == S_OK && !lstrcmpiA(name(dir, r[0], 1), name(dir, r[1], 1)) && ((F_RS)V(e, 5))(e) == S_OK && ((F_SK)V(e, 4))(e, 9) == S_FALSE; sprintf(t, "%d %d %d", o1, o2, o3); chk("the list skips, is cloned, begins again", o1 && o2 && o3, t); rel(c); rel(e); }
    if (p_sfi) { p_loc(NULL, 0x11, &q); memset(fi, 0, sizeof fi); at = p_sfi((LPCSTR)q, 0, fi, 352, 0x8 | 0x200 | 0x4000 | 1); chk("SHGetFileInfo of My Computer", at && fi[12], (char *)fi + 12); }
    { static const char *const u[] = { "A.DAT", "B.TXT", "NEW.TXT", "HID.TXT" }; for (i = 0; i < 4; i++) { sprintf(b, "%s\\%s", d, u[i]); SetFileAttributesA(b, 0); DeleteFileA(b); } sprintf(b, "%s\\ZSUB\\DEEP", d); RemoveDirectoryA(b); sprintf(b, "%s\\ZSUB", d); RemoveDirectoryA(b); RemoveDirectoryA(d); }
    rel(dir); rel(comp); rel(desk);
    fprintf(g_o, "%d ok, %d failed\n", g_ok, g_bad); fclose(g_o);
    return g_bad != 0;
}
