/* bigio.c - RetroExtender (REX) by the Retro Driver Consortium, GPL-2.0
 * One call for many megabytes: unbuffered and buffered, with and without an
 * OVERLAPPED on a synchronous handle, and on an overlapped one with an event
 * (Chrome's set-up writes 153 MB with one unbuffered WriteFile).
 * Run it through REXLDR.   BIGIO [megabytes] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
static int bad; static BYTE *b;
static void is(const char *what, int ok, DWORD v, DWORD e) { if (!ok) bad++; printf("  %-44s %9lu, error %4lu  %s\n", what, v, e, ok ? "right" : "WRONG"); fflush(stdout); }
static void one(const char *name, DWORD fl, int ov, DWORD n)
{
    char f[MAX_PATH], t[100]; HANDLE h; OVERLAPPED o; DWORD put = 0, e, i, w = 0; BOOL r;
    GetTempPathA(sizeof f, f); lstrcatA(f, "BIGIO.TMP"); h = CreateFileA(f, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, fl | FILE_FLAG_DELETE_ON_CLOSE, NULL); if (h == INVALID_HANDLE_VALUE) { is(name, 0, 0, GetLastError()); return; }
    for (i = 0; i < n; i += 4096) *(DWORD *)(b + i) = i ^ 0x5A5A0000;
    memset(&o, 0, sizeof o); if (fl & FILE_FLAG_OVERLAPPED) o.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    SetLastError(0); r = WriteFile(h, b, n, &put, ov ? &o : NULL); e = r ? 0 : GetLastError(); if (!r && e == ERROR_IO_PENDING) { r = GetOverlappedResult(h, &o, &put, TRUE); e = r ? 0 : GetLastError(); }
    sprintf(t, "%s: written", name); is(t, r && put == n, put, e); if (!(fl & FILE_FLAG_OVERLAPPED)) { DWORD at = SetFilePointer(h, 0, NULL, FILE_CURRENT); sprintf(t, "%s: the position", name); is(t, !r || at == n, at, 0); }
    if (r) {
        memset(b, 0, n); if (o.hEvent) ResetEvent(o.hEvent); SetFilePointer(h, 0, NULL, FILE_BEGIN); put = 0; SetLastError(0);
        r = ReadFile(h, b, n, &put, ov ? &o : NULL); e = r ? 0 : GetLastError(); if (!r && e == ERROR_IO_PENDING) { r = GetOverlappedResult(h, &o, &put, TRUE); e = r ? 0 : GetLastError(); }
        sprintf(t, "%s: read", name); is(t, r && put == n, put, e); for (i = 0; r && i < n; i += 4096) if (*(DWORD *)(b + i) != (i ^ 0x5A5A0000)) { w = i + 1; break; } if (r) { sprintf(t, "%s: the same", name); is(t, !w, w, 0); }
    }
    CloseHandle(h); if (o.hEvent) CloseHandle(o.hEvent);
}
/* the bytes come straight out of another file, seen through a mapping (7-Zip's archive reader in Chrome's set-up) */
static void mapped(const char *name, DWORD fl, DWORD off, DWORD n)
{
    char f[MAX_PATH], g[MAX_PATH], t[100]; HANDLE h, m, o2; BYTE *v; DWORD put = 0, i, e; OVERLAPPED o; BOOL r;
    GetTempPathA(sizeof f, f); lstrcpyA(g, f); lstrcatA(f, "BIGIO.TMP"); lstrcatA(g, "BIGIO2.TMP");
    h = CreateFileA(f, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL); for (i = 0; i < n + off; i += 4096) *(DWORD *)(b + i) = i ^ 0x33330000; WriteFile(h, b, n + off, &put, NULL);
    m = CreateFileMappingA(h, NULL, PAGE_READONLY, 0, 0, NULL); v = m ? (BYTE *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : NULL; sprintf(t, "%s: mapped", name); is(t, v != NULL, put, GetLastError()); if (!v) { CloseHandle(h); return; }
    o2 = CreateFileA(g, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, fl | FILE_FLAG_DELETE_ON_CLOSE, NULL); memset(&o, 0, sizeof o); put = 0; SetLastError(0); r = WriteFile(o2, v + off, n, &put, &o); e = r ? 0 : GetLastError(); sprintf(t, "%s: written", name); is(t, r && put == n, put, e);
    CloseHandle(o2); UnmapViewOfFile(v); CloseHandle(m); CloseHandle(h);
}
int main(int argc, char **argv)
{
    DWORD n = (DWORD)(argc > 1 ? atoi(argv[1]) : 153) << 20; b = (BYTE *)VirtualAlloc(NULL, n, MEM_COMMIT, PAGE_READWRITE); if (!b) { printf("no memory\n"); return 1; }
    one("unbuffered 1 MB", FILE_FLAG_NO_BUFFERING, 1, 1 << 20); one("unbuffered 16 MB", FILE_FLAG_NO_BUFFERING, 1, 16 << 20); if (n >= 48UL << 20) one("unbuffered 48 MB", FILE_FLAG_NO_BUFFERING, 1, 48 << 20);
    one("unbuffered, all, OVERLAPPED", FILE_FLAG_NO_BUFFERING, 1, n); one("unbuffered, all", FILE_FLAG_NO_BUFFERING, 0, n); one("buffered, all", 0, 0, n); one("unbuffered, all, overlapped", FILE_FLAG_NO_BUFFERING | FILE_FLAG_OVERLAPPED, 1, n);
    mapped("mapped, buffered", 0, 0, 1 << 20); mapped("mapped, unbuffered 64 KB", FILE_FLAG_NO_BUFFERING, 0, 1 << 16); mapped("mapped, unbuffered 1 MB", FILE_FLAG_NO_BUFFERING, 0, 1 << 20); mapped("mapped, unbuffered, all", FILE_FLAG_NO_BUFFERING, 4096, n - 4096);
    printf("%d wrong\n", bad); fflush(stdout); return bad;
}
