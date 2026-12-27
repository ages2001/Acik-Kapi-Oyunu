/*
 * w8test.c - RetroExtender probe: what programs of Windows 8 and later take
 * for granted about shared memory and registry watches
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * W8TEST output-file [raw]
 *
 * With REXSHIM.DLL of the probe's folder; "raw" asks the system's own DLLs.
 *  1 A section without a name keeps to its access list: a handle for reading
 *    cannot be duplicated into one for writing (Chromium's processes try it).
 *  2 RegNotifyChangeKeyValue with REG_NOTIFY_THREAD_AGNOSTIC: the end of the
 *    thread that called does not set the event, a change of the key does.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *out; static int bad;
static LONG (WINAPI *rn)(HKEY, BOOL, DWORD, HANDLE, BOOL); static HKEY key; static HANDLE ev; static LONG got;
static void ok(const char *t, int r) { DWORD e = GetLastError(); fprintf(out, "%-66s %s  (error %lu)\n", t, r ? "right" : "WRONG", e); if (!r) bad++; fflush(out); }
static DWORD WINAPI watcher(LPVOID p) { (void)p; got = rn(key, TRUE, 0x1000000FUL, ev, TRUE); return 0; }
static void section(HANDLE h, const char *what, int list)
{
    char t[100]; HANDLE me = GetCurrentProcess(), r = NULL, w = NULL; void *p; BOOL k; int i;
    sprintf(t, "%s: made", what); ok(t, h != NULL); if (!h) return;
    SetLastError(0); k = DuplicateHandle(me, h, me, &r, FILE_MAP_READ | 1, FALSE, 0); sprintf(t, "%s: a copy for reading", what); ok(t, k); if (!k) return;
    SetLastError(0); k = DuplicateHandle(me, r, me, &w, FILE_MAP_WRITE, FALSE, 0); sprintf(t, "%s: that one made to write %s", what, list ? "is refused" : "(no list: allowed)"); ok(t, list ? !k : k); if (k) CloseHandle(w);
    SetLastError(0); k = DuplicateHandle(me, h, me, &w, FILE_MAP_WRITE, FALSE, 0); sprintf(t, "%s: the first one copied to write", what); ok(t, k); if (k) CloseHandle(w);
    p = MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, 0); if (p) for (i = 0; i < 4096; i++) ((BYTE *)p)[i] = (BYTE)(i * 7);
    { BYTE *q = (BYTE *)MapViewOfFile(r, FILE_MAP_READ, 0, 0, 0); for (i = 0; p && q && i < 4096 && q[i] == (BYTE)(i * 7); i++) ; sprintf(t, "%s: written there, read here", what); ok(t, i == 4096); if (q) UnmapViewOfFile(q); }
    if (p) UnmapViewOfFile(p);
    CloseHandle(r); CloseHandle(h);
}
int main(int c, char **v)
{
    HANDLE (WINAPI *cw)(HANDLE, LPSECURITY_ATTRIBUTES, DWORD, DWORD, DWORD, LPCWSTR), (WINAPI *ca)(HANDLE, LPSECURITY_ATTRIBUTES, DWORD, DWORD, DWORD, LPCSTR);
    ACL a; SECURITY_DESCRIPTOR sd; SECURITY_ATTRIBUTES sa; int raw = c > 2, i; HMODULE sh; HANDLE t[2]; DWORD id;
    if (c < 2 || !(out = fopen(v[1], "w"))) return 1;
    sh = raw ? GetModuleHandleA("KERNEL32.DLL") : LoadLibraryA("REXSHIM.DLL"); if (!sh) { fprintf(out, "no REXSHIM.DLL\n"); return 1; }
    *(FARPROC *)&cw = GetProcAddress(sh, "CreateFileMappingW"); *(FARPROC *)&ca = GetProcAddress(sh, "CreateFileMappingA"); *(FARPROC *)&rn = GetProcAddress(raw ? GetModuleHandleA("ADVAPI32.DLL") : sh, "RegNotifyChangeKeyValue");
    if (!cw || !ca || !rn) { fprintf(out, "functions not there\n"); return 1; }
    InitializeAcl(&a, sizeof a, ACL_REVISION); InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION); SetSecurityDescriptorDacl(&sd, TRUE, &a, FALSE);
    sa.nLength = sizeof sa; sa.lpSecurityDescriptor = &sd; sa.bInheritHandle = FALSE;
    SetLastError(0); section(cw(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, 65536, NULL), "W, empty access list", 1);
    SetLastError(0); section(ca(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, 65536, NULL), "A, empty access list", 1);
    SetLastError(0); section(cw(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 65536, NULL), "W, no descriptor", 0);
    RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\RexW8Test\\Below", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &key, &id); RegCloseKey(key);
    ok("the key to watch", RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\RexW8Test", 0, KEY_ALL_ACCESS, &key) == 0);
    for (i = 0; i < 2; i++) {
        ev = CreateEventA(NULL, TRUE, FALSE, NULL); got = -1;
        t[0] = CreateThread(NULL, 0, watcher, NULL, 0, &id); WaitForSingleObject(t[0], 5000); CloseHandle(t[0]);
        SetLastError((DWORD)got); ok("watch, any thread's: taken", got == 0);
        ok("   the thread is gone, no event", got == 0 && WaitForSingleObject(ev, 1500) == WAIT_TIMEOUT);
        { HKEY b; DWORD d = GetTickCount(); if (!RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\RexW8Test\\Below", 0, KEY_ALL_ACCESS, &b)) { RegSetValueExA(b, "v", 0, REG_DWORD, (BYTE *)&d, 4); RegCloseKey(b); } }
        ok("   a value below it changed, event", got == 0 && WaitForSingleObject(ev, 5000) == WAIT_OBJECT_0);
        CloseHandle(ev);
    }
    RegCloseKey(key); RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\RexW8Test\\Below"); RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\RexW8Test");
    fprintf(out, "%d wrong\n", bad); fclose(out);
    return bad;
}
