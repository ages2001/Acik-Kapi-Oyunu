/*
 * rdtest.c - RetroExtender probe: ReadDirectoryChangesW
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * RDTEST output-file directory [DLL]
 *
 * Watches the directory (it must exist and be empty) with
 * ReadDirectoryChangesW from KERNEL32 or the DLL named, overlapped with an
 * event, while it creates, writes, renames and deletes a file and makes a
 * subdirectory; writes every record (action and name) and the byte counts.
 */
#include <windows.h>
#include <stdio.h>

typedef BOOL (WINAPI *RDC)(HANDLE, LPVOID, DWORD, BOOL, DWORD, LPDWORD, LPOVERLAPPED, LPOVERLAPPED_COMPLETION_ROUTINE);
static FILE *out;
static DWORD buf[4096];
static void dump(DWORD n)
{
    BYTE *p = (BYTE *)buf;
    if (!n) { fprintf(out, "  (0 bytes: overflow)\n"); return; }
    for (;;) {
        DWORD next = *(DWORD *)p, act = *(DWORD *)(p + 4), len = *(DWORD *)(p + 8), i;
        fprintf(out, "  action %lu \"", act);
        for (i = 0; i < len / 2; i++) fputc(((WCHAR *)(p + 12))[i] < 128 ? (char)((WCHAR *)(p + 12))[i] : '?', out);
        fprintf(out, "\"\n");
        if (!next) break;
        p += next;
    }
}
static int wait_one(RDC f, HANDLE d, OVERLAPPED *ov, const char *what)
{
    DWORD n = 0, r;
    r = WaitForSingleObject(ov->hEvent, 15000);
    if (r != WAIT_OBJECT_0) { fprintf(out, "%s: no notification (wait %lu)\n", what, r); return 0; }
    if (!GetOverlappedResult(d, ov, &n, FALSE)) { fprintf(out, "%s: GetOverlappedResult error %lu\n", what, GetLastError()); return 0; }
    fprintf(out, "%s: %lu bytes\n", what, n);
    dump(n);
    fflush(out);
    return 1;
}
static int arm(RDC f, HANDLE d, OVERLAPPED *ov)
{
    DWORD n = 0; BOOL r;
    ResetEvent(ov->hEvent);
    r = f(d, buf, sizeof buf, TRUE, 0x1F, &n, ov, NULL);
    if (!r) fprintf(out, "ReadDirectoryChangesW failed %lu\n", GetLastError());
    return r;
}
int main(int argc, char **argv)
{
    HANDLE d, h; OVERLAPPED ov; RDC f; char p1[MAX_PATH], p2[MAX_PATH], p3[MAX_PATH]; DWORD w;
    if (argc < 3) { printf("RDTEST output-file directory [DLL]\n"); return 2; }
    out = fopen(argv[1], "w");
    if (!out) return 2;
    f = (RDC)GetProcAddress(argc > 3 ? LoadLibraryA(argv[3]) : GetModuleHandleA("KERNEL32.DLL"), "ReadDirectoryChangesW");
    fprintf(out, "RDTEST host 0x%08lx from %s: %s\n", (unsigned long)GetVersion(), argc > 3 ? argv[3] : "KERNEL32", f ? "found" : "missing");
    if (!f) { fclose(out); return 1; }
    d = CreateFileA(argv[2], 1 /* FILE_LIST_DIRECTORY */, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                    OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
    if (d == INVALID_HANDLE_VALUE) { fprintf(out, "open %s: error %lu\n", argv[2], GetLastError()); fclose(out); return 1; }
    memset(&ov, 0, sizeof ov);
    ov.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    wsprintfA(p1, "%s\\a.txt", argv[2]); wsprintfA(p2, "%s\\b.txt", argv[2]); wsprintfA(p3, "%s\\sub", argv[2]);
    if (!arm(f, d, &ov)) return 1;
    h = CreateFileA(p1, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); CloseHandle(h);
    wait_one(f, d, &ov, "create a.txt");
    arm(f, d, &ov);
    Sleep(2100);                                        /* a later write time on FAT */
    h = CreateFileA(p1, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL); WriteFile(h, "hello", 5, &w, NULL); CloseHandle(h);
    wait_one(f, d, &ov, "write a.txt");
    arm(f, d, &ov);
    MoveFileA(p1, p2);
    wait_one(f, d, &ov, "rename a.txt -> b.txt");
    arm(f, d, &ov);
    CreateDirectoryA(p3, NULL);
    wait_one(f, d, &ov, "mkdir sub");
    arm(f, d, &ov);
    DeleteFileA(p2); RemoveDirectoryA(p3);
    wait_one(f, d, &ov, "delete b.txt, rmdir sub");
    arm(f, d, &ov);
    {   /* CancelIo is NT 4.0: from the DLL named, else KERNEL32's if it has one */
        typedef BOOL (WINAPI *CI)(HANDLE);
        CI ci = (CI)GetProcAddress(argc > 3 ? GetModuleHandleA(argv[3]) : GetModuleHandleA("KERNEL32.DLL"), "CancelIo");
        if (ci) ci(d); else fprintf(out, "no CancelIo\n");
    }
    {
        DWORD n = 0; BOOL r = GetOverlappedResult(d, &ov, &n, TRUE);
        fprintf(out, "after CancelIo: result %d error %lu\n", r, r ? 0 : GetLastError());
    }
    CloseHandle(d);
    fclose(out);
    return 0;
}
