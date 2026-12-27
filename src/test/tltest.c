/*
 * tltest.c - RetroExtender probe: the process / thread / module lists (Toolhelp)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * TLTEST output-file [REXSHIM.DLL path]
 *
 * Part 1 (Windows NT only): what ntdll's NtQuerySystemInformation gives for
 * class 5 (the process list) - the raw bytes of this process's entry and of
 * a child's, with the values to look for (process ids, thread ids, thread
 * priorities).  Windows NT 3.1 ... 4.0 have no Toolhelp; RetroExtender's is
 * built on this call, and its record layout is not documented for the old
 * versions - this is where it was read from.
 *
 * Part 3: the PSAPI functions (process ids, modules, names, memory counters)
 * for this process and the child, from PSAPI.DLL or REXSHIM's K32* forms.
 *
 * Part 2: CreateToolhelp32Snapshot / Process32First / Thread32First /
 * Module32First from KERNEL32 or, with a REXSHIM.DLL path, from that DLL:
 * is this process in the list with its name and thread count, is the child
 * there with this process as its parent, are both threads of this process
 * there, are the program and KERNEL32 in the module list.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { DWORD dwSize, cntUsage, th32ProcessID; ULONG_PTR th32DefaultHeapID; DWORD th32ModuleID,
                 cntThreads, th32ParentProcessID; LONG pcPriClassBase; DWORD dwFlags; char szExeFile[MAX_PATH]; } PE32;
typedef struct { DWORD dwSize, cntUsage, th32ProcessID; ULONG_PTR th32DefaultHeapID; DWORD th32ModuleID,
                 cntThreads, th32ParentProcessID; LONG pcPriClassBase; DWORD dwFlags; WCHAR szExeFile[MAX_PATH]; } PE32W;
typedef struct { DWORD dwSize, cntUsage, th32ThreadID, th32OwnerProcessID; LONG tpBasePri, tpDeltaPri; DWORD dwFlags; } TE32;
typedef struct { DWORD dwSize, th32ModuleID, th32ProcessID, GlblcntUsage, ProccntUsage; BYTE *modBaseAddr;
                 DWORD modBaseSize; HMODULE hModule; char szModule[256]; char szExePath[MAX_PATH]; } ME32;

static DWORD WINAPI waiter(LPVOID p) { WaitForSingleObject((HANDLE)p, INFINITE); return 0; }

static void hexdump(FILE *out, const BYTE *p, DWORD n)
{
    DWORD i;
    for (i = 0; i < n; i += 4) {
        if (!(i & 31)) fprintf(out, "%s  +%03lx:", i ? "\n" : "", (unsigned long)i);
        fprintf(out, " %08lx", (unsigned long)*(const DWORD *)(p + i));
    }
    fprintf(out, "\n");
}

static void raw(FILE *out, DWORD childpid, DWORD tid2)
{
    typedef LONG (WINAPI *NQSI)(ULONG, PVOID, ULONG, PULONG);
    HMODULE nt = GetModuleHandleA("NTDLL.DLL");
    NQSI q = nt ? (NQSI)GetProcAddress(nt, "NtQuerySystemInformation") : NULL;
    BYTE *buf = NULL; ULONG size = 0x8000, ret = 0; LONG st = -1; DWORD off, n = 0, self = GetCurrentProcessId();
    fprintf(out, "--- raw: NtQuerySystemInformation(5) ---\n");
    if (!q) { fprintf(out, "ntdll has no NtQuerySystemInformation\n"); return; }
    for (;;) {
        buf = (BYTE *)malloc(size);
        if (!buf) return;
        ret = 0; st = q(5, buf, size, &ret);
        if (st != (LONG)0xC0000004L) break;
        free(buf); size *= 2;
        if (size > 0x400000) { fprintf(out, "buffer above 4 MB still too small\n"); return; }
    }
    fprintf(out, "status %08lx, buffer %lu, returned length %lu\n", (unsigned long)st, (unsigned long)size, (unsigned long)ret);
    if (st < 0) { free(buf); return; }
    fprintf(out, "look for: own pid %08lx, own thread %08lx, second thread %08lx (priority set to HIGHEST), child pid %08lx\n",
            (unsigned long)self, (unsigned long)GetCurrentThreadId(), (unsigned long)tid2, (unsigned long)childpid);
    for (off = 0; ; ) {
        DWORD next = *(DWORD *)(buf + off), len = next ? next : (ret > off ? ret - off : 0), i; int mine = 0, child = 0;
        n++;
        for (i = 0; i + 8 <= len && i < 0x200; i += 4) {
            if (*(DWORD *)(buf + off + i) == self && i < 0x100) mine = 1;
            if (*(DWORD *)(buf + off + i) == childpid && i < 0x100) child = 1;
        }
        /* the entry of this process: the one that holds the pair (own pid, own thread id) */
        if (mine) {
            int pair = 0;
            for (i = 0; i + 8 <= len; i += 4)
                if (*(DWORD *)(buf + off + i) == self && *(DWORD *)(buf + off + i + 4) == GetCurrentThreadId()) pair = 1;
            if (pair) { fprintf(out, "entry %lu at +%lx, length %lx: THIS PROCESS\n", (unsigned long)n, (unsigned long)off, (unsigned long)len); hexdump(out, buf + off, len > 0x180 ? 0x180 : len); }
            else if (child) { fprintf(out, "entry %lu at +%lx, length %lx: holds both pids (the child)\n", (unsigned long)n, (unsigned long)off, (unsigned long)len); hexdump(out, buf + off, len > 0x100 ? 0x100 : len); }
        } else if (child) { fprintf(out, "entry %lu at +%lx, length %lx: holds the child pid\n", (unsigned long)n, (unsigned long)off, (unsigned long)len); hexdump(out, buf + off, len > 0x100 ? 0x100 : len); }
        if (n <= 2) { fprintf(out, "entry %lu at +%lx, length %lx (one of the first two)\n", (unsigned long)n, (unsigned long)off, (unsigned long)len); hexdump(out, buf + off, len > 0xC0 ? 0xC0 : len); }
        if (!next) break;
        off += next;
        if (off >= ret || off >= size) { fprintf(out, "chain leaves the buffer at entry %lu\n", (unsigned long)n); break; }
    }
    fprintf(out, "%lu entries; buffer address %08lx\n", (unsigned long)n, (unsigned long)(ULONG_PTR)buf);
    free(buf);
    /* the same call the way Firefox makes it: 512 KB, the length variable also receives the returned length */
    {
        static const ULONG sizes[] = { 512u * 1024u, 256u * 1024u, 128u * 1024u, 65536u, 65532u, 0x10000u - 0x1000u };
        int k;
        for (k = 0; k < (int)(sizeof sizes / sizeof sizes[0]); k++) {
            ULONG len = sizes[k]; BYTE *b = (BYTE *)VirtualAlloc(NULL, len, MEM_COMMIT, PAGE_READWRITE);
            if (!b) { fprintf(out, "VirtualAlloc(%lu) failed\n", (unsigned long)len); continue; }
            st = q(5, b, len, &len);
            fprintf(out, "buffer of %lu bytes (length variable = return variable): status %08lx, returned %lu\n",
                    (unsigned long)sizes[k], (unsigned long)st, (unsigned long)len);
            VirtualFree(b, 0, MEM_RELEASE);
        }
    }
}

