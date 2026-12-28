/* RetroExtender - REX64: does memory keep what x64 code writes while its neighbours are given back, committed again, protected, and memory is short?
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0        PAGE64 [rounds] [MB held beside] */
#include <windows.h>
typedef unsigned long long u64; typedef unsigned char u8;
static void say(const char *f, ...) { char b[200]; DWORD w; va_list v; va_start(v, f); wvsprintfA(b, f, v); va_end(v); WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), b, lstrlenA(b), &w, 0); }
static int num(char **p) { int n = 0; while (**p == ' ') ++*p; while (**p >= '0' && **p <= '9') n = n * 10 + *(*p)++ - '0'; return n; }
#define NC 40
static u8 *ch[NC]; static u64 tag[NC]; static int lost[8];
static int whole(int i) { u64 *h = (u64*)ch[i]; return h[0] == tag[i] && h[511] == ~tag[i] && h[512] == tag[i] + 1 && *(u64*)(ch[i] + 0x3000) == tag[i] + 3 && *(u64*)(ch[i] + 0x4ff8) == tag[i] + 4; }
static void see(int step, int round, int i) { if (!ch[i] || whole(i)) return; if (!lost[step]++) say("lost after step %d, round %d: %x %x, wanted %x\r\n", step, round, (int)*(u64*)ch[i], (int)*(u64*)(ch[i] + 0x3000), (int)tag[i]); ((u64*)ch[i])[0] = tag[i]; }
static DWORD WINAPI other(void *p) { volatile LONG *stop = p; while (!*stop) { u8 *m = VirtualAlloc(0, 0x40000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); int i; if (m) { for (i = 0; i < 0x40000; i += 4096) m[i] = 1; VirtualFree(m, 0, MEM_RELEASE); } } return 0; }
void start(void)
{
    char *c = GetCommandLineA(); int rounds, mb, r, i, k, bad = 0; u8 *big = 0; DWORD o, id; volatile LONG stop = 0; HANDLE t; u64 seed = 0x1234567;
    if (*c == '"') { for (c++; *c && *c != '"'; c++) ; if (*c) c++; } else while (*c && *c != ' ') c++; rounds = num(&c); mb = num(&c); if (!rounds) rounds = 300;
    if (mb) { big = VirtualAlloc(0, (u64)mb << 20, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (!big) say("no %d MB\r\n", mb); }
    t = CreateThread(0, 0, other, (void*)&stop, 0, &id);
    for (r = 0; r < rounds; r++) {
        i = r % NC; if (ch[i]) { see(0, r, i); VirtualFree(ch[i], 0, MEM_RELEASE); } seed = seed * 6364136223846793005ull + 1442695040888963407ull; tag[i] = seed | 1;
        ch[i] = VirtualAlloc(0, 0x100000, MEM_RESERVE, PAGE_NOACCESS); if (!ch[i] || !VirtualAlloc(ch[i], 0x23000, MEM_COMMIT, PAGE_READWRITE)) { say("no memory in round %d\r\n", r); break; }
        { u64 *h = (u64*)ch[i]; h[0] = tag[i]; h[511] = ~tag[i]; h[512] = tag[i] + 1; *(u64*)(ch[i] + 0x3000) = tag[i] + 3; *(u64*)(ch[i] + 0x4ff8) = tag[i] + 4; }
        VirtualFree(ch[i] + 0x2000, 0x1000, MEM_DECOMMIT); see(1, r, i);
        VirtualAlloc(ch[i] + 0x23000, 0x20000, MEM_COMMIT, PAGE_READWRITE); see(2, r, i); for (k = 0; k < 0x20000; k += 4096) ch[i][0x23000 + k] = (u8)k; see(3, r, i);
        VirtualFree(ch[i] + 0x10000, 0x8000, MEM_DECOMMIT); see(4, r, i); VirtualAlloc(ch[i] + 0x10000, 0x8000, MEM_COMMIT, PAGE_READWRITE); see(5, r, i); if (ch[i][0x10000]) bad++; VirtualProtect(ch[i] + 0x8000, 0x1000, PAGE_READONLY, &o); see(6, r, i);
        if (big) for (k = 0; k < 64; k++) { seed = seed * 6364136223846793005ull + 1; big[(seed >> 20) % ((u64)mb << 20)]++; } for (k = 0; k < NC; k++) see(7, r, k);
    }
    stop = 1; WaitForSingleObject(t, 5000); for (k = 0, i = 0; i < 8; i++) k += lost[i]; say("PAGE64: %d rounds, lost %d (%d %d %d %d %d %d %d %d), not zero %d\r\n", r, k, lost[0], lost[1], lost[2], lost[3], lost[4], lost[5], lost[6], lost[7], bad); ExitProcess(k + bad);
}
