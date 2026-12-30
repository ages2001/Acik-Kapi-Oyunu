/* ec64.c: ECDSA of the NSS in a Firefox folder (argument), many times: does x64 code count right here?    by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <windows.h>
#include "ec64d.h"          /* keys and signatures made for this test by openssl */
typedef struct { int type; unsigned char *data; unsigned len; } IT;
static void say(const char *s) { DWORD n; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), s, lstrlenA(s), &n, 0); }
void start(void)
{
    char *c = GetCommandLineA(), b[300], d[300]; HMODULE m; int i, j, r, k; for (; *c && *c != ' '; c++) ; while (*c == ' ') c++; lstrcpyA(d, c); SetCurrentDirectoryA(d); wsprintfA(b, "%s\\nss3.dll", d); m = LoadLibraryExA(b, 0, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!m) { wsprintfA(b, "nss3.dll: error %d\r\n", GetLastError()); say(b); ExitProcess(1); }
#define F(ret, n, ...) ret (*n)(__VA_ARGS__) = (void*)GetProcAddress(m, #n)
    F(int, NSS_NoDB_Init, const char*); F(void*, SECKEY_DecodeDERSubjectPublicKeyInfo, IT*); F(void*, SECKEY_ExtractPublicKey, void*); F(int, PK11_Verify, void*, IT*, IT*, void*); F(int, PORT_GetError, void); F(int, PR_GetError, void);
    r = NSS_NoDB_Init(""); wsprintfA(b, "init %d (%d)\r\n", r, r ? PR_GetError() : 0); say(b);
    for (k = 0; k < 3; k++) { IT p = { 0, ks[k].p, ks[k].pl }; void *sp = SECKEY_DecodeDERSubjectPublicKeyInfo(&p), *pk = sp ? SECKEY_ExtractPublicKey(sp) : 0; int good = 0, bad = 0, err = 0; DWORD t = GetTickCount();
        for (j = 0; pk && j < 25; j++) for (i = 0; i < 4; i++) { IT s = { 0, ks[k].t[i].s, ks[k].sl }, h = { 0, ks[k].t[i].h, 32 }; if (!PK11_Verify(pk, &s, &h, 0)) good++; else bad++, err = PR_GetError(); }
        { IT s = { 0, ks[k].t[0].s, ks[k].sl }, h = { 0, ks[k].t[1].h, 32 }; r = pk ? PK11_Verify(pk, &s, &h, 0) : 9; }
        wsprintfA(b, "P-%d: key %d, %d right, %d wrong (error %d), another text: %s, %d ms\r\n", ks[k].bits, pk != 0, good, bad, err, r == -1 ? "refused" : "ACCEPTED?", GetTickCount() - t); say(b); }
    ExitProcess(0);
}