/* what NtQueryInformationProcess(ProcessBasicInformation) says about the child: is its parent in there? */
static void rawpbi(FILE *out, HANDLE child)
{
    typedef LONG (WINAPI *NQIP)(HANDLE, ULONG, PVOID, ULONG, PULONG);
    HMODULE nt = GetModuleHandleA("NTDLL.DLL");
    NQIP q = nt ? (NQIP)GetProcAddress(nt, "NtQueryInformationProcess") : NULL;
    DWORD pbi[8]; ULONG ret; LONG st; int size;
    if (!q || !child) return;
    for (size = 24; size >= 16; size -= 4) {
        memset(pbi, 0xEE, sizeof pbi); ret = 0;
        st = q(child, 0, pbi, (ULONG)size, &ret);
        fprintf(out, "NtQueryInformationProcess(child, basic, %d bytes): status %08lx, length %lu: %08lx %08lx %08lx %08lx %08lx %08lx\n", size,
                (unsigned long)st, (unsigned long)ret, (unsigned long)pbi[0], (unsigned long)pbi[1], (unsigned long)pbi[2],
                (unsigned long)pbi[3], (unsigned long)pbi[4], (unsigned long)pbi[5]);
        if (st >= 0) break;
    }
}

int main(int argc, char **argv)
{
    FILE *out; HMODULE m; HANDLE ev, th, snap; DWORD tid2 = 0, self = GetCurrentProcessId();
    char me[MAX_PATH], cmd[2 * MAX_PATH + 32], evname[64]; const char *dll, *base;
    STARTUPINFOA si; PROCESS_INFORMATION pi;
    typedef HANDLE (WINAPI *CTS)(DWORD, DWORD);
    typedef BOOL (WINAPI *PF)(HANDLE, PE32 *); typedef BOOL (WINAPI *PFW)(HANDLE, PE32W *);
    typedef BOOL (WINAPI *TF)(HANDLE, TE32 *); typedef BOOL (WINAPI *MF)(HANDLE, ME32 *);
    CTS cts; PF pf, pn; PFW pfw, pnw; TF tf, tn; MF mf, mn;

    if (argc >= 3 && !strcmp(argv[1], "/child")) {          /* the child: wait until the parent is done */
        HANDLE e = OpenEventA(SYNCHRONIZE, FALSE, argv[2]);
        if (e) WaitForSingleObject(e, 60000);
        return 0;
    }
    if (argc < 2) { printf("TLTEST output-file [REXSHIM.DLL path]\n"); return 2; }
    out = fopen(argv[1], "w");
    if (!out) return 2;
    fprintf(out, "TLTEST  host GetVersion=0x%08lx  pid %lu (0x%lx)  tid %lu (0x%lx)\n", (unsigned long)GetVersion(),
            (unsigned long)self, (unsigned long)self, (unsigned long)GetCurrentThreadId(), (unsigned long)GetCurrentThreadId());

    wsprintfA(evname, "TLTEST-%08lx", (unsigned long)self);
    ev = CreateEventA(NULL, TRUE, FALSE, evname);
    th = CreateThread(NULL, 0, waiter, (LPVOID)ev, 0, &tid2);
    if (th) SetThreadPriority(th, THREAD_PRIORITY_HIGHEST);
    GetModuleFileNameA(NULL, me, sizeof me);
    for (base = me + lstrlenA(me); base > me && base[-1] != '\\'; base--) ;
    wsprintfA(cmd, "\"%s\" /child %s", me, evname);
    memset(&si, 0, sizeof si); si.cb = sizeof si; memset(&pi, 0, sizeof pi);
    if (!CreateProcessA(me, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
        fprintf(out, "CreateProcess (child): FAILED, error %lu\n", (unsigned long)GetLastError());
    Sleep(1500);
    fprintf(out, "second thread %lu (0x%lx), child pid %lu (0x%lx)\n", (unsigned long)tid2, (unsigned long)tid2,
            (unsigned long)pi.dwProcessId, (unsigned long)pi.dwProcessId);

    if (!(GetVersion() & 0x80000000UL)) { raw(out, pi.dwProcessId, tid2); rawpbi(out, pi.hProcess); }

    dll = argc > 2 ? argv[2] : "KERNEL32.DLL";
    fprintf(out, "--- Toolhelp from %s ---\n", dll);
    m = LoadLibraryA(dll);
    if (!m) fprintf(out, "LoadLibrary: FAILED, error %lu\n", (unsigned long)GetLastError());
    else {
        /* the ids as that DLL gives them (REXSHIM shows a program ids of the NT kind on Windows 9x) */
        if (argc > 2) {
            typedef DWORD (WINAPI *GCP)(void); typedef DWORD (WINAPI *GPI)(HANDLE);
            GCP gcp = (GCP)GetProcAddress(m, "GetCurrentProcessId"); GPI gpi = (GPI)GetProcAddress(m, "GetProcessId");
            if (gcp) self = gcp();
            if (gpi && pi.hProcess) pi.dwProcessId = gpi(pi.hProcess);
            fprintf(out, "ids from this DLL: this process %lu (0x%lx), child %lu (0x%lx)\n", (unsigned long)self, (unsigned long)self,
                    (unsigned long)pi.dwProcessId, (unsigned long)pi.dwProcessId);
        }
        cts = (CTS)GetProcAddress(m, "CreateToolhelp32Snapshot");
        pf = (PF)GetProcAddress(m, "Process32First"); pn = (PF)GetProcAddress(m, "Process32Next");
        pfw = (PFW)GetProcAddress(m, "Process32FirstW"); pnw = (PFW)GetProcAddress(m, "Process32NextW");
        tf = (TF)GetProcAddress(m, "Thread32First"); tn = (TF)GetProcAddress(m, "Thread32Next");
        mf = (MF)GetProcAddress(m, "Module32First"); mn = (MF)GetProcAddress(m, "Module32Next");
        fprintf(out, "functions: Snapshot=%s Process32First=%s Process32FirstW=%s Thread32First=%s Module32First=%s\n",
                cts ? "yes" : "NO", pf && pn ? "yes" : "NO", pfw && pnw ? "yes" : "NO", tf && tn ? "yes" : "NO", mf && mn ? "yes" : "NO");
        if (cts) {
            SetLastError(0);
            snap = cts(2 | 4, 0);                               /* TH32CS_SNAPPROCESS | TH32CS_SNAPTHREAD */
            fprintf(out, "snapshot (processes, threads): %s, error %lu\n", snap != INVALID_HANDLE_VALUE ? "ok" : "FAILED", (unsigned long)GetLastError());
            if (snap != INVALID_HANDLE_VALUE) {
                if (pf && pn) {
                    PE32 pe; int n = 0, sawme = 0, sawchild = 0; BOOL ok;
                    pe.dwSize = sizeof pe;
                    for (ok = pf(snap, &pe); ok; ok = pn(snap, &pe)) {
                        n++;
                        if (pe.th32ProcessID == self) { sawme = 1; fprintf(out, "  this process: name \"%s\" threads %lu parent %lu base priority %ld\n", pe.szExeFile, (unsigned long)pe.cntThreads, (unsigned long)pe.th32ParentProcessID, (long)pe.pcPriClassBase); }
                        if (pi.dwProcessId && pe.th32ProcessID == pi.dwProcessId) { sawchild = 1; fprintf(out, "  the child: name \"%s\" threads %lu parent %lu (%s)\n", pe.szExeFile, (unsigned long)pe.cntThreads, (unsigned long)pe.th32ParentProcessID, pe.th32ParentProcessID == self ? "this process: right" : pe.th32ParentProcessID ? "WRONG" : "none given"); }
                        pe.dwSize = sizeof pe;
                    }
                    fprintf(out, "Process32First/Next: %d processes, last error %lu; this process %s, child %s\n", n, (unsigned long)GetLastError(), sawme ? "found" : "MISSING", sawchild ? "found" : "MISSING");
                }
                if (pfw && pnw) {
                    PE32W pe; int n = 0, sawme = 0; BOOL ok; char nm[MAX_PATH];
                    pe.dwSize = sizeof pe; nm[0] = 0;
                    for (ok = pfw(snap, &pe); ok; ok = pnw(snap, &pe)) {
                        n++;
                        if (pe.th32ProcessID == self) { sawme = 1; WideCharToMultiByte(CP_ACP, 0, pe.szExeFile, -1, nm, sizeof nm, NULL, NULL); }
                        pe.dwSize = sizeof pe;
                    }
                    fprintf(out, "Process32FirstW/NextW: %d processes; this process %s, name \"%s\" (%s)\n", n, sawme ? "found" : "MISSING", nm, !lstrcmpiA(nm, base) ? "right" : "WRONG");
                }
                if (tf && tn) {
                    TE32 te; int n = 0, mine = 0, saw1 = 0, saw2 = 0, childs = 0; BOOL ok; LONG p1 = -99, p2 = -99;
                    te.dwSize = sizeof te;
                    for (ok = tf(snap, &te); ok; ok = tn(snap, &te)) {
                        n++;
                        if (te.th32OwnerProcessID == self) {
                            mine++;
                            if (te.th32ThreadID == GetCurrentThreadId()) { saw1 = 1; p1 = te.tpBasePri; }
                            if (te.th32ThreadID == tid2) { saw2 = 1; p2 = te.tpBasePri; }
                        }
                        if (pi.dwProcessId && te.th32OwnerProcessID == pi.dwProcessId) childs++;
                        te.dwSize = sizeof te;
                    }
                    fprintf(out, "Thread32First/Next: %d threads, last error %lu; of this process %d (main %s, base priority %ld; second %s, base priority %ld - HIGHEST, so 2 above), of the child %d\n",
                            n, (unsigned long)GetLastError(), mine, saw1 ? "found" : "MISSING", (long)p1, saw2 ? "found" : "MISSING", (long)p2, childs);
                }
                fprintf(out, "CloseHandle(snapshot): %s\n", CloseHandle(snap) ? "ok" : "FAILED");
            }
            SetLastError(0);
            snap = cts(8, 0);                                   /* TH32CS_SNAPMODULE, this process */
            fprintf(out, "snapshot (modules of this process): %s, error %lu\n", snap != INVALID_HANDLE_VALUE ? "ok" : "FAILED", (unsigned long)GetLastError());
            if (snap != INVALID_HANDLE_VALUE) {
                if (mf && mn) {
                    ME32 me32; int n = 0, sawexe = 0, sawk32 = 0; BOOL ok; HMODULE k32 = GetModuleHandleA("KERNEL32.DLL"), exe = GetModuleHandleA(NULL);
                    me32.dwSize = sizeof me32;
                    for (ok = mf(snap, &me32); ok; ok = mn(snap, &me32)) {
                        n++;
                        if (me32.hModule == exe) { sawexe = 1; fprintf(out, "  program: \"%s\" base %08lx size %lx path \"%s\"\n", me32.szModule, (unsigned long)(ULONG_PTR)me32.modBaseAddr, (unsigned long)me32.modBaseSize, me32.szExePath); }
                        if (me32.hModule == k32) { sawk32 = 1; fprintf(out, "  KERNEL32: \"%s\" base %08lx size %lx path \"%s\"\n", me32.szModule, (unsigned long)(ULONG_PTR)me32.modBaseAddr, (unsigned long)me32.modBaseSize, me32.szExePath); }
                        me32.dwSize = sizeof me32;
                    }
                    fprintf(out, "Module32First/Next: %d modules, last error %lu; program %s, KERNEL32 %s\n", n, (unsigned long)GetLastError(), sawexe ? "found" : "MISSING", sawk32 ? "found" : "MISSING");
                }
                CloseHandle(snap);
            }
            if (pi.dwProcessId) {
                SetLastError(0);
                snap = cts(8, pi.dwProcessId);                  /* modules of the child */
                fprintf(out, "snapshot (modules of the child): %s, error %lu\n", snap != INVALID_HANDLE_VALUE ? "ok" : "FAILED", (unsigned long)GetLastError());
                if (snap != INVALID_HANDLE_VALUE) {
                    if (mf && mn) {
                        ME32 me32; int n = 0, sawexe = 0; BOOL ok;
                        me32.dwSize = sizeof me32;
                        for (ok = mf(snap, &me32); ok; ok = mn(snap, &me32)) {
                            n++;
                            if (!lstrcmpiA(me32.szModule, base)) { sawexe = 1; fprintf(out, "  child program: \"%s\" base %08lx size %lx path \"%s\"\n", me32.szModule, (unsigned long)(ULONG_PTR)me32.modBaseAddr, (unsigned long)me32.modBaseSize, me32.szExePath); }
                            me32.dwSize = sizeof me32;
                        }
                        fprintf(out, "Module32First/Next (child): %d modules; program %s\n", n, sawexe ? "found" : "MISSING");
                    }
                    CloseHandle(snap);
                }
            }
        }
    }
    /* Part 3: PSAPI - from PSAPI.DLL, or the K32* functions of the REXSHIM.DLL given */
    {
        typedef BOOL (WINAPI *EP)(DWORD *, DWORD, DWORD *); typedef BOOL (WINAPI *EPM)(HANDLE, HMODULE *, DWORD, DWORD *);
        typedef DWORD (WINAPI *MFN)(HANDLE, HMODULE, LPSTR, DWORD); typedef BOOL (WINAPI *MI)(HANDLE, HMODULE, LPVOID, DWORD);
        typedef BOOL (WINAPI *PMI)(HANDLE, DWORD *, DWORD); typedef DWORD (WINAPI *MAP)(HANDLE, LPVOID, LPSTR, DWORD);
        typedef DWORD (WINAPI *IMG)(HANDLE, LPSTR, DWORD); typedef BOOL (WINAPI *PERF)(DWORD *, DWORD);
        const char *pfx = argc > 2 ? "K32" : ""; char nm[64]; HMODULE ps = argc > 2 ? m : LoadLibraryA("PSAPI.DLL");
        EP ep; EPM epm; MFN mfn, mbn; MI mi; PMI pmi; MAP map; IMG img; PERF perf; HANDLE procs[2]; int k;
        fprintf(out, "--- PSAPI from %s ---\n", argc > 2 ? argv[2] : "PSAPI.DLL");
        if (!ps) fprintf(out, "no PSAPI.DLL on this system\n");
        else {
#define GP(T, n) (wsprintfA(nm, "%s%s", pfx, n), (T)GetProcAddress(ps, nm))
            ep = GP(EP, "EnumProcesses"); epm = GP(EPM, "EnumProcessModules"); mfn = GP(MFN, "GetModuleFileNameExA");
            mbn = GP(MFN, "GetModuleBaseNameA"); mi = GP(MI, "GetModuleInformation"); pmi = GP(PMI, "GetProcessMemoryInfo");
            map = GP(MAP, "GetMappedFileNameA"); img = GP(IMG, "GetProcessImageFileNameA"); perf = GP(PERF, "GetPerformanceInfo");
            if (ep) {
                DWORD ids[512], got = 0, i; int sawme = 0, sawchild = 0; BOOL ok = ep(ids, sizeof ids, &got);
                for (i = 0; ok && i < got / 4; i++) { if (ids[i] == self) sawme = 1; if (ids[i] == pi.dwProcessId) sawchild = 1; }
                fprintf(out, "EnumProcesses: %s, %lu ids; this process %s, child %s\n", ok ? "ok" : "FAILED", (unsigned long)(got / 4), sawme ? "found" : "MISSING", sawchild ? "found" : "MISSING");
            }
            procs[0] = GetCurrentProcess(); procs[1] = pi.hProcess;
            for (k = 0; k < 2; k++) {
                HMODULE mods[256]; DWORD need = 0, mem[11], info[3]; char path[MAX_PATH], base2[MAX_PATH]; BOOL ok; DWORD e;
                const char *who = k ? "child" : "this process";
                if (!procs[k]) continue;
                if (epm) { SetLastError(0); ok = epm(procs[k], mods, sizeof mods, &need); e = GetLastError();
                    fprintf(out, "%s: EnumProcessModules %s (error %lu), %lu modules, first %08lx\n", who, ok ? "ok" : "FAILED", (unsigned long)e, (unsigned long)(need / sizeof(HMODULE)), ok ? (unsigned long)(ULONG_PTR)mods[0] : 0UL); }
                path[0] = base2[0] = 0;
                if (mfn) { DWORD r = mfn(procs[k], NULL, path, sizeof path); fprintf(out, "%s: GetModuleFileNameEx(NULL) = %lu \"%s\"\n", who, (unsigned long)r, path); }
                if (mbn) { DWORD r = mbn(procs[k], NULL, base2, sizeof base2); fprintf(out, "%s: GetModuleBaseName(NULL) = %lu \"%s\"\n", who, (unsigned long)r, base2); }
                if (mi) { memset(info, 0, sizeof info); ok = mi(procs[k], NULL, info, sizeof info);
                    fprintf(out, "%s: GetModuleInformation(NULL) %s: base %08lx size %lx entry %08lx\n", who, ok ? "ok" : "FAILED", (unsigned long)info[0], (unsigned long)info[1], (unsigned long)info[2]); }
                if (pmi) { memset(mem, 0xEE, sizeof mem); SetLastError(0); ok = pmi(procs[k], mem, 44); e = GetLastError();
                    fprintf(out, "%s: GetProcessMemoryInfo(44 bytes) %s (error %lu): cb %lu faults %lu peak ws %lu ws %lu paged pool %lu nonpaged %lu pagefile %lu peak %lu private %lu\n", who, ok ? "ok" : "FAILED",
                            (unsigned long)e, (unsigned long)mem[0], (unsigned long)mem[1], (unsigned long)mem[2], (unsigned long)mem[3], (unsigned long)mem[5], (unsigned long)mem[7], (unsigned long)mem[8], (unsigned long)mem[9], (unsigned long)mem[10]); }
                if (img) { path[0] = 0; SetLastError(0); { DWORD r = img(procs[k], path, sizeof path); fprintf(out, "%s: GetProcessImageFileName = %lu \"%s\" (error %lu)\n", who, (unsigned long)r, path, (unsigned long)GetLastError()); } }
            }
            if (map) { char path[MAX_PATH]; DWORD r; path[0] = 0; r = map(GetCurrentProcess(), (LPVOID)(ULONG_PTR)main, path, sizeof path); fprintf(out, "GetMappedFileName(address of main) = %lu \"%s\"\n", (unsigned long)r, path); }
            if (perf) { DWORD pinf[14]; BOOL ok; memset(pinf, 0, sizeof pinf); ok = perf(pinf, sizeof pinf);
                fprintf(out, "GetPerformanceInfo %s: page size %lu, physical pages %lu, handles %lu, processes %lu, threads %lu\n", ok ? "ok" : "FAILED", (unsigned long)pinf[10], (unsigned long)pinf[4], (unsigned long)pinf[11], (unsigned long)pinf[12], (unsigned long)pinf[13]); }
#undef GP
        }
    }
    SetEvent(ev);
    if (th) { WaitForSingleObject(th, 5000); CloseHandle(th); }
    if (pi.hProcess) { WaitForSingleObject(pi.hProcess, 5000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
    fclose(out);
    return 0;
}
