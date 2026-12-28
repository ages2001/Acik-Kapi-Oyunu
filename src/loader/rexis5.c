/*
 * rexis5.c - RetroExtender: InstallShield 5 set-ups with a 16-bit SETUP.EXE
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Such a set-up is a small Windows 3.1 program that unpacks the 32-bit engine
 * from _INST32I.EX_ into the TEMP folder and starts it.  The engine is made
 * for Windows 4.0; Windows NT 3.1 and 3.5 refuse it, and what a 16-bit program
 * starts RetroExtender does not see ("Setup is unable to run a program needed
 * to proceed with the installation ... Error 105"; measured on NT 3.1 with the
 * camera programs in Inside Out Networks' USB package).  Here the engine is
 * unpacked and started through REXLDR with the arguments the starter writes
 * into _INS0432.INI: the script, the folder for its files, the folder of the
 * set-up.
 *
 * The container: 2A AB 79 D8, at 4Eh the number of files, then for each its
 * place, packed and unpacked size, eight bytes, and two names (length word
 * first): the original and the one it gets.  The files are packed with the
 * "implode" method of the PKWARE Data Compression Library; the codes are the
 * published ones (comp.compression, Ben Rudiak-Gould, 13 August 2001).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "rexstr.h"

void rexldr_wait(HANDLE h); void rexsys_trace(const char *what, const char *detail, DWORD a, DWORD b);          /* rexldr.c */

typedef struct { WORD cnt[16], sym[64]; } HUF;
typedef struct { const BYTE *d; DWORD pos, end; int bad; } BITS;          /* pos, end: in bits */

static void huf(HUF *h, const BYTE *rep, int n)
{
    BYTE len[64]; WORD off[17]; int i, k, c = 0;
    for (i = 0; i < n; i++) for (k = 0; k <= rep[i] >> 4 && c < 64; k++) len[c++] = (BYTE)(rep[i] & 15);
    memset(h, 0, sizeof *h);
    for (i = 0; i < c; i++) h->cnt[len[i]]++;
    off[1] = 0; for (i = 1; i < 16; i++) off[i + 1] = (WORD)(off[i] + h->cnt[i]);
    for (i = 0; i < c; i++) h->sym[off[len[i]]++] = (WORD)i;
}
static unsigned bits(BITS *b, int n)
{
    unsigned v = 0; int i;
    if (b->pos + (DWORD)n > b->end) { b->bad = 1; return 0; }
    for (i = 0; i < n; i++, b->pos++) v |= (unsigned)((b->d[b->pos >> 3] >> (b->pos & 7)) & 1) << i;
    return v;
}
static int code(BITS *b, const HUF *h)                                    /* the codes stand inverted, the highest bit first */
{
    int c = 0, first = 0, idx = 0, l;
    for (l = 1; l < 16; l++) {
        c |= (int)(bits(b, 1) ^ 1);
        if (b->bad) return 0;
        if (c < first + h->cnt[l]) return h->sym[idx + c - first];
        idx += h->cnt[l]; first = (first + h->cnt[l]) << 1; c <<= 1;
    }
    b->bad = 1; return 0;
}
/* 1: all of out is there */
static int explode(const BYTE *in, DWORD cs, BYTE *out, DWORD us)
{
    static const BYTE lr[] = { 2, 35, 36, 53, 38, 23 }, dr[] = { 2, 20, 53, 230, 247, 151, 248 };
    static const WORD base[16] = { 3, 2, 4, 5, 6, 7, 8, 9, 10, 12, 16, 24, 40, 72, 136, 264 };
    static HUF L, D; BITS b; DWORD n = 0; int dict;
    if (cs < 3 || in[0] != 0 || in[1] < 4 || in[1] > 6) return 0;             /* (the kind with coded literals was not seen here) */
    dict = in[1]; huf(&L, lr, sizeof lr); huf(&D, dr, sizeof dr);
    b.d = in; b.pos = 16; b.end = cs > 0x1FFFFFFFUL ? 0 : cs * 8; b.bad = 0;
    for (;;) {
        if (bits(&b, 1)) {
            int s = code(&b, &L), k; unsigned l = base[s & 15] + bits(&b, s > 7 ? s - 7 : 0); DWORD dist;
            if (b.bad) return 0;
            if (l == 519) return n == us;
            k = l == 2 ? 2 : dict;
            dist = (DWORD)code(&b, &D) << k; dist += bits(&b, k) + 1;
            if (b.bad || dist > n || l > us - n) return 0;
            for (; l; l--, n++) out[n] = out[n - dist];
        } else {
            BYTE c = (BYTE)bits(&b, 8);
            if (b.bad || n >= us) return 0;
            out[n++] = c;
        }
    }
}
static BYTE *slurp(const char *f, DWORD *n)
{
    HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); BYTE *p = NULL; DWORD got = 0;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    *n = GetFileSize(h, NULL);
    if (*n > 0x100 && *n < 0x1000000UL && (p = (BYTE *)LocalAlloc(LMEM_FIXED, *n)) != NULL && (!ReadFile(h, p, *n, &got, NULL) || got != *n)) { LocalFree(p); p = NULL; }
    CloseHandle(h); return p;
}
static int is16(const char *f)
{
    BYTE h[64], s[2]; DWORD got = 0, o; int r = 0; HANDLE x = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (x == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(x, h, 64, &got, NULL) && got == 64 && h[0] == 'M' && h[1] == 'Z') {
        o = *(DWORD *)(h + 60);
        r = SetFilePointer(x, (LONG)o, NULL, FILE_BEGIN) == o && ReadFile(x, s, 2, &got, NULL) && got == 2 && s[0] == 'N' && s[1] == 'E';
    }
    CloseHandle(x); return r;
}
/* setup: a 16-bit SETUP.EXE of InstallShield 5 on a system that does not run
 * its engine?  1: yes, it ran and ended, *rc is the engine's exit code;
 * 0: nothing for us, or it could not be unpacked (the caller goes on) */
