/*
 * rexuini.h - can this Windows keep a profile (.INI) file in UTF-16?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Asked with a file of its own, the way Unicode NSIS leaves one behind: a byte
 * order mark, and a last line without a line end.  Measured:
 *   Windows NT 3.1       does not find a key in such a file (INITEST)
 *   Windows NT 4.0 SP1   reads it, but its first write puts two NULs after the
 *                        last line and cuts the new one short by a byte; the next
 *                        writes add ANSI text, and nothing behind is found again
 *                        (UINITST; the first page of Firefox 115's set-up was blank)
 *   Windows 95, 98, ME   have no such files
 * 1: REXSHIM's functions do it (shimapi72.c).  Used by the loader and by REXSHIM.
 */
#ifndef REXUINI_H
#define REXUINI_H
static int rexl_no_uini(void)
{
    static const WCHAR body[] = L"[a]\r\nb=7"; char dir[MAX_PATH], f[MAX_PATH]; HANDLE h; DWORD n, wr, i; WORD t[64]; int no = 1;
    if (GetVersion() & 0x80000000UL) return 1;
    if (LOBYTE(LOWORD(GetVersion())) > 4) return 0;
    if (!GetTempPathA(MAX_PATH, dir) || !GetTempFileNameA(dir, "rxi", 0, f)) return 1;
    h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        WriteFile(h, "\xFF\xFE", 2, &wr, NULL); WriteFile(h, body, sizeof body - sizeof(WCHAR), &wr, NULL); CloseHandle(h);
        if (GetPrivateProfileIntA("a", "b", 0, f) == 7 && WritePrivateProfileStringA("c", "d", "8", f) && WritePrivateProfileStringA("a", "e", "9", f)) {
            WritePrivateProfileStringA(NULL, NULL, NULL, f);
            no = GetPrivateProfileIntA("c", "d", 0, f) != 8 || GetPrivateProfileIntA("a", "e", 0, f) != 9 || GetPrivateProfileIntA("a", "b", 0, f) != 7;
            h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); n = 0;
            if (h != INVALID_HANDLE_VALUE) { ReadFile(h, t, sizeof t, &n, NULL); CloseHandle(h); }
            if (n < 4 || (n & 1)) no = 1;
            for (i = 1; i < n / 2; i++) if (!t[i] || t[i] > 127) no = 1;      /* (nothing but these letters was written) */
        }
        WritePrivateProfileStringA(NULL, NULL, NULL, f);
    }
    DeleteFileA(f); return no;
}
#endif
