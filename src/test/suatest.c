/*
 * suatest.c - SETUPAPI beyond INF reading: cabinets, file queues, disk
 *             space, an installation section (shimapi112.c / 113.c)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   SUATEST [CABINET [FOLDER]]      report on standard output and in SUATEST.TXT
 *
 * Everything is found with GetProcAddress, as a program that runs on systems
 * without SETUPAPI.DLL does; the answers under Windows (or Wine) are the
 * reference.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef UINT (CALLBACK *CB)(PVOID, UINT, UINT_PTR, UINT_PTR);
typedef struct { LPCSTR name; DWORD size, err; WORD date, time, attr; CHAR target[MAX_PATH]; } FCI;
typedef struct { LPCSTR cab, file, disk; WORD set, num; } CINFO;
typedef struct { LPCSTR target, source; UINT err; DWORD fl; } FPATHS;

static FILE *out; static int bad, good; static char dir[MAX_PATH];
static void say(const char *f, ...)
{
    char b[600]; va_list a; va_start(a, f); vsprintf(b, f, a); va_end(a);
    printf("%s\n", b); if (out) { fprintf(out, "%s\n", b); fflush(out); }
}
static void chk(const char *w, int ok) { if (ok) good++; else bad++; say("%s %s (error %lu)", ok ? "ok  " : "BAD ", w, ok ? 0 : GetLastError()); }

static int nfile, nextr;
static UINT CALLBACK cabcb(PVOID c, UINT n, UINT_PTR a, UINT_PTR b)
{
    (void)c;
    if (n == 0x10) { CINFO *i = (CINFO *)a; say("  cabinet %s set %u number %u disk '%s'", i->file ? i->file : "-", i->set, i->num, i->disk ? i->disk : ""); return 0; }
    if (n == 0x11) {
        FCI *i = (FCI *)a; const char *p = i->name, *q;
        nfile++;
        for (q = p; *q; q++) if (*q == '\\' || *q == '/') p = q + 1;
        if (nfile <= 5) say("  file %s %lu bytes, %u.%u.%u", i->name, i->size, (i->date >> 9) + 1980, (i->date >> 5) & 15, i->date & 31);
        if (nfile > 5 || !dir[0]) return 2;                          /* FILEOP_SKIP */
        wsprintfA(i->target, "%s\\CAB%d.TMP", dir, nfile);
        return 1;                                                    /* FILEOP_DOIT */
    }
    if (n == 0x13) { FPATHS *f = (FPATHS *)a; HANDLE h; DWORD s = 0;
        h = CreateFileA(f->target, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) { s = GetFileSize(h, NULL); CloseHandle(h); }
        nextr++; if (nextr <= 5) say("  extracted %s, %lu bytes, error %u", f->target, s, f->err);
        (void)b; return 0; }
    return 0;
}
static int wr(const char *f, const char *t) { FILE *h = fopen(f, "wb"); if (!h) return 0; fwrite(t, 1, strlen(t), h); fclose(h); return 1; }
static int rdcmp(const char *f, const char *t) { char b[600]; size_t n; FILE *h = fopen(f, "rb"); if (!h) return 0; n = fread(b, 1, sizeof b - 1, h); fclose(h); b[n] = 0; return !strcmp(b, t); }

