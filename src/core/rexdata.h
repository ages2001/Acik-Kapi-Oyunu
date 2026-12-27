/*
 * rexdata.h - REXCORE: DLLs loaded as data files on a system that cannot do
 *             it, and what a load that failed leaves in the process
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Part of rexcore.c.
 *
 * LOAD_LIBRARY_AS_DATAFILE came with Windows NT 3.51.  Windows NT 3.1 looks
 * at the first flag only (read from its KERNEL32) and loads the DLL like any
 * other: its imports are searched for, its DllMain runs - or the load fails
 * on a function the system does not have.  Here the file's headers and its
 * resources are laid out in memory as in a loaded image, which is all that
 * FindResource, LoadString, LoadIcon and the like need; nothing of it runs,
 * the loader does not know of it.  DLLs of 64-bit Windows and those marked
 * for a newer Windows work, too.  NT 3.1 finds nothing in a resource
 * with several languages (rexpe.c, rexpe_one_language): each keeps the one
 * this user would see.
 */
#define DATA_MAX 96
static BYTE *g_data[DATA_MAX]; static int g_datan; static CRITICAL_SECTION g_datacs; static long g_datast;

/* NT 3.51 and later answer with a handle whose lowest bits say "data" */
static int data_own(void)
{
    static int own = -1; DWORD v = GetVersion();
    if (own >= 0) return own;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return own = 0;
    if (HIBYTE(LOWORD(v)) >= 50) {
        HMODULE (WINAPI *ll)(LPCSTR, HANDLE, DWORD) = (HMODULE (WINAPI *)(LPCSTR, HANDLE, DWORD))GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryExA");
        char n[MAX_PATH]; UINT k = GetSystemDirectoryA(n, MAX_PATH - 16); HMODULE m = NULL;
        if (ll && k && k < MAX_PATH - 16) { lstrcpyA(n + k, "\\VERSION.DLL"); m = ll(n, NULL, 2); }
        if (m) { own = ((ULONG_PTR)m & 3) == 0; FreeLibrary(m); return own; }
    }
    return own = 1;
}
#define DW_(p) (*(const DWORD *)(p))
#define WD_(p) (*(const WORD *)(p))
static void data_onelang(BYTE *r, DWORD n)                  /* r: the resource directory, n: what is there behind it */
{
    DWORD i, j, k, nt, nn, lang = GetUserDefaultLangID();
#define RN_(o) ((DWORD)WD_(r + (o) + 12) + WD_(r + (o) + 14))
#define RE_(o, q) ((DWORD *)(r + (o) + 16 + 8 * (q)))
    if (n < 16) return;
    for (i = 0, nt = RN_(0); i < nt && 16 + 8 * (i + 1) <= n; i++) {
        DWORD to = RE_(0, i)[1];
        if (!(to & 0x80000000UL) || (to &= 0x7FFFFFFFUL) > n - 16) continue;
        for (j = 0, nn = RN_(to); j < nn && to + 16 + 8 * (j + 1) <= n; j++) {
            DWORD lo = RE_(to, j)[1], cnt, pick = 0, rank = 9;
            if (!(lo & 0x80000000UL) || (lo &= 0x7FFFFFFFUL) > n - 16) continue;
            cnt = RN_(lo);
            if (cnt < 2 || lo + 16 + 8 * cnt > n) continue;
            for (k = 0; k < cnt; k++) {
                DWORD id = RE_(lo, k)[0], q = id == lang ? 0 : (id & 0x3FF) == (lang & 0x3FF) ? 1 : id == 0x409 ? 2 : id == 0 ? 3 : (id & 0x3FF) == 9 ? 4 : 5;
                if (q < rank) { rank = q; pick = k; }
            }
            RE_(lo, 0)[0] = RE_(lo, pick)[0]; RE_(lo, 0)[1] = RE_(lo, pick)[1];
            *(WORD *)(r + lo + 12) = 0; *(WORD *)(r + lo + 14) = 1;
        }
    }
#undef RN_
#undef RE_
}
/* the file a name means: as the system looks for it, and on NT 3.1's FAT by its
 * short name (measured: "C:\Program Files\...\TRANSLAT\ESEN\MSB1ESEN.DLL"
 * was not found, its type library not registered, and the setup of Office 2007
 * took back all it had installed; .NET's mscoree.tlb in Framework\v2.0.50727,
 * which OLEAUT32 reads this way) */
