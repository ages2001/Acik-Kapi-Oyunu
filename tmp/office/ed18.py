p='/home/claude/wt/office/src/shim/shimapi95.c'; s=open(p,encoding='latin1').read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a[:80]); s=s.replace(a,b)
# start95: drivers only, as before
rep('''    } else if (need == 0 || need <= sizeof buf) {
        /* a service program made before RetroExtender looked after them, or whose
         * file came later: its key is corrected the same way */
        char cl[2 * MAX_PATH]; WCHAR w[2 * MAX_PATH];
        if ((c->dwServiceType & (SERVICE_WIN32_OWN_PROCESS | SERVICE_WIN32_SHARE_PROCESS)) && c->lpBinaryPathName && svccmd95(c->lpBinaryPathName, cl)) {
            MultiByteToWideChar(CP_ACP, 0, cl, -1, w, 2 * MAX_PATH); svckey95(c->lpBinaryPathName, w, 0);
        }
    }
}
''','''    }
}

/* A service program whose service was made before RetroExtender looked after
 * them, or before its file was there: prepared, and its command line set right
 * in the service's key, when somebody opens the service to start it. */
#define W32SVC95 (SERVICE_WIN32_OWN_PROCESS | SERVICE_WIN32_SHARE_PROCESS)
static void svcfix95(const WCHAR *name)
{
    static WCHAR done[8][64]; static int nd; HKEY k; WCHAR key[300], v[2 * MAX_PATH], w[2 * MAX_PATH]; char cl[2 * MAX_PATH]; DWORD t, type = 0, n, e = GetLastError(); int i;
    if (!name || lstrlenW(name) >= 200) return;
    if (lstrlenW(name) < 64) { for (i = 0; i < 8; i++) if (!lstrcmpiW(done[i], name)) return; i = nd++ & 7; lstrcpyW(done[i], name); }   /* once in a process */
    lstrcpyW(key, L"SYSTEM\\\\CurrentControlSet\\\\Services\\\\"); lstrcatW(key, name);
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key, 0, KEY_READ | KEY_SET_VALUE, &k) == ERROR_SUCCESS) {
        n = sizeof type;
        if (RegQueryValueExW(k, L"Type", NULL, &t, (BYTE *)&type, &n) == ERROR_SUCCESS && (type & W32SVC95)) {
            n = sizeof v - sizeof(WCHAR);
            if (RegQueryValueExW(k, L"ImagePath", NULL, &t, (BYTE *)v, &n) == ERROR_SUCCESS) {
                v[n / sizeof(WCHAR)] = 0;
                if (svccmd95(v, cl) && MultiByteToWideChar(CP_ACP, 0, cl, -1, w, 2 * MAX_PATH))
                    RegSetValueExW(k, L"ImagePath", 0, REG_EXPAND_SZ, (const BYTE *)w, (DWORD)(lstrlenW(w) + 1) * sizeof(WCHAR));
            }
        }
        RegCloseKey(k);
    }
    SetLastError(e);
}
#define STARTS95(acc) (((acc) & (SERVICE_START | GENERIC_EXECUTE | GENERIC_ALL | MAXIMUM_ALLOWED)) != 0)
REXAPI SC_HANDLE WINAPI rex_OpenServiceW(SC_HANDLE m, LPCWSTR n, DWORD acc) { if (old95() && STARTS95(acc)) svcfix95(n); return OpenServiceW(m, n, acc); }
REXAPI SC_HANDLE WINAPI rex_OpenServiceA(SC_HANDLE m, LPCSTR n, DWORD acc)
{ WCHAR w[260]; if (old95() && STARTS95(acc) && n && MultiByteToWideChar(CP_ACP, 0, n, -1, w, 260)) svcfix95(w); return OpenServiceA(m, n, acc); }

/* ChangeServiceConfig on NT 3.1: the system's own ends the service controller
 * (measured by shimapi98.c: the call hung, SCREG.EXE wrote to address 0, every
 * later service call failed).  The values go into the service's key, where the
 * controller takes the program and its account from when it starts a service;
 * the way it starts and what it depends on count from the next start of
 * Windows.  The key is the one with this program and this name. */
static int v31_95(void) { return nt3x95() && HIBYTE(LOWORD(GetVersion())) < 50; }
static BOOL chgcfg95(SC_HANDLE s, DWORD type, DWORD start, DWORD err, LPCWSTR img, LPCWSTR grp, LPCWSTR dep, LPCWSTR user, LPCWSTR dn)
{
    BYTE buf[4096]; DWORD need = 0, i, n, t; QUERY_SERVICE_CONFIGW *c = (QUERY_SERVICE_CONFIGW *)buf; HKEY root, k = NULL; WCHAR key[260], v[2 * MAX_PATH], d[260];
    if (!QueryServiceConfigW(s, c, sizeof buf, &need)) return FALSE;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\\\CurrentControlSet\\\\Services", 0, KEY_READ, &root) != ERROR_SUCCESS) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    for (i = 0; RegEnumKeyW(root, i, key, 260) == ERROR_SUCCESS; i++) {
        if (RegOpenKeyExW(root, key, 0, KEY_READ | KEY_SET_VALUE, &k) != ERROR_SUCCESS) { k = NULL; continue; }
        n = sizeof v - sizeof(WCHAR); v[0] = 0; if (RegQueryValueExW(k, L"ImagePath", NULL, &t, (BYTE *)v, &n) == ERROR_SUCCESS) v[n / sizeof(WCHAR)] = 0;
        n = sizeof d - sizeof(WCHAR); d[0] = 0; if (RegQueryValueExW(k, L"DisplayName", NULL, &t, (BYTE *)d, &n) == ERROR_SUCCESS) d[n / sizeof(WCHAR)] = 0;
        if ((!c->lpBinaryPathName || !lstrcmpiW(v, c->lpBinaryPathName)) && (!c->lpDisplayName || !lstrcmpiW(key, c->lpDisplayName) || !lstrcmpiW(d, c->lpDisplayName))) break;
        RegCloseKey(k); k = NULL;
    }
    RegCloseKey(root);
    if (!k) { SetLastError(ERROR_SERVICE_DOES_NOT_EXIST); return FALSE; }
#define TXT95(name, ty, val) RegSetValueExW(k, name, 0, ty, (const BYTE *)(val), (DWORD)(lstrlenW(val) + 1) * sizeof(WCHAR))
    if (type != SERVICE_NO_CHANGE) RegSetValueExW(k, L"Type", 0, REG_DWORD, (const BYTE *)&type, 4);
    if (start != SERVICE_NO_CHANGE) RegSetValueExW(k, L"Start", 0, REG_DWORD, (const BYTE *)&start, 4);
    if (err != SERVICE_NO_CHANGE) RegSetValueExW(k, L"ErrorControl", 0, REG_DWORD, (const BYTE *)&err, 4);
    if (img) TXT95(L"ImagePath", REG_EXPAND_SZ, img);
    if (grp) TXT95(L"Group", REG_SZ, grp);
    if (user) TXT95(L"ObjectName", REG_SZ, user);
    if (dn) TXT95(L"DisplayName", REG_SZ, dn);
    if (dep) { for (n = 0; dep[n] || dep[n + 1]; n++) if (n > 4000) break; RegSetValueExW(k, L"DependOnService", 0, REG_MULTI_SZ, (const BYTE *)dep, (n + 2) * sizeof(WCHAR)); }
#undef TXT95
    RegCloseKey(k);
    rexsh_trace("ChangeServiceConfig: written into the service's key", NULL, start, 0);
    return TRUE;
}
REXAPI BOOL WINAPI rex_ChangeServiceConfigW(SC_HANDLE s, DWORD type, DWORD start, DWORD err, LPCWSTR img, LPCWSTR grp, LPDWORD tag, LPCWSTR dep, LPCWSTR user, LPCWSTR pw, LPCWSTR dn)
{
    char cl[2 * MAX_PATH]; WCHAR w[2 * MAX_PATH];
    if (img && !(type != SERVICE_NO_CHANGE && (type & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER))) && svccmd95(img, cl) && MultiByteToWideChar(CP_ACP, 0, cl, -1, w, 2 * MAX_PATH)) img = w;
    if (!v31_95()) return ChangeServiceConfigW(s, type, start, err, img, grp, tag, dep, user, pw, dn);
    if (pw && *pw) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }        /* (the account's password is the controller's secret) */
    if (tag) *tag = 0;
    return chgcfg95(s, type, start, err, img, grp, dep, user, dn);
}
static WCHAR *wide95(LPCSTR a, WCHAR *b, int cap) { return a && MultiByteToWideChar(CP_ACP, 0, a, -1, b, cap) ? b : NULL; }
REXAPI BOOL WINAPI rex_ChangeServiceConfigA(SC_HANDLE s, DWORD type, DWORD start, DWORD err, LPCSTR img, LPCSTR grp, LPDWORD tag, LPCSTR dep, LPCSTR user, LPCSTR pw, LPCSTR dn)
{
    WCHAR wi[2 * MAX_PATH], wg[260], wu[260], wn[260], wp[260], wd[1024]; const WCHAR *d = NULL;
    if (dep) { int n; for (n = 0; dep[n] || dep[n + 1]; n++) if (n > 1000) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; } if (MultiByteToWideChar(CP_ACP, 0, dep, n + 2, wd, 1024)) d = wd; }
    return rex_ChangeServiceConfigW(s, type, start, err, wide95(img, wi, 2 * MAX_PATH), wide95(grp, wg, 260), tag, d, wide95(user, wu, 260), wide95(pw, wp, 260), wide95(dn, wn, 260));
}
''')
rep('''           !rexl_ncmp(name, "StartServiceW") || !rexl_ncmp(name, "StartServiceA") || !rexl_ncmp(name, "NtLoadDriver") || !rexl_ncmp(name, "NtUnloadDriver") ||
''','''           !rexl_ncmp(name, "StartServiceW") || !rexl_ncmp(name, "StartServiceA") || !rexl_ncmp(name, "NtLoadDriver") || !rexl_ncmp(name, "NtUnloadDriver") ||
           !rexl_ncmp(name, "OpenServiceW") || !rexl_ncmp(name, "OpenServiceA") || (v31_95() && (!rexl_ncmp(name, "ChangeServiceConfigW") || !rexl_ncmp(name, "ChangeServiceConfigA"))) ||
''')
open(p,'w',encoding='latin1').write(s)
R='/home/claude/wt/office/'
p=R+'src/shim/exports.txt'; s=open(p,encoding='latin1').read()
if '\nOpenServiceW ' not in s:
    i=s.index('# shimapi188.c: window properties named by a global atom')
    s=s[:i]+'# shimapi95.c: programs as services\n'+''.join('%-40s rex_%s\n'%(n,n) for n in ('OpenServiceW','OpenServiceA','ChangeServiceConfigW','ChangeServiceConfigA'))+s[i:]
    open(p,'w',encoding='latin1').write(s)
p=R+'include/rexapis.h'; s=open(p,encoding='latin1').read()
if '"OpenServiceW"' not in s:
    s=s.replace('    "CreateServiceW", "CreateServiceA", "StartServiceW", "StartServiceA",','    "CreateServiceW", "CreateServiceA", "StartServiceW", "StartServiceA", "OpenServiceW", "OpenServiceA", "ChangeServiceConfigW", "ChangeServiceConfigA",',1)
    open(p,'w',encoding='latin1').write(s)
