/*
 * hitest.c - RetroExtender probe: does a handle made inheritable afterwards reach a child process?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * HITEST output-file [REXSHIM.DLL path]
 *
 * What Chromium's process launcher does: a section created NOT inheritable
 * is made inheritable with SetHandleInformation, the child is started with
 * bInheritHandles = TRUE and gets the handle's value on its command line.
 * The probe does the same with two sections - one flagged, one left alone -
 * and the child reports whether it could map each and what it read.
 * Expected: the flagged one arrives with its text, the other one does not.
 *
 * With a REXSHIM.DLL path the Set/GetHandleInformation of that DLL are used
 * (RetroExtender's, for hosts whose own are missing or stubs); without it
 * the host's own.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef BOOL (WINAPI *SHI)(HANDLE, DWORD, DWORD);
typedef BOOL (WINAPI *GHI)(HANDLE, LPDWORD);

static int child(const char *out, const char *h1s, const char *h2s)
{
    FILE *f = fopen(out, "w"); int i;
    const char *hs[2];
    hs[0] = h1s; hs[1] = h2s;
    if (!f) return 2;
    for (i = 0; i < 2; i++) {
        HANDLE h = (HANDLE)strtoul(hs[i], NULL, 16);
        char *p = (char *)MapViewOfFile(h, FILE_MAP_READ, 0, 0, 0);
        if (p) { fprintf(f, "child: handle %s mapped, text \"%.40s\"\n", hs[i], p); UnmapViewOfFile(p); }
        else fprintf(f, "child: handle %s NOT usable, error %lu\n", hs[i], (unsigned long)GetLastError());
    }
    fclose(f);
    return 0;
}

int main(int argc, char **argv)
{
    FILE *out; HMODULE m; SHI set; GHI get; HANDLE h[2]; char *p; int i;
    char self[MAX_PATH], cmd[2 * MAX_PATH + 64], tmp[MAX_PATH], line[200];
    STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD fl, code = 0; FILE *r;

    if (argc >= 5 && !strcmp(argv[1], "/child")) return child(argv[2], argv[3], argv[4]);
    if (argc < 2) { printf("HITEST output-file [REXSHIM.DLL path]\n"); return 2; }
    out = fopen(argv[1], "w");
    if (!out) return 2;
    fprintf(out, "HITEST  host GetVersion=0x%08lx\n", (unsigned long)GetVersion());
    m = LoadLibraryA(argc > 2 ? argv[2] : "KERNEL32.DLL");
    if (!m) { fprintf(out, "LoadLibrary(%s): FAILED, error %lu\n", argc > 2 ? argv[2] : "KERNEL32.DLL", (unsigned long)GetLastError()); fclose(out); return 1; }
    set = (SHI)GetProcAddress(m, "SetHandleInformation");
    get = (GHI)GetProcAddress(m, "GetHandleInformation");
    fprintf(out, "functions from %s: Set=%s Get=%s\n", argc > 2 ? argv[2] : "KERNEL32.DLL", set ? "yes" : "NO", get ? "yes" : "NO");
    if (!set || !get) { fclose(out); return 1; }

    for (i = 0; i < 2; i++) {
        h[i] = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, NULL);
        p = h[i] ? (char *)MapViewOfFile(h[i], FILE_MAP_WRITE, 0, 0, 0) : NULL;
        if (!p) { fprintf(out, "section %d: FAILED, error %lu\n", i, (unsigned long)GetLastError()); fclose(out); return 1; }
        strcpy(p, i ? "second section (not flagged)" : "first section (flagged inheritable)");
        UnmapViewOfFile(p);
    }
    /* each call first, its result and error printed afterwards (argument order is the compiler's) */
    {
        BOOL ok; DWORD e;
        fl = 99; SetLastError(0); ok = get(h[0], &fl); e = GetLastError();
        fprintf(out, "Get(first) before: ret=%d flags=%lu err=%lu\n", (int)ok, (unsigned long)fl, (unsigned long)e);
        SetLastError(0); ok = set(h[0], HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT); e = GetLastError();
        fprintf(out, "Set(first, INHERIT): ret=%d err=%lu  (handle value %08lx)\n", (int)ok, (unsigned long)e, (unsigned long)(ULONG_PTR)h[0]);
        fl = 99; SetLastError(0); ok = get(h[0], &fl); e = GetLastError();
        fprintf(out, "Get(first) after:  ret=%d flags=%lu err=%lu\n", (int)ok, (unsigned long)fl, (unsigned long)e);
        fl = 99; SetLastError(0); ok = get(h[1], &fl); e = GetLastError();
        fprintf(out, "Get(second):       ret=%d flags=%lu err=%lu\n", (int)ok, (unsigned long)fl, (unsigned long)e);
        p = (char *)MapViewOfFile(h[0], FILE_MAP_READ, 0, 0, 0);
        fprintf(out, "parent: first handle still maps: %s\n", p ? p : "NO");
        if (p) UnmapViewOfFile(p);
        SetLastError(0); ok = set(h[0], 2, 2); e = GetLastError();
        fprintf(out, "Set(first, PROTECT_FROM_CLOSE): ret=%d err=%lu\n", (int)ok, (unsigned long)e);
    }

    GetModuleFileNameA(NULL, self, sizeof self);
    /* the child's report: the output file's name with the extension .CHL (8.3 volumes: one dot only) */
    lstrcpyA(tmp, argv[1]);
    { int k = lstrlenA(tmp), d = k; while (d > 0 && tmp[d - 1] != '.' && tmp[d - 1] != '\\' && tmp[d - 1] != '/') d--;
      if (d > 0 && tmp[d - 1] == '.') tmp[d - 1] = 0; }
    lstrcatA(tmp, ".chl");
    DeleteFileA(tmp);
    wsprintfA(cmd, "\"%s\" /child \"%s\" %lx %lx", self, tmp, (unsigned long)(ULONG_PTR)h[0], (unsigned long)(ULONG_PTR)h[1]);
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (!CreateProcessA(self, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {     /* (NT 3.1 does not take a quoted program name from the command line) */
        fprintf(out, "CreateProcess: FAILED, error %lu\n", (unsigned long)GetLastError()); fclose(out); return 1;
    }
    WaitForSingleObject(pi.hProcess, 30000);
    GetExitCodeProcess(pi.hProcess, &code);
    fprintf(out, "child exit code %lu\n", (unsigned long)code);
    r = fopen(tmp, "r");
    if (!r) fprintf(out, "child wrote no report\n");
    else { while (fgets(line, sizeof line, r)) fputs(line, out); fclose(r); DeleteFileA(tmp); }
    fclose(out);
    return 0;
}