static int data_path_w(LPCWSTR name, WCHAR *full)
{
    char a[MAX_PATH], sh[MAX_PATH * 2]; WCHAR *fp;
    if (SearchPathW(NULL, name, L".dll", MAX_PATH, full, &fp)) return 1;
    return WideCharToMultiByte(CP_ACP, 0, name, -1, a, MAX_PATH, NULL, NULL) && (has_dir_a(a) ? lfn_a(a, sh) : lfn_search_a(a, sh)) &&
           GetFileAttributesA(sh) != 0xFFFFFFFFUL && MultiByteToWideChar(CP_ACP, 0, sh, -1, full, MAX_PATH);
}
static HMODULE data_load_w(LPCWSTR name)
{
    WCHAR full[MAX_PATH]; HANDLE f, m; const BYTE *v = NULL, *s; BYTE *b = NULL; DWORD n, pe, opt, dd, soi, soh, ns, i, rr = 0, rs = 0, e = ERROR_BAD_EXE_FORMAT; int k, ok = 0;
    if (!data_path_w(name, full)) { SetLastError(ERROR_FILE_NOT_FOUND); return NULL; }
    f = CreateFileW(full, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) f = CreateFileW(full, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    n = GetFileSize(f, NULL);
    if (!n) e = ERROR_FILE_INVALID;                          /* (what mapping an empty file says) */
    m = n != 0xFFFFFFFFUL && n > 0x100 ? CreateFileMappingA(f, NULL, PAGE_READONLY, 0, 0, NULL) : NULL;
    if (m) v = (const BYTE *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0);
    if (v && v[0] == 'M' && v[1] == 'Z' && (pe = DW_(v + 0x3C)) < n - 0x100 && !memcmp(v + pe, "PE\0\0", 4)) {
        opt = pe + 24; dd = opt + (WD_(v + opt) == 0x20B ? 112 : 96);
        soi = DW_(v + opt + 56); soh = DW_(v + opt + 60); ns = WD_(v + pe + 6); s = v + opt + WD_(v + pe + 20);
        if (dd + 24 <= n && (DWORD)(s - v) + 40 * ns <= n && ns <= 96 && soi >= 0x200 && soi < 0x30000000UL) {
            if (DW_(v + dd - 4) > 2) { rr = DW_(v + dd + 16); rs = DW_(v + dd + 20); }
            if (soh > n) soh = n;
            if (soh > soi) soh = soi;
            b = (BYTE *)VirtualAlloc(NULL, soi, MEM_RESERVE, PAGE_READWRITE); ok = b && VirtualAlloc(b, soh, MEM_COMMIT, PAGE_READWRITE) != NULL;
            if (ok) memcpy(b, v, soh);
            for (i = 0; ok && i < ns; i++, s += 40) {
                DWORD va = DW_(s + 12), vs = DW_(s + 8), rz = DW_(s + 16), rp = DW_(s + 20), all;
                if (rp >= n) rz = 0; else if (rz > n - rp) rz = n - rp;
                all = vs > rz ? vs : rz;
                if (va >= soi || !all) continue;
                if (all > soi - va) all = soi - va;
                if (rz > all) rz = all;
                /* (a small file whole, of a large one the part with the resources) */
                if (n > 0x200000UL && !(rr >= va && rr < va + all) && !(rs && va >= rr && va < rr + rs)) continue;
                if (!VirtualAlloc(b + va, all, MEM_COMMIT, PAGE_READWRITE)) { ok = 0; break; }
                memcpy(b + va, v + rp, rz);
                if (rr >= va && rr < va + all) data_onelang(b + rr, va + all - rr);
            }
            if (ok && WD_(b + opt) == 0x20B) {              /* the directories where a 32-bit system looks for them */
                memmove(b + opt + 92, b + opt + 108, 4 + 16 * 8); *(WORD *)(b + opt) = 0x10B;
            }
            if (!ok) e = ERROR_NOT_ENOUGH_MEMORY;
        }
    }
    if (v) UnmapViewOfFile((LPVOID)v);
    if (m) CloseHandle(m);
    CloseHandle(f);
    if (ok) {
        rexl_cs_once(&g_datast, &g_datacs); EnterCriticalSection(&g_datacs);
        for (k = 0; k < DATA_MAX && g_data[k]; k++) ;
        if (k < DATA_MAX) { g_data[k] = b; if (k >= g_datan) g_datan = k + 1; } else { ok = 0; e = ERROR_NOT_ENOUGH_MEMORY; }
        LeaveCriticalSection(&g_datacs);
    }
    if (!ok) { if (b) VirtualFree(b, 0, MEM_RELEASE); SetLastError(e); return NULL; }
    return (HMODULE)b;
}
static int data_free(HMODULE m)                              /* 1: it was one of these */
{
    int k, hit = 0;
    if (!g_datan || !m) return 0;
    rexl_cs_once(&g_datast, &g_datacs); EnterCriticalSection(&g_datacs);
    for (k = 0; k < g_datan; k++) if (g_data[k] == (BYTE *)m) { g_data[k] = NULL; hit = 1; break; }
    LeaveCriticalSection(&g_datacs);
    if (hit) VirtualFree((LPVOID)m, 0, MEM_RELEASE);
    return hit;
}

/* ---- after a load that failed ----------------------------------------------
 * When a DLL imports a function that is not there, Windows NT 3.1's loader
 * raises an exception out of the middle of its work; KERNEL32 turns it into
 * "procedure not found".  The DLL stays in the process and in the loader's
 * lists, without its imports and never initialised (measured), and so do the
 * DLLs loaded for it:
 *   - the next LoadLibrary finds it by name and answers with it;
 *   - every thread that starts or ends calls its DllMain.  Office 2007's setup
 *     ended that way, without a word: the call comes before the thread's own
 *     exception handler is there, so CSRSS removes the process (exit code 128).
 * What the load added and nobody holds (reference count 0) is taken out of
 * the lists, unmapped and its section closed (the file could not be replaced
 * otherwise), as the loader does for its other errors.  The list entries (read
 * from NTDLL of build 528): three lists, base +18h, entry point +1Ch, section
 * +20h, names +24h and +2Ch, flags +34h, reference count +38h, hash list +3Ch. */
#if defined(_WIN64)
static void *ldr_mark(void) { return NULL; }
static void ldr_sweep(void *mark) { (void)mark; }
#else
typedef struct LNK_ { struct LNK_ *f, *b; } LNK;
static LNK *ldr_list(void)                                   /* the lists' head in the PEB's loader data, or NULL: another system */
{
    static int on = -1; DWORD_PTR pbi[6]; static BYTE *peb; BYTE *l;
    typedef LONG (WINAPI *P_QIP)(HANDLE, int, PVOID, ULONG, ULONG *);
    if (on < 0) {
        DWORD v = GetVersion();
        P_QIP q = !(v & 0x80000000UL) && LOWORD(v) == 0x0A03 ? (P_QIP)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryInformationProcess") : NULL;       /* 3.10 */
        on = 0;
        if (q && q((HANDLE)(LONG_PTR)-1, 0, pbi, sizeof pbi, NULL) >= 0) { peb = (BYTE *)pbi[1]; on = peb != NULL; }
    }
    if (on <= 0) return NULL;
    l = *(BYTE **)(peb + 0x0C);
    return l ? (LNK *)(l + 0x0C) : NULL;
}
static void *ldr_mark(void) { LNK *h = ldr_list(); return h ? h->b : NULL; }          /* the last module of now */
static void lnk_out(LNK *e) { if (e->f && e->b) { e->b->f = e->f; e->f->b = e->b; } }
static void ldr_sweep(void *mark)
{
    static LONG (WINAPI *lock)(void), (WINAPI *unlock)(void), (WINAPI *unmap)(HANDLE, PVOID); static int seen;
    LNK *h = ldr_list(), *e, *nx, *i; DWORD err = GetLastError();
    if (!h || !mark) return;
    if (!seen) {
        HMODULE nt = GetModuleHandleA("NTDLL.DLL");
        lock = (LONG (WINAPI *)(void))GetProcAddress(nt, "NtWaitForProcessMutant"); unlock = (LONG (WINAPI *)(void))GetProcAddress(nt, "NtReleaseProcessMutant");
        unmap = (LONG (WINAPI *)(HANDLE, PVOID))GetProcAddress(nt, "NtUnmapViewOfSection"); seen = 1;
    }
    if (!lock || !unlock || !unmap) return;
    lock();                                                  /* (the loader's: nobody else is loading now) */
    for (e = h->f; e != h && e != (LNK *)mark; e = e->f) ;
    if (e != h) for (e = e->f; e != h; e = nx) {
        BYTE *t = (BYTE *)e, *base = *(BYTE **)(t + 0x18); WCHAR *nm = *(WCHAR **)(t + 0x30); char a[64]; int k;
        nx = e->f;
        if (*(SHORT *)(t + 0x38) != 0 || !base) continue;
        for (k = 0; nm && nm[k] && k < 63; k++) a[k] = (char)nm[k];
        a[k] = 0;
        lnk_out(e); lnk_out((LNK *)(t + 8));
        for (i = h[2].f; i != &h[2]; i = i->f) if (i == (LNK *)(t + 0x10)) { lnk_out(i); break; }                  /* (only if it got that far) */
        lnk_out((LNK *)(t + 0x3C));
        k = (int)unmap((HANDLE)(LONG_PTR)-1, base);
        if (*(HANDLE *)(t + 0x20)) CloseHandle(*(HANDLE *)(t + 0x20));
        rexc_trace("left by a load that failed, taken out", a, (DWORD)(ULONG_PTR)base, (DWORD)k);
    }
    unlock();
    SetLastError(err);
}
#endif