int main(int argc, char **argv)
{
    HMODULE m = LoadLibraryA("SETUPAPI.DLL"); char a[MAX_PATH], b[MAX_PATH], inf[MAX_PATH], t[MAX_PATH]; UINT er = 0; void *q, *ds, *ctx, *hi; HKEY k;
    out = fopen("SUATEST.TXT", "w");
    say("SETUPAPI %s", m ? "loaded" : "NOT LOADED"); if (!m) return 1;
    if (!GetTempPathA(MAX_PATH - 20, dir)) lstrcpyA(dir, "C:\\"); lstrcatA(dir, "SUATEST"); CreateDirectoryA(dir, NULL);
#define F(ret, name, args) ret (WINAPI *p##name) args = (ret (WINAPI *) args)GetProcAddress(m, #name)
    {
        F(BOOL, SetupIterateCabinetA, (LPCSTR, DWORD, CB, PVOID)); F(HANDLE, SetupOpenFileQueue, (void)); F(BOOL, SetupCloseFileQueue, (HANDLE));
        F(BOOL, SetupQueueCopyA, (HANDLE, LPCSTR, LPCSTR, LPCSTR, LPCSTR, LPCSTR, LPCSTR, LPCSTR, DWORD)); F(BOOL, SetupQueueDeleteA, (HANDLE, LPCSTR, LPCSTR)); F(BOOL, SetupQueueRenameA, (HANDLE, LPCSTR, LPCSTR, LPCSTR, LPCSTR));
        F(BOOL, SetupCommitFileQueueA, (HWND, HANDLE, CB, PVOID)); F(PVOID, SetupInitDefaultQueueCallbackEx, (HWND, HWND, UINT, DWORD, PVOID)); F(void, SetupTermDefaultQueueCallback, (PVOID));
        CB defcb = (CB)GetProcAddress(m, "SetupDefaultQueueCallbackA");
        F(HANDLE, SetupCreateDiskSpaceListA, (PVOID, DWORD, UINT)); F(BOOL, SetupAddToDiskSpaceListA, (HANDLE, LPCSTR, LONGLONG, UINT, PVOID, UINT)); F(BOOL, SetupQuerySpaceRequiredOnDriveA, (HANDLE, LPCSTR, LONGLONG *, PVOID, UINT)); F(BOOL, SetupDestroyDiskSpaceList, (HANDLE));
        F(HANDLE, SetupOpenInfFileA, (LPCSTR, LPCSTR, DWORD, PUINT)); F(void, SetupCloseInfFile, (HANDLE));
        F(BOOL, SetupInstallFromInfSectionA, (HWND, HANDLE, LPCSTR, UINT, HKEY, LPCSTR, UINT, CB, PVOID, PVOID, PVOID)); F(LONG, SetupGetLineCountA, (HANDLE, LPCSTR)); F(BOOL, SetupSetDirectoryIdA, (HANDLE, DWORD, LPCSTR));
        chk("every function is there", pSetupIterateCabinetA && pSetupOpenFileQueue && pSetupCloseFileQueue && pSetupQueueCopyA && pSetupQueueDeleteA && pSetupQueueRenameA && pSetupCommitFileQueueA && pSetupInitDefaultQueueCallbackEx &&
            pSetupTermDefaultQueueCallback && defcb && pSetupCreateDiskSpaceListA && pSetupAddToDiskSpaceListA && pSetupQuerySpaceRequiredOnDriveA && pSetupDestroyDiskSpaceList && pSetupOpenInfFileA && pSetupCloseInfFile && pSetupInstallFromInfSectionA && pSetupGetLineCountA && pSetupSetDirectoryIdA);
        if (argc > 1) {
            BOOL r; SetLastError(0); r = pSetupIterateCabinetA(argv[1], 0, cabcb, NULL);
            chk("SetupIterateCabinet", r && nfile > 0 && nextr == (nfile < 5 ? nfile : 5)); say("  %d files, %d extracted", nfile, nextr);
        }
        wsprintfA(a, "%s\\A.TXT", dir); wsprintfA(b, "%s\\B.TXT", dir); wsprintfA(t, "%s\\C.TXT", dir); DeleteFileA(b); DeleteFileA(t);
        chk("test file", wr(a, "RetroExtender"));
        q = pSetupOpenFileQueue(); chk("SetupOpenFileQueue", q != NULL && q != INVALID_HANDLE_VALUE);
        chk("SetupQueueCopy", pSetupQueueCopyA(q, dir, NULL, "A.TXT", "test", NULL, dir, "B.TXT", 0));
        ctx = pSetupInitDefaultQueueCallbackEx(NULL, (HWND)INVALID_HANDLE_VALUE, 0, 0, NULL); chk("SetupInitDefaultQueueCallbackEx", ctx != NULL);
        chk("SetupCommitFileQueue", pSetupCommitFileQueueA(NULL, q, defcb, ctx)); pSetupTermDefaultQueueCallback(ctx); pSetupCloseFileQueue(q);
        chk("the copy has the text", rdcmp(b, "RetroExtender"));
        q = pSetupOpenFileQueue(); ctx = pSetupInitDefaultQueueCallbackEx(NULL, (HWND)INVALID_HANDLE_VALUE, 0, 0, NULL);
        chk("SetupQueueRename, SetupQueueDelete", pSetupQueueRenameA(q, dir, "B.TXT", dir, "C.TXT") && pSetupQueueDeleteA(q, dir, "A.TXT"));
        chk("commit", pSetupCommitFileQueueA(NULL, q, defcb, ctx)); pSetupTermDefaultQueueCallback(ctx); pSetupCloseFileQueue(q);
        chk("renamed and deleted", GetFileAttributesA(b) == 0xFFFFFFFFUL && GetFileAttributesA(a) == 0xFFFFFFFFUL && rdcmp(t, "RetroExtender"));
        {
            LONGLONG need = 0; char drv[4]; drv[0] = dir[0]; drv[1] = ':'; drv[2] = 0; ds = pSetupCreateDiskSpaceListA(NULL, 0, 1 /* SPDSL_IGNORE_DISK */);
            wsprintfA(a, "%s\\BIG.BIN", dir);
            chk("disk space list", ds && pSetupAddToDiskSpaceListA(ds, a, (LONGLONG)5000000, 0 /* FILEOP_COPY */, NULL, 0) && pSetupQuerySpaceRequiredOnDriveA(ds, drv, &need, NULL, 0));
            say("  required on %s: %lu", drv, (DWORD)need); chk("a little over 5000000", need >= 5000000 && need < 5200000); if (ds) pSetupDestroyDiskSpaceList(ds);
        }
        wsprintfA(inf, "%s\\T.INF", dir); wsprintfA(a, "%s\\SRC.TXT", dir); wsprintfA(b, "%s\\DST.TXT", dir); wr(a, "from an INF"); DeleteFileA(b);
        chk("INF", wr(inf, "[Version]\r\nSignature=\"$Windows NT$\"\r\n[DestinationDirs]\r\nFiles=33000\r\n[SourceDisksNames]\r\n1=%D%\r\n[SourceDisksFiles]\r\nSRC.TXT=1\r\n"
            "[Inst]\r\nCopyFiles=Files\r\nAddReg=Reg\r\n[Files]\r\nDST.TXT,SRC.TXT\r\n[Reg]\r\nHKCU,Software\\RexSuaTest,Text,,\"50%% %T%\"\r\nHKCU,Software\\RexSuaTest,Num,0x10001,42\r\n[Strings]\r\nD=Disk\r\nT=\"one two\"\r\n"));
        hi = pSetupOpenInfFileA(inf, NULL, 2, &er); chk("SetupOpenInfFile", hi != INVALID_HANDLE_VALUE && hi != NULL);
        chk("SetupGetLineCount", pSetupGetLineCountA(hi, "Reg") == 2 && pSetupSetDirectoryIdA(hi, 33000, dir));
        ctx = pSetupInitDefaultQueueCallbackEx(NULL, (HWND)INVALID_HANDLE_VALUE, 0, 0, NULL);
        chk("SetupInstallFromInfSection", pSetupInstallFromInfSectionA(NULL, hi, "Inst", 0x14 /* files, registry */, HKEY_CURRENT_USER, dir, 0, defcb, ctx, NULL, NULL));
        pSetupTermDefaultQueueCallback(ctx); pSetupCloseInfFile(hi);
        chk("the file is there", rdcmp(b, "from an INF"));
        if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\RexSuaTest", 0, KEY_READ, &k) == ERROR_SUCCESS) {
            char v[60]; DWORD n = sizeof v, ty = 0, d = 0; v[0] = 0; RegQueryValueExA(k, "Text", NULL, &ty, (BYTE *)v, &n); chk("registry text", !strcmp(v, "50% one two") && ty == REG_SZ); say("  '%s'", v);
            n = 4; RegQueryValueExA(k, "Num", NULL, &ty, (BYTE *)&d, &n); chk("registry number", d == 42 && ty == REG_DWORD); RegCloseKey(k); RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\RexSuaTest");
        } else chk("registry key", 0);
        wsprintfA(a, "%s\\DST.TXT", dir); DeleteFileA(a); wsprintfA(a, "%s\\SRC.TXT", dir); DeleteFileA(a); DeleteFileA(t); DeleteFileA(inf);
        for (er = 1; er < 6; er++) { wsprintfA(a, "%s\\CAB%u.TMP", dir, er); DeleteFileA(a); }
        RemoveDirectoryA(dir);
    }
    say("%d right, %d wrong", good, bad);
    if (out) fclose(out);
    return bad;
}
