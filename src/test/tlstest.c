/*
 * tlstest.c - RetroExtender probe: thread-local storage of a DLL loaded at run time
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * TLSTEST output-file dll [raw]
 *
 * The DLL (tlsdll.c) is loaded five times, each time after the process heap's
 * free blocks were filled with FFh or 0: Windows NT 3.1 calls the TLS callbacks
 * of such a DLL itself when the block of its module entry held something other
 * than 0 where the entry's TlsIndex is.  Each callback has to run once for
 * every event, and every thread has a block of its own that begins with the
 * DLL's template.  "raw": only says what happens (the DLL as it is).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *out; static int bad, raw, blocks, same, align; static char *seen[8]; static int nseen;
static char *(WINAPI *blk)(ULONG *); static void (WINAPI *cnt)(int *, int *, int *);
static void ok(const char *t, int r) { fprintf(out, "   %-62s %s\n", t, raw ? (r ? "yes" : "no") : r ? "right" : "WRONG"); if (!r) bad++; fflush(out); }
static void fill(int with)                                /* free blocks of the sizes a module entry may have */
{
    static void *p[400]; int i, k;
    for (i = 0; i < 400; i++) { p[i] = HeapAlloc(GetProcessHeap(), 0, 0x38 + (i & 7) * 4); if (p[i]) for (k = 0; k < 0x38 + (i & 7) * 4; k++) ((BYTE *)p[i])[k] = (BYTE)with; }
    for (i = 0; i < 400; i++) if (p[i]) HeapFree(GetProcessHeap(), 0, p[i]);
}
static DWORD WINAPI thread(LPVOID p)
{
    ULONG ix; char *b = blk(&ix); int i; (void)p;
    if (b && !IsBadReadPtr(b, 36) && !memcmp(b, "TEMPLATE", 9)) blocks++;
    if (((DWORD)b & 63) == 0) align++;
    for (i = 0; i < nseen; i++) if (seen[i] == b) same++;
    if (nseen < 8) seen[nseen++] = b;
    if (b && !IsBadWritePtr(b, 4)) b[0] = 'X';
    return 0;
}
int main(int c, char **v)
{
    int run, i, a[4], m[4], o[8]; HMODULE d; HANDLE t; DWORD id; ULONG ix; char *b;
    if (c < 3 || !(out = fopen(v[1], "w"))) return 1;
    raw = c > 3;
    for (run = 0; run < 5; run++) {
        fill(run & 1 ? 0 : 0xFF); memset(o, 0, sizeof o); blocks = same = align = nseen = 0;
        d = LoadLibraryA(v[2]); fprintf(out, "%d. heap filled with %s: loaded %s, error %lu\n", run + 1, run & 1 ? "0" : "FFh", d ? "yes" : "NO", GetLastError()); if (!d) { bad++; break; }
        *(FARPROC *)&blk = GetProcAddress(d, "TlsBlock"); *(FARPROC *)&cnt = GetProcAddress(d, "TlsCounts"); if (!blk || !cnt) { fprintf(out, "exports not there\n"); return 1; }
        cnt(a, m, o); fprintf(out, "   at load: %d calls, entry point %d\n", a[1], m[1]); ok("called once at load", a[1] == 1 && m[1] == 1);
        b = blk(&ix); seen[nseen++] = b; ok("this thread has a block with the template in it", b && !IsBadReadPtr(b, 9) && !memcmp(b, "TEMPLATE", 9)); if (((DWORD)b & 63) == 0) align++;
        for (i = 0; i < 5; i++) { t = CreateThread(NULL, 0, thread, NULL, 0, &id); WaitForSingleObject(t, 10000); CloseHandle(t); }
        fprintf(out, "   five threads: %d calls at their begin, %d at their end; entry point %d, %d; index %lu\n", o[2], o[3], o[6], o[7], ix);
        ok("called once for each thread's begin and end", o[2] == 5 && o[3] == 5 && o[6] == 5 && o[7] == 5);
        ok("each thread had a block with the template in it", blocks == 5);
        ok("blocks aligned to 64 bytes, as the DLL asks", align == 6);
        FreeLibrary(d); fprintf(out, "   FreeLibrary: %d calls, entry point %d\n", o[0], o[4]); ok("called once at FreeLibrary", o[0] == 1 && o[4] == 1);
    }
    fprintf(out, "%d %s\n", bad, raw ? "times no" : "wrong"); fclose(out);
    return bad;
}
