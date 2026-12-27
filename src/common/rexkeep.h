/* rexkeep.h - the name a file already has on the disk, for a replacing rename
 * RetroExtender - a project of the Retro Driver Consortium
 * Initial development by ages2001.  GNU GPL version 2.
 *
 * MoveFileEx(from, to, MOVEFILE_REPLACE_EXISTING) from ANOTHER folder over a
 * file whose name on the disk differs in the case of its letters
 * (_REX\SHLWAPI.NEW over SHLWAPI.DLL, asked for as "SHLWAPI.dll") breaks the
 * NTFS driver of Windows NT 3.51: closing the moved file, it looks for the new
 * spelling in the folder's index, does not find it, says "The file or
 * directory ... is corrupt and unreadable. Please run the Chkdsk utility." and
 * marks the volume for a check at the next start.  Measured with
 * src/test/ntfrep.c: same spelling, same folder, or delete first are fine.
 * So the spelling the file has is asked for and used; the file that was
 * replaced keeps it.  1: name was changed. */
#ifndef REXKEEP_H
#define REXKEEP_H
static int rex_keep_old_nt(void)
{
    static int k = -1;
    if (k < 0) { DWORD v = GetVersion(); k = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 5; }
    return k;
}
#define REX_KEEP(FN, CH, FDT, FIND, LEN, CMPI) \
static int FN(const CH *in, CH *out, int cap) \
{ \
    FDT fd; HANDLE h; int i, n, b = 0; \
    if (!in || !rex_keep_old_nt() || (n = LEN(in)) >= cap) return 0; \
    for (i = 0; i < n; i++) { if (in[i] == '*' || in[i] == '?') return 0; if (in[i] == '\\' || in[i] == '/' || in[i] == ':') b = i + 1; } \
    if (b == n || (h = FIND(in, &fd)) == INVALID_HANDLE_VALUE) return 0; \
    FindClose(h); \
    if (CMPI(fd.cFileName, in + b)) return 0; \
    for (i = 0; in[b + i] && fd.cFileName[i] == in[b + i]; i++) ; \
    if (!in[b + i]) return 0;                      /* spelled alike */ \
    for (i = 0; i <= n; i++) out[i] = i < b || i == n ? in[i] : fd.cFileName[i - b]; \
    return 1; \
}
#endif