int rexis5_run(const char *self, const char *setup, const char *args, DWORD *rc)
{
    char src[MAX_PATH], f[MAX_PATH], tmp[MAX_PATH], made[8][MAX_PATH], eng[MAX_PATH]; static char cmd[2048]; BYTE *p, *o; DWORD n, v = GetVersion(), q, cnt, i, w; int nm = 0, k, ok;
    STARTUPINFOA si; PROCESS_INFORMATION pi;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 51 || !is16(setup)) return 0;
    rex_dirname(setup, src, MAX_PATH);
    rex_path_join(src, "SETUP.INS", f, MAX_PATH); if (GetFileAttributesA(f) == 0xFFFFFFFFUL) return 0;
    rex_path_join(src, "_INST32I.EX_", f, MAX_PATH); p = slurp(f, &n); if (!p) return 0;
    if (memcmp(p, "\x2A\xAB\x79\xD8", 4) || (cnt = *(DWORD *)(p + 0x4E)) == 0 || cnt > 8 || !GetTempPathA(MAX_PATH - 16, tmp)) { LocalFree(p); return 0; }
    k = lstrlenA(tmp); if (k && tmp[k - 1] != '\\') lstrcatA(tmp, "\\");
    k = lstrlenA(tmp);
    for (i = 0; i < 100; i++) { wsprintfA(tmp + k, "RXIS%02lu", i); if (CreateDirectoryA(tmp, NULL)) break; }
    eng[0] = 0; ok = i < 100; q = 0x52;
    for (i = 0; ok && i < cnt; i++) {
        DWORD of, cs, us; int j, l; char name[16];
        if (q + 24 > n) { ok = 0; break; }
        of = *(DWORD *)(p + q); cs = *(DWORD *)(p + q + 4); us = *(DWORD *)(p + q + 8); q += 20; name[0] = 0;
        for (j = 0; j < 2 && ok; j++) {
            if (q + 2 > n || (l = *(WORD *)(p + q)) > 12 || q + 2 + (DWORD)l > n) { ok = 0; break; }
            memcpy(name, p + q + 2, (size_t)l); name[l] = 0; q += 2 + (DWORD)l;
        }
        if (!ok || !name[0] || strpbrk(name, "\\/:") || of >= n || cs > n - of || !us || us > 0x1000000UL) { ok = 0; break; }
        o = (BYTE *)LocalAlloc(LMEM_FIXED, us); if (!o) { ok = 0; break; }
        ok = explode(p + of, cs, o, us);
        if (ok) {
            HANDLE h; rex_path_join(tmp, name, made[nm], MAX_PATH);
            h = CreateFileA(made[nm], GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            ok = h != INVALID_HANDLE_VALUE;
            if (ok) { ok = WriteFile(h, o, us, &w, NULL) && w == us; CloseHandle(h); nm++; }
            if (ok && !i) lstrcpyA(eng, made[0]);                          /* the engine is the first */
        }
        LocalFree(o);
    }
    LocalFree(p);
    if (ok && lstrlenA(self) + lstrlenA(eng) + 2 * lstrlenA(src) + lstrlenA(tmp) + lstrlenA(args) + 64 < (int)sizeof cmd) {
        wsprintfA(cmd, "\"%s\" \"%s\" %s -f%s\\SETUP.INS -z1 -c -x%s\\ -x1%s\\", self, eng, args, src, tmp, src);
        rexsys_trace("32-bit engine of a 16-bit InstallShield set-up", cmd, 0, 0);
        memset(&si, 0, sizeof si); si.cb = sizeof si;
        ok = CreateProcessA(self, cmd, NULL, NULL, FALSE, 0, NULL, src, &si, &pi);       /* (the program by name: NT 3.1 does not take a quoted one from the line) */
        if (ok) { rexldr_wait(pi.hProcess); GetExitCodeProcess(pi.hProcess, rc); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    } else { ok = 0; rexsys_trace("the engine of a 16-bit InstallShield set-up was not unpacked", f, 0, 0); }
    {   /* what we made and REXLDR put beside it goes again */
        WIN32_FIND_DATAA d; HANDLE h; char g[MAX_PATH]; int pass;
        for (pass = 0; pass < 2; pass++) {
            if (pass) lstrcpyA(g, tmp); else rex_path_join(tmp, "_REX", g, MAX_PATH);
            rex_path_join(g, "*.*", f, MAX_PATH); h = FindFirstFileA(f, &d);
            if (h != INVALID_HANDLE_VALUE) {
                do { rex_path_join(g, d.cFileName, f, MAX_PATH); if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { SetFileAttributesA(f, FILE_ATTRIBUTE_NORMAL); DeleteFileA(f); } } while (FindNextFileA(h, &d));
                FindClose(h);
            }
            RemoveDirectoryA(g);
        }
    }
    return ok;
}
