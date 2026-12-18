/*
 * sftest.c - RetroExtender probe: what the system's SHELL32 does with the
 *            shell functions installers call
 * by ages2001
 *
 * SFTEST output-file work-folder [s]
 *
 * In work-folder: makes SRC\A.TXT and SRC\SUB\B.TXT, then
 *   SHFileOperationW  FO_COPY  SRC\*.*  -> DST  (FOF_SILENT | FOF_NOCONFIRMATION
 *                                                | FOF_NOCONFIRMMKDIR | FOF_NOERRORUI)
 *   SHFileOperationW  FO_DELETE DST              (same flags)
 *   SHGetSpecialFolderLocation (CSIDL_PROGRAMS, CSIDL_APPDATA) + SHGetPathFromIDListW
 *   SHGetFileInfoW (the probe itself, SHGFI_DISPLAYNAME | SHGFI_ICON)
 * and writes each result.  With "s" the functions come from REXSHIM.DLL in
 * the probe's folder, otherwise from the system's SHELL32.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef struct { HWND h; UINT f; LPCWSTR from, to; WORD fl; BOOL aborted; LPVOID map; LPCWSTR title; } SFOP;
typedef int (WINAPI *P_SFO)(SFOP *);
typedef HRESULT (WINAPI *P_SSFL)(HWND, int, void **);
typedef BOOL (WINAPI *P_GPI)(void *, LPWSTR);
typedef struct { HICON icon; int idx; DWORD attr; WCHAR name[260]; WCHAR type[80]; } SFI;
typedef DWORD_PTR (WINAPI *P_GFI)(LPCWSTR, DWORD, SFI *, UINT, UINT);

static void mk(const char *p, const char *t)
{
    FILE *f = fopen(p, "w");
    if (f) { fputs(t, f); fclose(f); }
}
static void wide(const char *a, WCHAR *w, int n) { MultiByteToWideChar(CP_ACP, 0, a, -1, w, n); }

int main(int argc, char **argv)
{
    FILE *out; HMODULE m; P_SFO sfo; P_SSFL ssfl; P_GPI gpi; P_GFI gfi;
    char d[MAX_PATH], p[MAX_PATH]; WCHAR from[MAX_PATH + 2], to[MAX_PATH + 2], pw[MAX_PATH]; SFOP op; int r;
    if (argc < 3 || (out = fopen(argv[1], "w")) == NULL) return 2;
    if (argc > 3 && argv[3][0] == 's') {
        char *q; GetModuleFileNameA(NULL, p, sizeof p); q = strrchr(p, '\\'); if (q) lstrcpyA(q + 1, "REXSHIM.DLL");
        m = LoadLibraryA(p);
    } else m = LoadLibraryA("SHELL32.DLL");
    fprintf(out, "SFTEST version %08lx, functions from %s (%s)\n", GetVersion(), argc > 3 && argv[3][0] == 's' ? "REXSHIM" : "SHELL32", m ? "loaded" : "NOT loaded");
    if (!m) { fclose(out); return 1; }
    sfo = (P_SFO)GetProcAddress(m, "SHFileOperationW");
    ssfl = (P_SSFL)GetProcAddress(m, "SHGetSpecialFolderLocation");
    gpi = (P_GPI)GetProcAddress(m, "SHGetPathFromIDListW");
    gfi = (P_GFI)GetProcAddress(m, "SHGetFileInfoW");
    lstrcpyA(d, argv[2]);
    wsprintfA(p, "%s\\SRC", d); CreateDirectoryA(p, NULL);
    wsprintfA(p, "%s\\SRC\\SUB", d); CreateDirectoryA(p, NULL);
    wsprintfA(p, "%s\\SRC\\A.TXT", d); mk(p, "a");
    wsprintfA(p, "%s\\SRC\\SUB\\B.TXT", d); mk(p, "b");
    if (sfo) {
        memset(from, 0, sizeof from); memset(to, 0, sizeof to);
        wsprintfA(p, "%s\\SRC\\*.*", d); wide(p, from, MAX_PATH);
        wsprintfA(p, "%s\\DST", d); wide(p, to, MAX_PATH);
        memset(&op, 0, sizeof op); op.f = 2 /* FO_COPY */; op.from = from; op.to = to; op.fl = 0x4 | 0x10 | 0x200 | 0x400;
        SetLastError(0); r = sfo(&op);
        fprintf(out, "SHFileOperationW copy: returned %d, aborted %d, error %lu\n", r, op.aborted, GetLastError());
        wsprintfA(p, "%s\\DST\\A.TXT", d); fprintf(out, "  DST\\A.TXT %s\n", GetFileAttributesA(p) != 0xFFFFFFFF ? "exists" : "MISSING");
        wsprintfA(p, "%s\\DST\\SUB\\B.TXT", d); fprintf(out, "  DST\\SUB\\B.TXT %s\n", GetFileAttributesA(p) != 0xFFFFFFFF ? "exists" : "MISSING");
        memset(from, 0, sizeof from);
        wsprintfA(p, "%s\\DST", d); wide(p, from, MAX_PATH);
        memset(&op, 0, sizeof op); op.f = 3 /* FO_DELETE */; op.from = from; op.fl = 0x4 | 0x10 | 0x400;
        SetLastError(0); r = sfo(&op);
        fprintf(out, "SHFileOperationW delete: returned %d, error %lu; DST %s\n", r, GetLastError(), GetFileAttributesA(p) != 0xFFFFFFFF ? "still there" : "gone");
    } else fprintf(out, "SHFileOperationW: not exported\n");
    if (ssfl && gpi) {
        static const int ids[] = { 2 /* CSIDL_PROGRAMS */, 26 /* CSIDL_APPDATA */, 0x10 /* CSIDL_DESKTOPDIRECTORY */ };
        int i;
        for (i = 0; i < 3; i++) {
            void *pidl = NULL; HRESULT hr = ssfl(NULL, ids[i], &pidl);
            pw[0] = 0;
            if (hr >= 0 && pidl) gpi(pidl, pw);
            WideCharToMultiByte(CP_ACP, 0, pw, -1, p, sizeof p, NULL, NULL);
            fprintf(out, "SHGetSpecialFolderLocation(%d): %08lx -> \"%s\"\n", ids[i], (unsigned long)hr, p);
        }
    } else fprintf(out, "SHGetSpecialFolderLocation / SHGetPathFromIDListW: not exported\n");
    if (gfi) {
        SFI fi; DWORD_PTR r2;
        memset(&fi, 0, sizeof fi);
        GetModuleFileNameA(NULL, p, sizeof p); wide(p, pw, MAX_PATH);
        r2 = gfi(pw, 0, &fi, sizeof fi, 0x200 | 0x100);
        WideCharToMultiByte(CP_ACP, 0, fi.name, -1, p, sizeof p, NULL, NULL);
        fprintf(out, "SHGetFileInfoW: returned %lu, icon %s, name \"%s\"\n", (unsigned long)r2, fi.icon ? "yes" : "none", p);
    } else fprintf(out, "SHGetFileInfoW: not exported\n");
    fprintf(out, "done\n");
    fclose(out);
    return 0;
}
