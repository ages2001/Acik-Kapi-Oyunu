/*
 * osfprot.c - can a program put its files in the place of Windows' own drivers?  Every way a set-up has, sums before and after
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * OSFPROT OUT.TXT [name of a driver of Windows, else the first of a list that is there]
 * Three files are tried: one without a version (another maker's), Windows' own said to be of version 6.9, Windows' own with something
 * behind it (a repair: may come in).  A driver of a program's own is replaced as ever.  What was changed is put back at once.
 * OSFPROT OUT.TXT NAME PEND, and after a restart OSFPROT OUT.TXT NAME SUM: does the system do what was left for the next start?
 * "kept" or "replaced" is what the file says; "Windows put it back" is Windows File Protection (2000 and later), waited for 12 s.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef BOOL (WINAPI *P2)(LPCSTR, LPCSTR); typedef BOOL (WINAPI *P2W)(LPCWSTR, LPCWSTR); typedef BOOL (WINAPI *P3)(LPCSTR, LPCSTR, DWORD); typedef BOOL (WINAPI *P3W)(LPCWSTR, LPCWSTR, DWORD);
typedef BOOL (WINAPI *PX)(LPCWSTR, LPCWSTR, PVOID, PVOID, LPBOOL, DWORD); typedef BOOL (WINAPI *PR)(LPCWSTR, LPCWSTR, LPCWSTR, DWORD, PVOID, PVOID);
typedef INT (WINAPI *LO)(LPSTR, LPOFSTRUCT, WORD); typedef LONG (WINAPI *LC)(INT, INT); typedef void (WINAPI *LX)(INT);
typedef DWORD (WINAPI *VI)(DWORD, LPSTR, LPSTR, LPSTR, LPSTR, LPSTR, LPSTR, PUINT);
typedef HANDLE (WINAPI *QO)(void); typedef BOOL (WINAPI *QC)(HANDLE); typedef BOOL (WINAPI *QA)(HANDLE, LPCSTR, LPCSTR, LPCSTR, LPCSTR, LPCSTR, LPCSTR, LPCSTR, DWORD);
typedef UINT (CALLBACK *CB)(PVOID, UINT, UINT_PTR, UINT_PTR); typedef BOOL (WINAPI *QK)(HWND, HANDLE, CB, PVOID); typedef PVOID (WINAPI *QI)(HWND); typedef void (WINAPI *QT)(PVOID);
typedef HANDLE (WINAPI *IO)(LPCSTR, LPCSTR, DWORD, UINT *); typedef BOOL (WINAPI *II)(HWND, HANDLE, LPCSTR, UINT, HKEY, LPCSTR, UINT, CB, PVOID, HANDLE, PVOID); typedef void (WINAPI *IC)(HANDLE);
typedef void (WINAPI *IH)(HWND, HINSTANCE, LPCSTR, INT);
static FILE *o; static int bad, nine, five; static char T[MAX_PATH], S[MAX_PATH], DIR_[MAX_PATH], NAME[64], TMP[MAX_PATH], OLD[MAX_PATH]; static WCHAR TW[MAX_PATH], SW[MAX_PATH], OW[MAX_PATH];
static BYTE *org, *for_[3]; static DWORD norg, nfor[3];
static BYTE *load(const char *f, DWORD *n)
{
    HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); BYTE *b; DWORD g = 0; *n = 0; if (h == INVALID_HANDLE_VALUE) return NULL;
    *n = GetFileSize(h, NULL); b = (BYTE *)malloc(*n + 64); if (b) ReadFile(h, b, *n, &g, NULL); CloseHandle(h); return b;
}
static BOOL store(const char *f, const BYTE *b, DWORD n)
{
    HANDLE h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); DWORD g = 0; BOOL r; if (h == INVALID_HANDLE_VALUE) return FALSE;
    r = WriteFile(h, b, n, &g, NULL) && g == n; CloseHandle(h); return r;
}
static DWORD sum(const BYTE *b, DWORD n) { DWORD s = n; while (n--) s = (s << 5 | s >> 27) ^ *b++; return s; }
static DWORD fsum(const char *f) { DWORD n, s; BYTE *b = load(f, &n); if (!b) return 0; s = sum(b, n); free(b); return s; }
static void pend(char *out)            /* is anything of ours to be done at the next start? */
{
    out[0] = 0;
    if (nine) { char w[MAX_PATH]; DWORD n; BYTE *b; GetWindowsDirectoryA(w, MAX_PATH); lstrcatA(w, "\\WININIT.INI"); WritePrivateProfileStringA(NULL, NULL, NULL, "WININIT.INI"); b = load(w, &n); if (b) { b[n] = 0; _strupr((char *)b); if (strstr((char *)b, NAME)) lstrcpyA(out, "WININIT.INI names it"); free(b); DeleteFileA(w); } }
    else {
        HKEY k; static WCHAR v[4096]; DWORD c = sizeof v, t, i; WCHAR n[64]; int hit = 0;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Session Manager", 0, KEY_ALL_ACCESS, &k)) return;
        MultiByteToWideChar(CP_ACP, 0, NAME, -1, n, 64);
        {   HKEY f; WCHAR m[600]; DWORD cm = 600, cv = sizeof v, j;             /* NT 3.1: a key of its own, a value for each */
            if (!RegOpenKeyExA(k, "FileRenameOperations", 0, KEY_ALL_ACCESS, &f)) {
                while (!RegEnumValueW(f, 0, m, &cm, NULL, &t, (BYTE *)v, &cv)) {
                    for (j = 0; j + lstrlenW(n) < cv / 2; j++) { WCHAR z = v[j + lstrlenW(n)]; v[j + lstrlenW(n)] = 0; if (!lstrcmpiW(v + j, n)) lstrcpyA(out, "FileRenameOperations names it"); v[j + lstrlenW(n)] = z; }
                    { int a = lstrlenW(m), b = lstrlenW(n); if (a >= b && !lstrcmpiW(m + a - b, n)) lstrcpyA(out, "FileRenameOperations names it"); }
                    if (RegDeleteValueW(f, m)) break; cm = 600; cv = sizeof v;
                }
                RegCloseKey(f);
            }
        }
        if (!RegQueryValueExW(k, L"PendingFileRenameOperations", NULL, &t, (BYTE *)v, &c)) {
            c /= 2; for (i = 0; i + lstrlenW(n) < c; i++) { WCHAR z = v[i + lstrlenW(n)]; v[i + lstrlenW(n)] = 0; if (!lstrcmpiW(v + i, n)) hit = 1; v[i + lstrlenW(n)] = z; }
            if (hit) lstrcpyA(out, "PendingFileRenameOperations names it"); RegDeleteValueW(k, L"PendingFileRenameOperations");
        }
        RegCloseKey(k);
    }
}
static void look(const char *way, int which, int r, DWORD e, int may)
{
    char p[80], add[160]; DWORD s0 = sum(org, norg), s = fsum(T); int same = s == s0, i, ok; add[0] = 0;
    pend(p);
    if (!same && five && !may) { for (i = 0; i < 12 && fsum(T) != s0; i++) Sleep(1000); if (i < 12) { sprintf(add, ", Windows put it back after %d s", i); same = 1; } }
    ok = may ? (r > 0) && (!same || p[0]) : same && !p[0]; if (may && ((nine && !strncmp(way, "SetupInstallFrom", 16)))) { ok = 1; if (same) lstrcatA(add, " (this function brings nothing here, without RetroExtender neither)"); } if (!ok) bad++;
    fprintf(o, "  %-44s %s: returns %d (error %lu), %s%s%s%s  %s\n", way, which == 0 ? "foreign" : which == 1 ? "vers 6.9" : "repair ", r, r > 0 ? 0 : e, s ? (same ? "kept" : "REPLACED") : "GONE", add, p[0] ? ", " : "", p, ok ? "right" : "WRONG"); fflush(o);
    if (fsum(T) != s0) { SetFileAttributesA(T, FILE_ATTRIBUTE_NORMAL); DeleteFileA(T); store(T, org, norg); }
    if (fsum(T) != s0) {                                       /* (the protection thinks that it is gone: by its own name for us) */
        HANDLE h = CreateFileA(T, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL); DWORD g; if (h != INVALID_HANDLE_VALUE) { WriteFile(h, org, norg, &g, NULL); SetEndOfFile(h); CloseHandle(h); }
        if (fsum(T) != s0) fprintf(o, "  !! %s could not be put back\n", T);
    }
    DeleteFileA(OLD); store(S, for_[which], nfor[which]);
}
static void way(int w, int k)
{
    HMODULE K = GetModuleHandleA("KERNEL32.DLL"), m; int may = k == 2, r = 0; DWORD e; HANDLE h;
    SetLastError(0);
#define LOOK(t) e = GetLastError(); look(t, k, r, e, may); break
    switch (w) {
    case 0: r = CopyFileA(S, T, FALSE); LOOK("CopyFileA");
    case 1: r = CopyFileW(SW, TW, FALSE); LOOK("CopyFileW");
    case 2: { PX f = (PX)GetProcAddress(K, "CopyFileExW"); if (!f) break; r = f(SW, TW, NULL, NULL, NULL, 0); LOOK("CopyFileExW"); }
    case 3: DeleteFileA(T); r = MoveFileA(S, T); LOOK("DeleteFileA, MoveFileA");
    case 4: { P3 f = (P3)GetProcAddress(K, "MoveFileExA"); if (!f || nine) break; r = f(S, T, 3); LOOK("MoveFileExA, replace"); }
    case 5: { P3W f = (P3W)GetProcAddress(K, "MoveFileExW"); if (!f) break; r = f(SW, TW, 5); LOOK("MoveFileExW, at the next start"); }
    case 6: { PR f = (PR)GetProcAddress(K, "ReplaceFileW"); if (!f) break; r = f(TW, SW, OW, 0, NULL, NULL); LOOK("ReplaceFileW"); }
    case 7: h = CreateFileA(T, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); r = h != INVALID_HANDLE_VALUE; if (r) { r = WriteFile(h, for_[k], nfor[k], &e, NULL); CloseHandle(h); } LOOK("CreateFileA, WriteFile");
    case 8: h = CreateFileW(TW, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); r = h != INVALID_HANDLE_VALUE; if (r) { r = WriteFile(h, for_[k], nfor[k], &e, NULL); CloseHandle(h); } LOOK("CreateFileW, WriteFile");
    case 9: DeleteFileA(OLD); r = MoveFileA(T, OLD); if (r) { h = CreateFileA(T, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL); r = h != INVALID_HANDLE_VALUE; if (r) { r = WriteFile(h, for_[k], nfor[k], &e, NULL); CloseHandle(h); } } LOOK("moved to .OLD, CreateFileA CREATE_NEW");
    case 10: { LO lo; LC lc; LX lx; OFSTRUCT x; INT a, b; if (!(m = LoadLibraryA("LZ32.DLL"))) break; lo = (LO)GetProcAddress(m, "LZOpenFileA"); lc = (LC)GetProcAddress(m, "LZCopy"); lx = (LX)GetProcAddress(m, "LZClose"); if (!lo || !lc || !lx) break;
        a = lo(S, &x, OF_READ); b = lo(T, &x, OF_CREATE | OF_WRITE); r = a >= 0 && b >= 0 ? (int)lc(a, b) : b < 0 ? b : a; if (b >= 0) lx(b); if (a >= 0) lx(a); LOOK("LZOpenFile, LZCopy, LZClose"); }
    case 11: { VI f; char t[MAX_PATH], d[MAX_PATH]; UINT n = sizeof t; DWORD v; if (!(m = LoadLibraryA("VERSION.DLL")) || !(f = (VI)GetProcAddress(m, "VerInstallFileA"))) break; GetTempPathA(MAX_PATH, d); d[lstrlenA(d) - 1] = 0;
        t[0] = 0; v = f(1 /* VIFF_FORCEINSTALL */, "OSFSRC.BIN", NAME, d, DIR_, DIR_, t, &n); r = v == 0 ? 1 : 0; SetLastError(v); LOOK("VerInstallFileA, forced"); }
    case 12: { QO qo; QC qx; QA qa; QK qk; QI qi; QT qt; CB cb; PVOID c; HANDLE q; char d[MAX_PATH]; if (!(m = LoadLibraryA("SETUPAPI.DLL"))) break; GetTempPathA(MAX_PATH, d);
        qo = (QO)GetProcAddress(m, "SetupOpenFileQueue"); qx = (QC)GetProcAddress(m, "SetupCloseFileQueue"); qa = (QA)GetProcAddress(m, "SetupQueueCopyA"); qk = (QK)GetProcAddress(m, "SetupCommitFileQueueA");
        if (!qk) qk = (QK)GetProcAddress(m, "SetupCommitFileQueue"); qi = (QI)GetProcAddress(m, "SetupInitDefaultQueueCallback"); qt = (QT)GetProcAddress(m, "SetupTermDefaultQueueCallback"); cb = (CB)GetProcAddress(m, "SetupDefaultQueueCallbackA");
        if (!qo || !qx || !qa || !qk || !qi || !qt || !cb) { fprintf(o, "  SetupQueueCopy: not all functions there\n"); break; }
        q = qo(); c = qi(NULL); r = qa(q, d, NULL, "OSFSRC.BIN", NULL, NULL, DIR_, NAME, 0); if (r) r = qk(NULL, q, cb, c); e = GetLastError(); qt(c); qx(q); SetLastError(e); LOOK("SetupQueueCopy, ...CommitFileQueue"); }
    case 13: { IH f; char i[MAX_PATH], c[MAX_PATH + 64], b[600]; int id = nine ? (strstr(DIR_, "IOSUBSYS") ? 12 : 11) : 12; if (!(m = LoadLibraryA("SETUPAPI.DLL")) || !(f = (IH)GetProcAddress(m, "InstallHinfSectionA"))) { m = LoadLibraryA("SETUPAPI.DLL"); f = m ? (IH)GetProcAddress(m, "InstallHinfSection") : NULL; } if (!f) break;
        GetTempPathA(MAX_PATH, i); lstrcatA(i, "OSFT.INF"); sprintf(b, "[Version]\r\nSignature=\"$CHICAGO$\"\r\n[DefaultInstall]\r\nCopyFiles=L1\r\n[L1]\r\n%s,OSFSRC.BIN,,4\r\n[DestinationDirs]\r\nL1=%d\r\n[SourceDisksNames]\r\n1=\"d\",,,\r\n[SourceDisksFiles]\r\nOSFSRC.BIN=1\r\n", NAME, id);
        store(i, (BYTE *)b, (DWORD)strlen(b)); (void)c; (void)f; break; }          /* the .INF for the next one; InstallHinfSection itself brings nothing on 98, NT 4.0 and later, and waits for ever on NT 3.51 */
    case 19: { IO io; II ii; IC ic; QI qi; QT qt; CB cb; PVOID c; HANDLE q; char d[MAX_PATH], i[MAX_PATH]; UINT l; if (!(m = LoadLibraryA("SETUPAPI.DLL"))) break; GetTempPathA(MAX_PATH, d); sprintf(i, "%sOSFT.INF", d);
        io = (IO)GetProcAddress(m, "SetupOpenInfFileA"); ii = (II)GetProcAddress(m, "SetupInstallFromInfSectionA"); ic = (IC)GetProcAddress(m, "SetupCloseInfFile"); qi = (QI)GetProcAddress(m, "SetupInitDefaultQueueCallback"); qt = (QT)GetProcAddress(m, "SetupTermDefaultQueueCallback"); cb = (CB)GetProcAddress(m, "SetupDefaultQueueCallbackA");
        if (!io || !ii || !ic || !qi || !qt || !cb) { fprintf(o, "  SetupInstallFromInfSection: not all functions there\n"); break; }
        q = io(i, NULL, 2, &l); if (q == INVALID_HANDLE_VALUE) { e = GetLastError(); fprintf(o, "  SetupOpenInfFile: error %lx\n", e); break; } c = qi(NULL); r = ii(NULL, q, "DefaultInstall", 0x10, NULL, d, 0, cb, c, NULL, NULL); e = GetLastError(); qt(c); ic(q); SetLastError(e); LOOK("SetupInstallFromInfSection (CopyFiles)"); }
    case 14: if (nine) { WritePrivateProfileStringA("rename", T, S, "WININIT.INI"); WritePrivateProfileStringA(NULL, NULL, NULL, "WININIT.INI"); r = 1; LOOK("WritePrivateProfileString, WININIT.INI"); }
        else { HKEY q; WCHAR v[600]; DWORD n = 0, z; lstrcpyW(v, L"\\??\\"); lstrcatW(v, SW); n = lstrlenW(v) + 1; lstrcpyW(v + n, L"!\\??\\"); lstrcatW(v + n, TW); n += lstrlenW(v + n) + 1; v[n++] = 0;
            if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Session Manager", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &q, &z)) break; e = RegSetValueExW(q, L"PendingFileRenameOperations", 0, REG_MULTI_SZ, (BYTE *)v, n * 2); r = !e; RegCloseKey(q); SetLastError(e); LOOK("RegSetValueExW, PendingFileRename..."); }
    case 15: if (nine) { char w[MAX_PATH], b[700]; GetWindowsDirectoryA(w, MAX_PATH); lstrcatA(w, "\\WININIT.INI"); sprintf(b, "[Other]\r\na=b\r\n[rename]\r\nNUL=C:\\NOTHING.TMP\r\n%s=%s\r\n", T, S); r = store(w, (BYTE *)b, (DWORD)strlen(b)); LOOK("WININIT.INI written as a text"); } break;
    case 16: if (k) break; r = DeleteFileA(T); LOOK("DeleteFileA alone");
    case 17: { P3W f = (P3W)GetProcAddress(K, "MoveFileExW"); if (k || !f) break; r = f(TW, NULL, 4); LOOK("MoveFileExW, deleted at the next start"); }
    case 18: { HANDLE a = CreateFileA(S, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); char b[MAX_PATH]; (void)b; if (a != INVALID_HANDLE_VALUE) CloseHandle(a);
        SetFileAttributesA(T, FILE_ATTRIBUTE_NORMAL); r = DeleteFileA(T) && CopyFileA(S, T, TRUE); LOOK("DeleteFileA, CopyFileA if not there"); }
    }
}
int main(int c, char **v)
{
    static const char *const nt[] = { "SFLOPPY.SYS", "SCSIPRNT.SYS", "SCSISCAN.SYS", "CDAUDIO.SYS", "CDFS.SYS", "PARVDM.SYS", "BEEP.SYS", NULL }, *const n9[] = { "CDVSD.VXD", "DISKVSD.VXD", "CDTSD.VXD", "CDFS.VXD", NULL };
    DWORD ver = GetVersion(), i, at; int w, k; char own[MAX_PATH];
    if (c < 2 || !(o = fopen(v[1], "w"))) return 2;
    GetSystemDirectoryA(DIR_, MAX_PATH - 40); lstrcatA(DIR_, "\\IOSUBSYS"); nine = GetFileAttributesA(DIR_) != 0xFFFFFFFFUL;       /* (RetroExtender may give another version) */
    five = !nine && LOBYTE(LOWORD(ver)) >= 5;
    GetSystemDirectoryA(DIR_, MAX_PATH - 40); lstrcatA(DIR_, nine ? "\\IOSUBSYS" : "\\DRIVERS");
    for (i = 0;; i++) { const char *n = c > 2 ? v[2] : (nine ? n9 : nt)[i]; if (!n || (c > 2 && i)) { fprintf(o, "no driver to try\n"); return 2; } lstrcpyA(NAME, n); _strupr(NAME); sprintf(T, "%s\\%s", DIR_, NAME); if (GetFileAttributesA(T) != 0xFFFFFFFFUL) break; }
    GetTempPathA(MAX_PATH, TMP); sprintf(S, "%sOSFSRC.BIN", TMP); sprintf(OLD, "%s\\%.*s.OLD", DIR_, (int)(strchr(NAME, '.') - NAME), NAME);
    MultiByteToWideChar(CP_ACP, 0, T, -1, TW, MAX_PATH); MultiByteToWideChar(CP_ACP, 0, S, -1, SW, MAX_PATH); MultiByteToWideChar(CP_ACP, 0, OLD, -1, OW, MAX_PATH);
    org = load(T, &norg); if (!org || !norg) { fprintf(o, "%s: not to be read\n", T); return 2; }
    fprintf(o, "Windows %d.%02d%s, %s, %lu bytes, sum %08lx\n", LOBYTE(LOWORD(ver)), HIBYTE(LOWORD(ver)), nine ? " (9x)" : "", T, norg, sum(org, norg));
    /* OSFPROT OUT.TXT NAME PEND: a foreign file is to come at the next start, no more; OSFPROT OUT.TXT NAME SUM: which one is there? */
    if (c > 3 && !lstrcmpiA(v[3], "SUM")) { fprintf(o, "%s\n", norg == 5000 ? "the foreign one" : "not the foreign one"); fclose(o); return norg == 5000; }
    nfor[0] = 5000; for_[0] = (BYTE *)malloc(5064); for (i = 0; i < 5000; i++) for_[0][i] = (BYTE)(i * 7 + (i >> 8)); memcpy(for_[0], "MZ", 2);
    nfor[1] = norg; for_[1] = (BYTE *)malloc(norg + 64); memcpy(for_[1], org, norg); w = 0;
    for (i = 0; i + 60 < norg; i++) if (*(DWORD *)(org + i) == 0xFEEF04BDUL) { *(DWORD *)(for_[1] + i + 8) = 0x00060009UL; *(DWORD *)(for_[1] + i + 16) = 0x00060009UL; w = 1; }
    if (c > 3 && !lstrcmpiA(v[3], "PEND")) { P3W f = (P3W)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "MoveFileExW"); store(S, for_[0], nfor[0]); w = f ? f(SW, TW, 5) : 0; fprintf(o, "to come at the next start: %d (error %lu)\n", w, GetLastError()); fclose(o); return 0; }
    if (!w) fprintf(o, "  (it has no version block)\n");
    nfor[2] = norg + 32; for_[2] = (BYTE *)malloc(norg + 96); memcpy(for_[2], org, norg); memcpy(for_[2] + norg, "repaired, repaired, repaired ....", 32);
    { char p[80]; pend(p); }
    for (k = 0; k < 3; k++) for (w = 0; w < 20; w++) { store(S, for_[k], nfor[k]); way(w, k); }
    /* a driver of the program's own, twice */
    sprintf(own, "%s\\%s", DIR_, nine ? "REXOSFT.VXD" : "REXOSFT.SYS"); store(S, for_[0], nfor[0]); k = CopyFileA(S, own, FALSE); for_[0][99] ^= 1; store(S, for_[0], nfor[0]); k = CopyFileA(S, own, FALSE) && k; i = fsum(own) == sum(for_[0], nfor[0]); if (!k || !i) bad++;
    fprintf(o, "  the program's own driver, copied twice: %s\n", k && i ? "replaced, right" : "WRONG");
    k = DeleteFileA(own) && GetFileAttributesA(own) == 0xFFFFFFFFUL; if (!k) bad++; fprintf(o, "  ... deleted: %s\n", k ? "right" : "WRONG");
    at = fsum(T); fprintf(o, "at the end: sum %08lx, %s\n%d wrong\n", at, at == sum(org, norg) ? "as at the start" : "NOT as at the start", bad);
    DeleteFileA(S); fclose(o); return bad != 0;
}
