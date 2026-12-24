p='/home/claude/wt/office/src/shim/shimapi95.c'; s=open(p,encoding='latin1').read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a[:80]); s=s.replace(a,b)
rep(''' * sys.c, src/kernel/rexk.c).''' if ''' * sys.c, src/kernel/rexk.c).''' in s else ''' * rexsys.c, src/kernel/rexk.c).  Windows NT 3.x knows no "\\??\\" in an image
 * path: "\\DosDevices\\" is given instead.
 */
''',''' * rexsys.c, src/kernel/rexk.c).  Windows NT 3.x knows no "\\??\\" in an image
 * path: "\\DosDevices\\" is given instead.
 *
 * A program that is a service (Office's Source Engine, an updater, a database)
 * is started by the service controller, not by a program of RetroExtender's:
 * it is prepared when its service is made or started, "REXLDR /PREP", and its
 * command line is given as this system takes it (svccmd95).
 */
''')
# the loader run in one place
a=s.index('static void prepsys95(const WCHAR *img)\n{'); b=s.index('/* NT 3.1 with RetroExtender\'s long names (shimapi90.c): the 8.3 path the')
s=s[:a]+'''/* REXLDR <verb> "<file>", waited for; its exit code */
static int runldr95(const char *verb, const char *file, DWORD *code)
{
    char ldr[MAX_PATH], cmd[2 * MAX_PATH + 24]; STARTUPINFOA si; PROCESS_INFORMATION pi;
    *code = 0xFFFFFFFFUL;
    if (!GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH) && !ldr_beside95(ldr)) return 0;     /* neither started by REXLDR nor a package with REXLDR beside REXSHIM */
    wsprintfA(cmd, "\\"%s\\" %s \\"%s\\"", ldr, verb, file);
    ZeroMemory(&si, sizeof si); si.cb = sizeof si;
    if (CreateProcessA(ldr, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 120000UL);
        GetExitCodeProcess(pi.hProcess, code);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    return 1;
}
static void prepsys95(const WCHAR *img)
{
    char f[MAX_PATH]; DWORD code, e = GetLastError();
    if (!old95() || !file_of95(img, f)) return;
    {
        char sb[MAX_PATH]; const char *sp = short95(f, sb);
        if (sp != f) lstrcpyA(f, sp);
    }
    if (!runldr95("/PREPSYS", f, &code)) { rexsh_trace("kernel driver not prepared (no REXLDR)", f, 0, 0); return; }
    rexsh_trace("kernel driver: REXLDR /PREPSYS", f, code, 0);
    if (code == 0) {                                  /* a second process id for REXK's calibration */
        HANDLE d = CreateFileA("\\\\\\\\.\\\\RexK", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (d != INVALID_HANDLE_VALUE) {
            DWORD pid = GetCurrentProcessId(), got = 0, out = 0;
            DeviceIoControl(d, 0x00222400UL /* IOCTL_REXK_CALIBRATE */, &pid, 4, &out, 4, &got, NULL);
            CloseHandle(d);
        }
    }
    SetLastError(e);
}

/* The command line of a service program: the program prepared, out (2 *
 * MAX_PATH) the line as this system's service controller takes it.  1: that is
 * another one than img.  NT 3.1's knows neither the long names of RetroExtender
 * nor a quoted program (measured: Office 2007's setup made the service
 * "C:\\Program Files\\Common Files\\Microsoft Shared\\Source Engine\\OSE.EXE",
 * StartService said ERROR_FILE_NOT_FOUND, and the next setup gave up there).
 * Programs of the Windows folder are the system's own business. */
static int svccmd95(const WCHAR *img, char *out)
{
    char raw[2 * MAX_PATH], x[2 * MAX_PATH], f[MAX_PATH + 4], sb[MAX_PATH], win[MAX_PATH]; const char *sp = NULL, *args; DWORD code; int i = 0, n, k, wl, v31 = nt3x95() && HIBYTE(LOWORD(GetVersion())) < 50;
    if (!img || !old95() || lstrlenW(img) >= 2 * MAX_PATH - 8 || !WideCharToMultiByte(CP_ACP, 0, img, -1, raw, sizeof raw, NULL, NULL)) return 0;
    if (raw[0] == '%' || raw[1] == '%') { n = (int)ExpandEnvironmentStringsA(raw, x, sizeof x); if (n > 0 && n < (int)sizeof x) lstrcpyA(raw, x); }
    while (raw[i] == ' ') i++;
    if (raw[i] == '"') {
        for (n = ++i; raw[n] && raw[n] != '"'; n++) ;
        if (n - i >= MAX_PATH) return 0;
        memcpy(f, raw + i, (size_t)(n - i)); f[n - i] = 0; args = raw[n] ? raw + n + 1 : raw + n;
        sp = short95(f, sb);
        if (GetFileAttributesA(sp) == 0xFFFFFFFFUL) sp = NULL;
    } else for (args = NULL, n = i; !sp; n++) {                  /* the first part of it that is a file, as CreateProcess looks for it */
        if (raw[n] && raw[n] != ' ') continue;
        if (n - i >= MAX_PATH) return 0;
        memcpy(f, raw + i, (size_t)(n - i)); f[n - i] = 0;
        for (k = 0; k < 2 && !sp; k++) {
            DWORD a; if (k) lstrcatA(f, ".exe");
            sp = short95(f, sb); a = GetFileAttributesA(sp);
            if (a == 0xFFFFFFFFUL || (a & FILE_ATTRIBUTE_DIRECTORY)) sp = NULL;
        }
        args = raw + n;
        if (!raw[n]) break;
    }
    if (!sp || sp[0] == 0 || sp[1] != ':') return 0;
    wl = (int)GetWindowsDirectoryA(win, MAX_PATH);
    if (wl > 0 && wl < MAX_PATH && lstrlenA(sp) > wl && sp[wl] == '\\\\' && !nicmpa95(sp, win, wl)) return 0;
    if (runldr95("/PREP", sp, &code)) rexsh_trace("service program: REXLDR /PREP", sp, code, 0);
    if (sp == f && !v31) return 0;                               /* a name the system knows; it takes quotes as well */
    if (lstrlenA(sp) + lstrlenA(args) >= 2 * MAX_PATH - 2) return 0;
    lstrcpyA(out, sp); lstrcatA(out, args);
    if (!lstrcmpA(out, raw)) return 0;
    rexsh_trace("service program: command line for this system", out, 0, 0);
    return 1;
}

'''+s[b:]
rep('''static const char *short95(const char *f, char *buf);
/* A REXSETUP package''','''static const char *short95(const char *f, char *buf);
static int nicmpa95(const char *a, const char *b, int n);
/* A REXSETUP package''')
# CreateService
rep('''    WCHAR nb[MAX_PATH + 16];
    SC_HANDLE h; int copied = 0;
    if (type & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER)) {
        prepsys95(img);
        if (drvcopy95(img, nb)) { img = nb; copied = 1; } else img = img95(img, nb);
    }
''','''    WCHAR nb[2 * MAX_PATH]; char cl[2 * MAX_PATH];
    SC_HANDLE h; int copied = 0;
    if (type & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER)) {
        prepsys95(img);
        if (drvcopy95(img, nb)) { img = nb; copied = 1; } else img = img95(img, nb);
    } else if (svccmd95(img, cl)) { MultiByteToWideChar(CP_ACP, 0, cl, -1, nb, 2 * MAX_PATH); img = nb; }
''')
rep('''    char ab[MAX_PATH + 16]; SC_HANDLE h; int copied = 0;
    if ((type & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER)) && img) {''','''    char ab[2 * MAX_PATH]; SC_HANDLE h; int copied = 0;
    if (!(type & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER)) && img) {
        WCHAR w[2 * MAX_PATH];
        if (MultiByteToWideChar(CP_ACP, 0, img, -1, w, 2 * MAX_PATH) && svccmd95(w, ab)) img = ab;
    } else if (img) {''')
# StartService
rep('''            if (drvcopy95(c->lpBinaryPathName, kb)) svckey95(c->lpBinaryPathName, kb, 1);
        }
    }
}
''','''            if (drvcopy95(c->lpBinaryPathName, kb)) svckey95(c->lpBinaryPathName, kb, 1);
        }
    } else if (need == 0 || need <= sizeof buf) {
        /* a service program made before RetroExtender looked after them, or whose
         * file came later: its key is corrected the same way */
        char cl[2 * MAX_PATH]; WCHAR w[2 * MAX_PATH];
        if ((c->dwServiceType & (SERVICE_WIN32_OWN_PROCESS | SERVICE_WIN32_SHARE_PROCESS)) && c->lpBinaryPathName && svccmd95(c->lpBinaryPathName, cl)) {
            MultiByteToWideChar(CP_ACP, 0, cl, -1, w, 2 * MAX_PATH); svckey95(c->lpBinaryPathName, w, 0);
        }
    }
}
''')
rep('rexsh_trace("kernel driver: service image path set", NULL, 0, 0);','rexsh_trace("service image path set", NULL, 0, 0);')
open(p,'w',encoding='latin1').write(s)
