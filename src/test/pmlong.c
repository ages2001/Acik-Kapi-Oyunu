/*
 * pmlong.c - guest probe: Program Manager items with long names
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   PMLONG LOG
 *
 * Through REX on Windows NT 3.x: a shortcut file in the Programs folder becomes
 * an item of a Program Manager group.  Names of 10 to 60 characters are made,
 * made once more (no second item) and their files deleted: the items go, and
 * the group with the folder.  The items are counted by asking Program Manager.
 */
#define COBJMACROS
#include <windows.h>
#include <ole2.h>
#include <dde.h>
#include <stdio.h>
static FILE *g_show; static void show(const char *s, const char *e) { if (g_show) { fprintf(g_show, "answer of %d bytes:\n%.1500s\n", (int)(e - s), s); } }
#define PMDDE_SHOW(s, e) show(s, e)
#define PMDDE_CLASS "RexPmLong"           /* (REXSHIM has registered the other name for this program) */
#include "../common/rexpmdde.h"
static const GUID cl = { 0x00021401, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, li = { 0x000214F9, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, pi = { 0x0000010B, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
typedef HRESULT (WINAPI *QI)(void *, const GUID *, void **); typedef ULONG (WINAPI *REL)(void *); typedef HRESULT (WINAPI *SETP)(void *, LPCWSTR); typedef HRESULT (WINAPI *SAVE)(void *, LPCWSTR, BOOL);
#define VT(o, n) ((*(void ***)(o))[n])
static HRESULT make(const WCHAR *f)
{
    void *l = NULL, *p = NULL; HRESULT h = CoCreateInstance(&cl, NULL, 1, &li, &l); WCHAR w[MAX_PATH];
    if (h) return h;
    MultiByteToWideChar(CP_ACP, 0, "C:\\", -1, w, MAX_PATH); { char s[MAX_PATH]; GetWindowsDirectoryA(s, MAX_PATH - 20); lstrcatA(s, "\\NOTEPAD.EXE"); MultiByteToWideChar(CP_ACP, 0, s, -1, w, MAX_PATH); }
    ((SETP)VT(l, 20))(l, w);
    h = ((QI)VT(l, 0))(l, &pi, &p); if (!h) { h = ((SAVE)VT(p, 6))(p, f, TRUE); ((REL)VT(p, 2))(p); }
    ((REL)VT(l, 2))(l); return h;
}
static int g_other;
static int count(void) {   /* as Program Manager says; the registry must know as many or, after deletions, more */
    PMDDE d; int n = -9, r;
    if (pmdde_open(&d)) { r = pmreg_items(&d, "REX TEST LONG"); n = pmdde_items(&d, "REX TEST LONG"); if (r < n) { g_other++; printf("registry %d, Program Manager %d\n", r, n); } pmdde_close(&d); }
    return n;
}
int main(int argc, char **argv)
{
    typedef HRESULT (WINAPI *GF)(HWND, int, HANDLE, DWORD, LPWSTR); FILE *f = argc > 1 ? fopen(argv[1], "w") : stdout; HMODULE sh = LoadLibraryA("SHELL32.DLL"); GF gf = (GF)GetProcAddress(sh, "SHGetFolderPathW");
    WCHAR d[MAX_PATH], n[7][MAX_PATH]; int i, k, len[7], bad = 0; HRESULT h;
    if (!f) f = stdout;
    CoInitialize(NULL);
    if (!gf || gf(NULL, 0x8002, NULL, 0, d)) { fprintf(f, "no Programs folder\n"); return 1; }
    lstrcatW(d, L"\\REX TEST LONG"); CreateDirectoryW(d, NULL);
    for (i = 0; i < 7; i++) { WCHAR t[80]; len[i] = i == 6 ? 41 : 10 + i * 10; for (k = 0; k < len[i]; k++) t[k] = (WCHAR)(k % 10 == 9 ? ' ' : 'a' + (i * 3 + k) % 26); t[len[i] - 1] = 'z'; t[len[i]] = 0; lstrcpyW(n[i], d); lstrcatW(n[i], L"\\"); lstrcatW(n[i], t); lstrcatW(n[i], L".lnk"); }
    { PMDDE q; if (pmdde_open(&q)) { pmdde_exec(&q, "[DeleteGroup(REX TEST LONG)]"); pmdde_close(&q); } }      /* (one left by a run before) */
    for (i = 0; i < 7; i++) { h = make(n[i]); k = count(); fprintf(f, "name of %2d: made %08lx, items %d %s\n", len[i], (unsigned long)h, k, k == i + 1 ? "right" : "WRONG"); if (k != i + 1) bad++; }
    g_show = f; count(); g_show = NULL;
    for (i = 0; i < 7; i++) { h = make(n[i]); k = count(); if (k != 7) { bad++; fprintf(f, "name of %2d made again: items %d WRONG\n", len[i], k); } }
    fprintf(f, "all made again: items %d\n", count());
    for (i = 0; i < 7; i++) { DeleteFileW(n[i]); k = count(); fprintf(f, "name of %2d: deleted, items %d %s\n", len[i], k, k == 6 - i ? "right" : "WRONG"); if (k != 6 - i) bad++; }
    RemoveDirectoryW(d); k = count(); fprintf(f, "folder deleted: items %d %s\n", k, k == -1 ? "right (no group)" : "WRONG"); if (k != -1) bad++;
    fprintf(f, "%d wrong; %d times the registry knew fewer\n", bad, g_other); if (f != stdout) fclose(f); CoUninitialize();
    return bad;
}
