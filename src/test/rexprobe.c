/*
 * rexprobe.c - REXPROBE.EXE: in-guest loader probe (test tool, not shipped)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     REXPROBE.EXE <logfile> <dll> [<dll> ...]
 *
 * Loads each DLL in turn and appends to <logfile>, flushed before every
 * step, so the last line names the module whose load or initialisation
 * took the process down.  After each load it also records the thread's
 * TEB->ThreadLocalStoragePointer (fs:[2Ch]) and, for a DLL with a TLS
 * directory, the TLS index the loader assigned - which shows whether the
 * system supports implicit TLS in DLLs (__declspec(thread)).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static FILE *g_f;
static void say(const char *fmt, const char *a, unsigned long b, unsigned long c)
{
    if (!g_f) return;
    fprintf(g_f, fmt, a, b, c);
    fflush(g_f);
}

static unsigned long teb_tls(void)
{
    unsigned long v;
#if defined(__WATCOMC__)
    unsigned long rd(void);
#pragma aux rd = "mov eax, fs:[2Ch]" value [eax];
    v = rd();
#else
    __asm__ volatile ("movl %%fs:0x2c, %0" : "=r"(v));
#endif
    return v;
}

/* the TLS index slot of a loaded module (its TLS directory's AddressOfIndex) */
static long tls_index_of(HMODULE m, unsigned long *slotva)
{
    BYTE *b = (BYTE *)m;
    IMAGE_NT_HEADERS *nt;
    IMAGE_DATA_DIRECTORY *d;
    if (!b || *(WORD *)b != 0x5A4D) return -2;
    nt = (IMAGE_NT_HEADERS *)(b + *(LONG *)(b + 0x3C));
    d = &nt->OptionalHeader.DataDirectory[9];
    if (!d->VirtualAddress) return -1;
    {
        DWORD *tls = (DWORD *)(b + d->VirtualAddress);
        DWORD *idx = (DWORD *)(ULONG_PTR)tls[2];        /* AddressOfIndex (VA) */
        *slotva = (unsigned long)(ULONG_PTR)idx;
        if (!idx || IsBadReadPtr(idx, 4)) return -3;
        return (long)*idx;
    }
}

static LONG WINAPI filt(EXCEPTION_POINTERS *e)
{
    say("EXCEPTION %s code=%08lx at %08lx\n", "", e->ExceptionRecord->ExceptionCode,
        (unsigned long)(ULONG_PTR)e->ExceptionRecord->ExceptionAddress);
    return EXCEPTION_EXECUTE_HANDLER;
}

int main(int argc, char **argv)
{
    int i;
    if (argc < 3) return 2;
    g_f = fopen(argv[1], "a");
    SetUnhandledExceptionFilter(filt);
    say("PROBE %s teb_tls=%08lx %lu\n", "start", teb_tls(), (unsigned long)GetVersion());
    for (i = 2; i < argc; i++) {
        HMODULE m; unsigned long slot = 0; long idx;
        if (!strcmp(argv[i], "gpa") && i + 2 < argc) {
            /* gpa <dll> <name>: the system's and REXCORE's GetProcAddress */
            typedef FARPROC (WINAPI *GPA)(HMODULE, LPCSTR);
            HMODULE c = LoadLibraryA("REXCORE.DLL"), d = LoadLibraryA(argv[i + 1]);
            GPA rg = c ? (GPA)GetProcAddress(c, "GetProcAddress") : NULL;
            char fn[MAX_PATH] = "";
            if (c) GetModuleFileNameA(c, fn, MAX_PATH);
            say("GPA  rexcore=%s base=%08lx dll=%08lx\n", fn, (unsigned long)(ULONG_PTR)c, (unsigned long)(ULONG_PTR)d);
            say("GPA  %s system=%08lx rexcore=%08lx\n", argv[i + 2],
                (unsigned long)(ULONG_PTR)(d ? GetProcAddress(d, argv[i + 2]) : NULL),
                (unsigned long)(ULONG_PTR)(d && rg ? rg(d, argv[i + 2]) : NULL));
            i += 2;
            continue;
        }
        if (!strcmp(argv[i], "wins")) {
            /* wins: every top-level window - class, title, style, rect, pid */
            HWND w = GetWindow(GetDesktopWindow(), GW_CHILD);
            int k = 0;
            for (; w && k < 400; w = GetWindow(w, GW_HWNDNEXT), k++) {
                char cls[96], tit[96]; RECT r; DWORD pid = 0;
                cls[0] = tit[0] = 0;
                GetClassNameA(w, cls, sizeof cls); GetWindowTextA(w, tit, sizeof tit);
                GetWindowRect(w, &r); GetWindowThreadProcessId(w, &pid);
                if (g_f) {
                    fprintf(g_f, "WIN %08lx pid=%lu vis=%d style=%08lx ex=%08lx rect=%ld,%ld,%ld,%ld class=%s title=%s\n",
                            (unsigned long)(ULONG_PTR)w, (unsigned long)pid, IsWindowVisible(w) ? 1 : 0,
                            (unsigned long)GetWindowLongA(w, GWL_STYLE), (unsigned long)GetWindowLongA(w, GWL_EXSTYLE),
                            (long)r.left, (long)r.top, (long)r.right, (long)r.bottom, cls, tit);
                    fflush(g_f);
                }
            }
            continue;
        }
        if (!strcmp(argv[i], "llx") && i + 2 < argc) {
            /* llx <dll> <flags hex>: the system's and REXCORE's LoadLibraryExA */
            typedef HMODULE (WINAPI *LLX)(LPCSTR, HANDLE, DWORD);
            HMODULE c = LoadLibraryA("REXCORE.DLL"), r1, r2;
            LLX rl = c ? (LLX)GetProcAddress(c, "LoadLibraryExA") : NULL;
            DWORD fl = strtoul(argv[i + 2], NULL, 16), e1, e2;
            SetLastError(0); r1 = LoadLibraryExA(argv[i + 1], NULL, fl); e1 = GetLastError();
            SetLastError(0); r2 = rl ? rl(argv[i + 1], NULL, fl) : NULL; e2 = GetLastError();
            say("LLX  %s system=%08lx err=%lu", argv[i + 1], (unsigned long)(ULONG_PTR)r1, e1);
            say(" rexcore%s=%08lx err=%lu\n", rl ? "" : "(none)", (unsigned long)(ULONG_PTR)r2, e2);
            i += 2;
            continue;
        }
        say("LOAD %s ... %lu%lu\n", argv[i], 0, 0);
        m = LoadLibraryA(argv[i]);
        if (!m) { say("FAIL %s err=%lu %lu\n", argv[i], GetLastError(), 0); continue; }
        idx = tls_index_of(m, &slot);
        say("OK   %s base=%08lx tls_index=%ld", argv[i], (unsigned long)(ULONG_PTR)m, (unsigned long)idx);
        say(" (slot %s%08lx) teb_tls=%08lx\n", "", slot, teb_tls());
    }
    say("DONE %s %lu %lu\n", "", 0, 0);
    if (g_f) fclose(g_f);
    return 0;
}
