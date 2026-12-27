/*
 * pingtest.c - RetroExtender probe: IcmpSendEcho and TransmitFile
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * PINGTEST output-file address [silent-address]
 *
 * With REXSHIM.DLL of the probe's folder: echoes to address (one after the
 * other, several at once with events, a small answer buffer), the time-out at
 * silent-address; then a file through a socket to itself with TransmitFile,
 * with and without an OVERLAPPED, and what arrived compared byte by byte.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef struct { BYTE ttl, tos, flags, optlen; BYTE *opt; } IPOPT;
typedef struct { DWORD addr, status, rtt; WORD len, resv; void *data; IPOPT o; } REPLY;
typedef struct { void *head; DWORD hn; void *tail; DWORD tn; } TFBUF;
typedef UINT_PTR SOCK;
static HMODULE sh; static FILE *out; static int bad;
static FARPROC F(const char *n) { FARPROC f = GetProcAddress(sh, n); if (!f) { fprintf(out, "not there: %s\n", n); bad++; } return f; }
static void ok(const char *t, int r) { fprintf(out, "%-60s %s\n", t, r ? "right" : "WRONG"); if (!r) bad++; fflush(out); }
typedef struct { WORD fam, port; DWORD addr; char z[8]; } SA;
static SOCK ls; static char *got; static DWORD ngot;
static SOCK (WINAPI *p_accept)(SOCK, void *, int *); static int (WINAPI *p_recv)(SOCK, char *, int, int); static int (WINAPI *p_closesocket)(SOCK);
static DWORD WINAPI taker(LPVOID p)
{
    SA a; int n = sizeof a, k; SOCK s = p_accept(ls, &a, &n);
    ngot = 0; (void)p;
    if (s == (SOCK)-1) return 1;
    while (ngot < 0x100000 && (k = p_recv(s, got + ngot, 0x4000, 0)) > 0) ngot += (DWORD)k;
    p_closesocket(s);
    return 0;
}
int main(int c, char **v)
{
    HANDLE (WINAPI *cr)(void); BOOL (WINAPI *cl)(HANDLE); DWORD (WINAPI *se)(HANDLE, DWORD, void *, WORD, IPOPT *, void *, DWORD, DWORD);
    DWORD (WINAPI *s2)(HANDLE, HANDLE, void *, void *, DWORD, void *, WORD, IPOPT *, void *, DWORD, DWORD); DWORD (WINAPI *pr)(void *, DWORD);
    int a[4], i, k; DWORD ad, sil = 0, n, t; char d[600], b[5][1200], line[200]; HANDLE h, e[5]; REPLY *r = (REPLY *)b[0]; IPOPT o;
    if (c < 3) { printf("PINGTEST output-file address [silent-address]\n"); return 1; }
    out = fopen(v[1], "w");
    if (!out) return 1;
    sh = LoadLibraryA("REXSHIM.DLL");
    if (!sh) { fprintf(out, "no REXSHIM.DLL\n"); return 1; }
    sscanf(v[2], "%d.%d.%d.%d", a, a + 1, a + 2, a + 3); ad = (DWORD)(a[0] | a[1] << 8 | a[2] << 16) | (DWORD)a[3] << 24;
    if (c > 3) { sscanf(v[3], "%d.%d.%d.%d", a, a + 1, a + 2, a + 3); sil = (DWORD)(a[0] | a[1] << 8 | a[2] << 16) | (DWORD)a[3] << 24; }
    *(FARPROC *)&cr = F("IcmpCreateFile"); *(FARPROC *)&cl = F("IcmpCloseHandle"); *(FARPROC *)&se = F("IcmpSendEcho"); *(FARPROC *)&s2 = F("IcmpSendEcho2"); *(FARPROC *)&pr = F("IcmpParseReplies");
    if (bad) return 1;
    for (i = 0; i < 600; i++) d[i] = (char)(i * 7 + 1);
    h = cr(); fprintf(out, "IcmpCreateFile %p error %lu\n", h, GetLastError()); ok("a handle", h != INVALID_HANDLE_VALUE);
    for (i = 0; i < 3; i++) {
        int len = i == 0 ? 32 : i == 1 ? 0 : 500;
        memset(b[0], 0xEE, sizeof b[0]); n = se(h, ad, d, (WORD)len, NULL, b[0], sizeof b[0], 3000);
        fprintf(out, "echo of %d bytes: %lu answer(s), error %lu, status %lu, from %08lx, %lu ms, %u bytes, ttl %u\n", len, n, GetLastError(), r->status, r->addr, r->rtt, r->len, r->o.ttl);
        ok("one good answer with the same data", n == 1 && !r->status && r->addr == ad && r->len == len && !memcmp(r->data, d, (size_t)len) && (char *)r->data >= b[0] && (char *)r->data + len <= b[0] + sizeof b[0]);
    }
    memset(&o, 0, sizeof o); o.ttl = 5; n = se(h, ad, d, 40, &o, b[0], sizeof b[0], 3000); ok("with a time to live of its own", n == 1 && !r->status);
    n = se(h, ad, d, 100, NULL, b[0], sizeof(REPLY) + 20, 3000); fprintf(out, "small buffer: %lu answer(s), status %lu, %u bytes\n", n, r->status, r->len); ok("a buffer that is too small: IP_BUF_TOO_SMALL", n == 1 && r->status == 11001 && r->len == 20);
    for (i = 0; i < 5; i++) e[i] = CreateEventA(NULL, TRUE, FALSE, NULL);
    for (n = 0, k = 0, t = 0; n < 20; n++) {                /* (often: what one thread's request does to another's shows only now and then) */
        for (i = 0; i < 5; i++) if (s2(h, e[i], NULL, NULL, ad, d + i, (WORD)(50 + i), NULL, b[i], sizeof b[i], 5000) || GetLastError() != ERROR_IO_PENDING) bad++;
        if (WaitForMultipleObjects(5, e, TRUE, 8000) >= 5) { fprintf(out, "round %lu: not all events set\n", n); bad++; }
        for (i = 0; i < 5; i++) {
            REPLY *q = (REPLY *)b[i];
            if (pr(q, sizeof b[i]) == 1 && !q->status && q->len == 50 + i && !memcmp(q->data, d + i, (size_t)(50 + i))) k++;
            else { fprintf(out, "round %lu, ping %d: status %lu, %u bytes\n", n, i, q->status, q->len); fflush(out); }
            if (q->rtt > t) t = q->rtt;
        }
    }
    fprintf(out, "five at once, 20 times: %d good answers, the slowest after %lu ms\n", k, t);
    ok("five at once, 20 times: each with its own data", k == 100);
    if (sil) {
        t = GetTickCount(); n = se(h, sil, d, 32, NULL, b[0], sizeof b[0], 1500); k = (int)GetLastError(); t = GetTickCount() - t;
        fprintf(out, "nobody there: %lu answer(s), error %d after %lu ms\n", n, k, t); ok("no answer: IP_REQ_TIMED_OUT in time", !n && k == 11010 && t >= 1300 && t < 3500);
        n = s2(h, e[0], NULL, NULL, sil, d, 32, NULL, b[0], sizeof b[0], 1000); t = WaitForSingleObject(e[0], 5000); n = pr(b[0], sizeof b[0]); ok("the same with an event", !t && !n && GetLastError() == 11010);
    }
    ok("closed", cl(h)); SetLastError(0); ok("closed twice: refused", !cl(h));
    {   /* TransmitFile */
        int (WINAPI *st)(WORD, void *); SOCK (WINAPI *so)(int, int, int); int (WINAPI *bi)(SOCK, void *, int); int (WINAPI *li)(SOCK, int); int (WINAPI *gn)(SOCK, void *, int *); int (WINAPI *co)(SOCK, void *, int);
        BOOL (WINAPI *tf)(SOCK, HANDLE, DWORD, DWORD, LPOVERLAPPED, TFBUF *, DWORD); char ws[600], tmp[MAX_PATH], *w; SA sa; SOCK s; HANDLE f, th; DWORD id, len = 200001; TFBUF tb; int p; OVERLAPPED ov;
        *(FARPROC *)&st = F("WSAStartup"); *(FARPROC *)&so = F("socket"); *(FARPROC *)&bi = F("bind"); *(FARPROC *)&li = F("listen"); *(FARPROC *)&gn = F("getsockname"); *(FARPROC *)&co = F("connect");
        *(FARPROC *)&p_accept = F("accept"); *(FARPROC *)&p_recv = F("recv"); *(FARPROC *)&p_closesocket = F("closesocket"); *(FARPROC *)&tf = F("TransmitFile");
        if (bad) goto end;
        st(0x0202, ws); got = (char *)malloc(0x110000); w = (char *)malloc(len);
        for (i = 0; i < (int)len; i++) w[i] = (char)(i * 13 + i / 251);
        GetTempPathA(MAX_PATH, tmp); lstrcatA(tmp, "PINGTEST.TMP");
        f = CreateFileA(tmp, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); WriteFile(f, w, len, &n, NULL);
        for (p = 0; p < 4; p++) {
            DWORD from = p == 2 ? 1000 : 0, want = p == 1 ? 70000 : len - from, all;
            ls = so(2, 1, 0); memset(&sa, 0, sizeof sa); sa.fam = 2; sa.addr = 0x0100007F; bi(ls, &sa, sizeof sa); i = sizeof sa; gn(ls, &sa, &i); li(ls, 1);
            th = CreateThread(NULL, 0, taker, NULL, 0, &id); s = so(2, 1, 0); i = co(s, &sa, sizeof sa);
            tb.head = "HEAD"; tb.hn = 4; tb.tail = "THE TAIL"; tb.tn = 8; all = want + (p == 3 ? 0 : 12);
            SetFilePointer(f, 0, NULL, FILE_BEGIN); memset(&ov, 0, sizeof ov); ov.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL); ov.Offset = from; SetLastError(0);
            if (p < 2) k = tf(s, f, p == 1 ? 70000 : 0, 0, NULL, &tb, 0);
            else { k = tf(s, f, 0, p == 3 ? 3000 : 0, &ov, p == 3 ? NULL : &tb, 0); k = !k && GetLastError() == ERROR_IO_PENDING && !WaitForSingleObject(ov.hEvent, 20000) && !ov.Internal && ov.InternalHigh == all; }
            p_closesocket(s); WaitForSingleObject(th, 20000); p_closesocket(ls); CloseHandle(ov.hEvent);
            sprintf(line, "TransmitFile %s: %lu bytes arrived of %lu", p == 0 ? "whole, head and tail" : p == 1 ? "70000 bytes" : p == 2 ? "overlapped, from 1000" : "overlapped, file only", ngot, all);
            ok(line, k && ngot == all && (p == 3 ? !memcmp(got, w, len) : !memcmp(got, "HEAD", 4) && !memcmp(got + 4, w + from, want) && !memcmp(got + 4 + want, "THE TAIL", 8)));
        }
        CloseHandle(f); DeleteFileA(tmp);
    }
end:
    fprintf(out, "%d wrong\n", bad); fclose(out);
    return bad;
}
