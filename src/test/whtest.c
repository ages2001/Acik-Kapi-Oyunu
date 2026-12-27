/*
 * whtest.c - RetroExtender probe: WinHTTP (REXSHIM batch 53 over WinINet)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * WHTEST output-file host port path [secure] [async] [proxy host:port]
 *
 * Fetches one URL with WinHTTP from REXSHIM.DLL (which uses the system's
 * WINHTTP.DLL where there is one, else WinINet) and writes the status code,
 * the raw response headers, the number of body bytes and the first 200 of
 * them; with "async" through a WINHTTP_FLAG_ASYNC session and the status
 * callback, logging each notification.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static FILE *out;
static HMODULE dll;
static FARPROC fn(const char *name)
{
    FARPROC f = dll ? GetProcAddress(dll, name) : NULL;
    if (!f) fprintf(out, "%s: missing\n", name);
    return f;
}
typedef HANDLE (WINAPI *OPEN)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
typedef HANDLE (WINAPI *CONN)(HANDLE, LPCWSTR, WORD, DWORD);
typedef HANDLE (WINAPI *OREQ)(HANDLE, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR *, DWORD);
typedef BOOL (WINAPI *SEND)(HANDLE, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
typedef BOOL (WINAPI *RECV)(HANDLE, LPVOID);
typedef BOOL (WINAPI *QH)(HANDLE, DWORD, LPCWSTR, LPVOID, LPDWORD, LPDWORD);
typedef BOOL (WINAPI *QDA)(HANDLE, LPDWORD);
typedef BOOL (WINAPI *READ)(HANDLE, LPVOID, DWORD, LPDWORD);
typedef BOOL (WINAPI *CLOSE)(HANDLE);
typedef void (CALLBACK *CB)(HANDLE, DWORD_PTR, DWORD, LPVOID, DWORD);
typedef CB (WINAPI *SSC)(HANDLE, CB, DWORD, DWORD_PTR);

static HANDLE ev;
static DWORD last, lastlen;
static BYTE *lastinfo;
static void CALLBACK cb(HANDLE h, DWORD_PTR ctx, DWORD st, LPVOID info, DWORD len)
{
    (void)h;
    fprintf(out, "  callback ctx=%lu status=0x%08lx len=%lu", (unsigned long)ctx, (unsigned long)st, (unsigned long)len);
    if (st == 0x00200000UL && info) fprintf(out, " api=%lu error=%lu", (unsigned long)((DWORD_PTR *)info)[0], (unsigned long)((DWORD *)info)[1]);
    if (st == 0x00040000UL && info) fprintf(out, " available=%lu", (unsigned long)*(DWORD *)info);
    fprintf(out, "\n"); fflush(out);
    if (st & 0x007E0000UL) { last = st; lastlen = len; lastinfo = (BYTE *)info; SetEvent(ev); }
}
static int waitfor(DWORD want)
{
    if (WaitForSingleObject(ev, 60000) != WAIT_OBJECT_0) { fprintf(out, "timeout waiting for 0x%08lx\n", (unsigned long)want); return 0; }
    return last == want;
}

int main(int argc, char **argv)
{
    WCHAR host[256], path[1024], proxy[256]; static BYTE body[65536]; static WCHAR hdr[16384];
    int port, secure = 0, async = 0, k; DWORD n, total = 0, status = 0, len;
    OPEN op; CONN cn; OREQ orq; SEND sd; RECV rv; QH qh; QDA qa; READ rd; CLOSE cl; SSC ssc;
    HANDLE s, c, r; const char *px = NULL;
    if (argc < 5) { printf("usage: WHTEST output-file host port path [secure] [async] [proxy host:port]\n"); return 2; }
    out = fopen(argv[1], "w");
    if (!out) return 1;
    for (k = 5; k < argc; k++) {
        if (!strcmp(argv[k], "secure")) secure = 1;
        else if (!strcmp(argv[k], "async")) async = 1;
        else if (!strcmp(argv[k], "proxy") && k + 1 < argc) px = argv[++k];
    }
    dll = LoadLibraryA("REXSHIM.DLL");
    fprintf(out, "WHTEST version %08lx REXSHIM %s host=%s port=%s path=%s secure=%d async=%d proxy=%s\n",
            (unsigned long)GetVersion(), dll ? "loaded" : "missing", argv[2], argv[3], argv[4], secure, async, px ? px : "-");
    op = (OPEN)fn("WinHttpOpen"); cn = (CONN)fn("WinHttpConnect"); orq = (OREQ)fn("WinHttpOpenRequest");
    sd = (SEND)fn("WinHttpSendRequest"); rv = (RECV)fn("WinHttpReceiveResponse"); qh = (QH)fn("WinHttpQueryHeaders");
    qa = (QDA)fn("WinHttpQueryDataAvailable"); rd = (READ)fn("WinHttpReadData"); cl = (CLOSE)fn("WinHttpCloseHandle");
    ssc = (SSC)fn("WinHttpSetStatusCallback");
    if (!op || !cn || !orq || !sd || !rv || !qh || !qa || !rd || !cl || !ssc) { fclose(out); return 1; }
    MultiByteToWideChar(CP_ACP, 0, argv[2], -1, host, 256);
    MultiByteToWideChar(CP_ACP, 0, argv[4], -1, path, 1024);
    port = atoi(argv[3]);
    if (px) MultiByteToWideChar(CP_ACP, 0, px, -1, proxy, 256);
    s = op(L"REX WHTEST/1.0", px ? 3 : 1, px ? proxy : NULL, NULL, async ? 0x10000000UL : 0);
    fprintf(out, "WinHttpOpen %s (%lu)\n", s ? "ok" : "failed", (unsigned long)GetLastError());
    if (!s) { fclose(out); return 1; }
    c = cn(s, host, (WORD)port, 0);
    fprintf(out, "WinHttpConnect %s (%lu)\n", c ? "ok" : "failed", (unsigned long)GetLastError());
    if (!c) { cl(s); fclose(out); return 1; }
    r = orq(c, L"GET", path, NULL, NULL, NULL, secure ? 0x00800000UL : 0);
    fprintf(out, "WinHttpOpenRequest %s (%lu)\n", r ? "ok" : "failed", (unsigned long)GetLastError());
    if (!r) { cl(c); cl(s); fclose(out); return 1; }
    if (async) {
        ev = CreateEventA(NULL, FALSE, FALSE, NULL);
        ssc(r, cb, 0xFFFFFFFFUL, 0);
        if (!sd(r, NULL, 0, NULL, 0, 0, 77) || !waitfor(0x00400000UL)) goto done;
        if (!rv(r, NULL) || !waitfor(0x00020000UL)) goto done;
    } else {
        if (!sd(r, NULL, 0, NULL, 0, 0, 77)) { fprintf(out, "WinHttpSendRequest failed %lu\n", (unsigned long)GetLastError()); goto done; }
        if (!rv(r, NULL)) { fprintf(out, "WinHttpReceiveResponse failed %lu\n", (unsigned long)GetLastError()); goto done; }
    }
    len = sizeof status;
    if (qh(r, 19 | 0x20000000UL, NULL, &status, &len, NULL)) fprintf(out, "status %lu\n", (unsigned long)status);
    else fprintf(out, "status query failed %lu\n", (unsigned long)GetLastError());
    len = sizeof hdr;
    if (qh(r, 22, NULL, hdr, &len, NULL)) {
        char a[16384]; WideCharToMultiByte(CP_ACP, 0, hdr, -1, a, sizeof a, NULL, NULL);
        fprintf(out, "--- headers (%lu bytes) ---\n%s--- end ---\n", (unsigned long)len, a);
    } else fprintf(out, "raw headers failed %lu\n", (unsigned long)GetLastError());
    for (;;) {
        DWORD avail = 0;
        if (async) {
            if (!qa(r, NULL) || !waitfor(0x00040000UL)) break;
            avail = lastinfo ? *(DWORD *)lastinfo : 0;
            if (!avail) break;
            if (avail > sizeof body - total) avail = sizeof body - total;
            if (!avail || !rd(r, body + total, avail, NULL) || !waitfor(0x00080000UL)) break;
            n = lastlen;
        } else {
            if (!qa(r, &avail) || !avail) break;
            if (avail > sizeof body - total) avail = sizeof body - total;
            if (!avail || !rd(r, body + total, avail, &n)) break;
        }
        if (!n) break;
        total += n;
        if (total >= sizeof body) break;
    }
    fprintf(out, "body bytes %lu\n", (unsigned long)total);
    if (total) { fwrite(body, 1, total < 200 ? total : 200, out); fprintf(out, "\n"); }
done:
    cl(r); cl(c); cl(s);
    fprintf(out, "done\n");
    fclose(out);
    return 0;
}
