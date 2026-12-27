/*
 * envtest.c - RetroExtender probe: what the system's GetEnvironmentStrings
 *             functions return
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * ENVTEST output-file [s|x [child-output-file]]
 *
 * For GetEnvironmentStrings, GetEnvironmentStringsA and GetEnvironmentStringsW
 * of KERNEL32 (those it exports): the first 48 bytes of the block as hex, so
 * that one sees whether it is ANSI or UTF-16.  With "s" also REXSHIM's
 * GetEnvironmentStringsW and GetEnvironmentStringsA: the number of strings
 * and whether REXTESTVAR (set by the probe before the call) is among them.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef void *(WINAPI *P_GE)(void);

static void hex(FILE *out, const char *what, const unsigned char *p)
{
    int i;
    fprintf(out, "%-26s", what);
    if (!p) { fprintf(out, "(null)\n"); return; }
    for (i = 0; i < 48; i++) fprintf(out, "%02x ", p[i]);
    fprintf(out, "\n");
}

int main(int argc, char **argv)
{
    FILE *out; HMODULE k32 = GetModuleHandleA("KERNEL32.DLL"), dll = NULL; P_GE f; char *p;
    static const char *const nm[] = { "GetEnvironmentStrings", "GetEnvironmentStringsA", "GetEnvironmentStringsW" };
    int i;
    if (argc < 2 || (out = fopen(argv[1], "w")) == NULL) return 2;
    if (argc > 2 && argv[2][0] == 'r') {           /* the child of the test below */
        char v[64]; DWORD n = GetEnvironmentVariableA("REXCHILD", v, sizeof v);
        fprintf(out, "child: REXCHILD %s%s\n", n ? "= " : "is not set", n ? v : "");
        n = GetEnvironmentVariableA("REXTESTVAR", v, sizeof v);
        fprintf(out, "child: REXTESTVAR %s%s\n", n ? "= " : "is not set", n ? v : "");
        fclose(out);
        return 0;
    }
    SetEnvironmentVariableA("REXTESTVAR", "present");
    fprintf(out, "ENVTEST version %08lx\n", GetVersion());
    for (i = 0; i < 3; i++) {
        f = (P_GE)GetProcAddress(k32, nm[i]);
        if (!f) { fprintf(out, "%-26snot exported by KERNEL32\n", nm[i]); continue; }
        hex(out, nm[i], (const unsigned char *)f());
    }
    if (argc > 2 && argv[2][0] == 's') {
        char m[MAX_PATH];
        GetModuleFileNameA(NULL, m, sizeof m); p = strrchr(m, '\\'); if (p) lstrcpyA(p + 1, "REXSHIM.DLL");
        dll = LoadLibraryA(m);
        fprintf(out, "REXSHIM %s\n", dll ? "loaded" : "not loaded");
        f = dll ? (P_GE)GetProcAddress(dll, "GetEnvironmentStringsW") : NULL;
        if (f) {
            const WCHAR *w = (const WCHAR *)f(); int n = 0, found = 0;
            static const WCHAR want[] = { 'R','E','X','T','E','S','T','V','A','R','=','p','r','e','s','e','n','t',0 };
            hex(out, "REXSHIM ...StringsW", (const unsigned char *)w);
            for (; w && *w; w += lstrlenW(w) + 1) { n++; if (!lstrcmpW(w, want)) found = 1; }
            fprintf(out, "REXSHIM ...StringsW: %d strings, REXTESTVAR %s\n", n, found ? "found" : "NOT found");
        }
        f = dll ? (P_GE)GetProcAddress(dll, "GetEnvironmentStringsA") : NULL;
        if (f) {
            const char *a = (const char *)f(); int n = 0, found = 0;
            hex(out, "REXSHIM ...StringsA", (const unsigned char *)a);
            for (; a && *a; a += lstrlenA(a) + 1) { n++; if (!lstrcmpA(a, "REXTESTVAR=present")) found = 1; }
            fprintf(out, "REXSHIM ...StringsA: %d strings, REXTESTVAR %s\n", n, found ? "found" : "NOT found");
        }
    }
    if (argc > 3) {
        /* ENVTEST out x child-out : start this program again with a UTF-16
         * environment block and CREATE_UNICODE_ENVIRONMENT; the child writes
         * what it finds to child-out.  (With "s" as argv[2] through REXSHIM's
         * CreateProcessW when it exports one.) */
        static WCHAR env[] = { 'R','E','X','C','H','I','L','D','=','u','n','i','c','o','d','e',0,
                               'S','y','s','t','e','m','R','o','o','t','=','C',':','\\','W','I','N','N','T','3','1',0, 0 };
        typedef BOOL (WINAPI *P_CPW)(LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION);
        P_CPW cp = dll ? (P_CPW)GetProcAddress(dll, "CreateProcessW") : NULL;
        char self[MAX_PATH], cmd[2 * MAX_PATH]; WCHAR wcmd[2 * MAX_PATH]; STARTUPINFOW si; PROCESS_INFORMATION pi; BOOL ok;
        if (!cp) cp = (P_CPW)GetProcAddress(k32, "CreateProcessW");
        GetModuleFileNameA(NULL, self, sizeof self);
        wsprintfA(cmd, "%s %s r", self, argv[3]);
        MultiByteToWideChar(CP_ACP, 0, cmd, -1, wcmd, 2 * MAX_PATH);
        memset(&si, 0, sizeof si); si.cb = sizeof si;
        ok = cp ? cp(NULL, wcmd, NULL, NULL, FALSE, 0x400 /* CREATE_UNICODE_ENVIRONMENT */, env, NULL, &si, &pi) : FALSE;
        fprintf(out, "CreateProcessW with a UTF-16 environment and CREATE_UNICODE_ENVIRONMENT: %s (error %lu)\n", ok ? "started" : "FAILED", ok ? 0 : GetLastError());
        if (ok) { WaitForSingleObject(pi.hProcess, 30000); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    }
    fprintf(out, "done\n");
    fclose(out);
    return 0;
}
