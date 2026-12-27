/*
 * rexpdata.h - REXCORE: HKEY_PERFORMANCE_DATA with the counters of RexLibrary
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * What src/common/rexperf.h took from the system's programs is added here for
 * the programs of RetroExtender: the libraries are opened as ADVAPI32 does it
 * (Open once, with the list of Linkage\Export; Collect for every question),
 * prepared like every DLL a program loads, and their objects put behind the
 * system's.  A library that fails or crashes is not asked again.
 */
#ifndef REXPDATA_H
#define REXPDATA_H
typedef DWORD (WINAPI *RPD_OPEN)(LPWSTR); typedef DWORD (WINAPI *RPD_COLLECT)(LPWSTR, LPVOID *, LPDWORD, LPDWORD);
typedef struct { WCHAR sig[4]; DWORD little, ver, rev, total, head, objects, def; } RPD_BLOCK;      /* PERF_DATA_BLOCK's beginning */
static RPD_COLLECT g_rpd[64]; static int g_nrpd = -1;
static int rpd_text(HKEY k, const char *n, char *o, DWORD cap)
{
    DWORD t = 0, c = cap - 1;
    if (RegQueryValueExA(k, n, NULL, &t, (BYTE *)o, &c) != ERROR_SUCCESS || (t != REG_SZ && t != REG_EXPAND_SZ)) return 0;
    o[c] = 0;
    return o[0] != 0;
}
static DWORD rpd_open1(RPD_OPEN f, LPWSTR a)
{
#ifdef __WATCOMC__
    DWORD r = ERROR_INVALID_FUNCTION;
    __try { r = f(a); } __except (EXCEPTION_EXECUTE_HANDLER) { r = ERROR_INVALID_FUNCTION; }
    return r;
#else
    return f(a);
#endif
}
static DWORD rpd_collect1(RPD_COLLECT f, LPWSTR a, LPVOID *p, LPDWORD n, LPDWORD o)
{
#ifdef __WATCOMC__
    DWORD r = ERROR_INVALID_FUNCTION;
    __try { r = f(a, p, n, o); } __except (EXCEPTION_EXECUTE_HANDLER) { r = ERROR_INVALID_FUNCTION; }
    return r;
#else
    return f(a, p, n, o);
#endif
}
static void rpd_open(void)
{
    HKEY root, k, l; char n[200], key[300], lib[MAX_PATH], fo[80], fc[80]; DWORD i; static WCHAR ex[4096];
    g_nrpd = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services", 0, KEY_READ, &root) != ERROR_SUCCESS) return;
    for (i = 0; g_nrpd < 64 && RegEnumKeyA(root, i, n, sizeof n) == ERROR_SUCCESS; i++) {
        wsprintfA(key, "%s\\Performance", n);
        if (RegOpenKeyExA(root, key, 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
        if (rpd_text(k, REXPF_VALUE, lib, sizeof lib) && rpd_text(k, "Open", fo, sizeof fo) && rpd_text(k, "Collect", fc, sizeof fc)) {
            HMODULE m = rexc_LoadLibraryA(lib); RPD_OPEN o = m ? (RPD_OPEN)rexc_GetProcAddress(m, fo) : NULL; RPD_COLLECT c = m ? (RPD_COLLECT)rexc_GetProcAddress(m, fc) : NULL; DWORD r = ERROR_PROC_NOT_FOUND;
            if (o && c) {
                DWORD t, cb = sizeof ex - 2 * sizeof(WCHAR); LPWSTR a = NULL;
                wsprintfA(key, "%s\\Linkage", n); ex[0] = 0;
                if (RegOpenKeyExA(root, key, 0, KEY_READ, &l) == ERROR_SUCCESS) {
                    static REX_RQV q; if (!q) q = (REX_RQV)adv_fn("RegQueryValueExW", 1);
                    if (q && q(l, L"Export", NULL, &t, (BYTE *)ex, &cb) == ERROR_SUCCESS && ex[0]) { ex[cb / sizeof(WCHAR)] = 0; a = ex; }
                    RegCloseKey(l);
                }
                r = rpd_open1(o, a);
                if (r == ERROR_SUCCESS) g_rpd[g_nrpd++] = c;
            }
            rexc_trace("performance data: library", lib, r, (DWORD)(ULONG_PTR)m);
        }
        RegCloseKey(k);
    }
    RegCloseKey(root);
}
/* name: what was asked for ("Global", "230 232"); d: cap bytes, the system's answer is there.  The registry function's answer */
static LONG rpd_add(const WCHAR *name, LPBYTE d, LPDWORD cb, DWORD cap)
{
    RPD_BLOCK *b = (RPD_BLOCK *)d; int i; DWORD v = GetVersion(); WCHAR nm[512];
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 5 || !d || !cb || cap < sizeof *b || b->sig[0] != 'P' || b->sig[1] != 'E' || b->total > cap) return ERROR_SUCCESS;
    if (g_nrpd < 0) rpd_open();
    for (i = 0; name && name[i] && i < 511; i++) nm[i] = name[i];
    nm[i] = 0;
    for (i = 0; i < g_nrpd; i++) {
        LPVOID p = d + b->total; DWORD n = cap - b->total, left = n, o = 0, r;
        if (!g_rpd[i]) continue;
        r = rpd_collect1(g_rpd[i], nm, &p, &n, &o);
        if (r == ERROR_MORE_DATA) return ERROR_MORE_DATA;
        if (r != ERROR_SUCCESS || n > left) { rexc_trace("performance data: a library failed", "", r, n); g_rpd[i] = NULL; continue; }
        b->total += n; b->objects += o;
    }
    *cb = b->total;
    return ERROR_SUCCESS;
}
#endif
