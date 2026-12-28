/*
 * shimapi443.c - RetroExtender shim, batch 443: the standard pictures of the
 *                common controls from Microsoft's own COMCTL32.DLL
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A toolbar can ask the common controls for their pictures (HINST_COMMCTRL:
 * cut, copy, paste, "parent folder", back, forward ...).  RXCOMCTL.DLL has
 * those of Wine.  Where the machine has Microsoft's COMCTL32.DLL, its pictures
 * are shown instead: first the file the user has put into RetroExtender's
 * folder ORIG\, then the one in the system's folder.  The file is only read,
 * none of it runs, and RetroExtender's package has no picture of Microsoft's.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

int rexsh_home(char *out);                                              /* shimapi140.c: RetroExtender's folder, with the backslash */
HBITMAP rexsh_dib_bitmap(const BYTE *d, DWORD n, UINT fl);              /* shimapi41.c: a bitmap from a DIB in memory */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

#ifndef IMAGE_FIRST_SECTION
#define IMAGE_FIRST_SECTION(h) ((const IMAGE_SECTION_HEADER *)((const BYTE *)&(h)->OptionalHeader + (h)->FileHeader.SizeOfOptionalHeader))
#endif
/* the entry `want` (0: the first) of a resource directory at off; its data's offset, bit 31: a directory again */
static DWORD ent443(const BYTE *r, DWORD len, DWORD off, DWORD want)
{
    const IMAGE_RESOURCE_DIRECTORY *d; const DWORD *e; DWORD i, n;
    if (off + sizeof *d > len) return 0;
    d = (const IMAGE_RESOURCE_DIRECTORY *)(r + off); n = (DWORD)d->NumberOfNamedEntries + d->NumberOfIdEntries; e = (const DWORD *)(d + 1);
    if (n > (len - off - sizeof *d) / 8) return 0;
    for (i = 0; i < n; i++) if (!want || e[i * 2] == want) return e[i * 2 + 1];
    return 0;
}
/* RT_BITMAP id of the DLL file in memory */
static const BYTE *bitmap443(const BYTE *f, DWORD n, UINT id, DWORD *size)
{
    const IMAGE_DOS_HEADER *dh = (const IMAGE_DOS_HEADER *)f; const IMAGE_NT_HEADERS *nh; const IMAGE_SECTION_HEADER *s; DWORD rva, i, o, len, base; const BYTE *r;
    if (n < 0x200 || dh->e_magic != IMAGE_DOS_SIGNATURE || (DWORD)dh->e_lfanew > n - sizeof *nh) return NULL;
    nh = (const IMAGE_NT_HEADERS *)(f + dh->e_lfanew);
    if (nh->Signature != IMAGE_NT_SIGNATURE || nh->FileHeader.Machine != IMAGE_FILE_MACHINE_I386) return NULL;
    rva = nh->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_RESOURCE].VirtualAddress; s = IMAGE_FIRST_SECTION(nh);
    for (i = 0; i < nh->FileHeader.NumberOfSections; i++, s++) {
        if ((const BYTE *)(s + 1) > f + n) return NULL;
        if (rva >= s->VirtualAddress && rva - s->VirtualAddress < s->SizeOfRawData) break;
    }
    if (!rva || i == nh->FileHeader.NumberOfSections || s->PointerToRawData > n) return NULL;
    base = s->VirtualAddress; o = rva - base; len = s->SizeOfRawData; if (len > n - s->PointerToRawData) len = n - s->PointerToRawData;
    if (o >= len) return NULL;
    r = f + s->PointerToRawData + o;
    if (!((i = ent443(r, len - o, 0, 2)) & 0x80000000UL) || !((i = ent443(r, len - o, i & 0x7FFFFFFFUL, id)) & 0x80000000UL)) return NULL;
    i = ent443(r, len - o, i & 0x7FFFFFFFUL, 0);
    if (!i || (i & 0x80000000UL) || i + 16 > len - o) return NULL;
    rva = ((const DWORD *)(r + i))[0]; *size = ((const DWORD *)(r + i))[1];
    if (rva < base || rva - base > len || *size > len - (rva - base) || *size < sizeof(BITMAPINFOHEADER)) return NULL;
    return f + s->PointerToRawData + (rva - base);
}
static BYTE *file443(const char *name, DWORD *n)
{
    HANDLE h = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); BYTE *d = NULL; DWORD g = 0;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    *n = GetFileSize(h, NULL);
    if (*n >= 0x200 && *n <= 0x800000UL && (d = (BYTE *)VirtualAlloc(NULL, *n, MEM_COMMIT, PAGE_READWRITE)) != NULL && (!ReadFile(h, d, *n, &g, NULL) || g != *n)) { VirtualFree(d, 0, MEM_RELEASE); d = NULL; }
    CloseHandle(h); return d;
}
/* the picture id of the common controls hi (RXCOMCTL.DLL), as Microsoft's file has it; NULL: there is none */
HBITMAP rexsh_orig_picture(HINSTANCE hi, UINT id, UINT fl)
{
    static int none; char p[MAX_PATH + 24]; int k, l; BYTE *f; const BYTE *d; DWORD n, sz, e; HBITMAP b = NULL; HMODULE m; HRSRC rs; HGLOBAL g; const BITMAPINFOHEADER *own, *o;
    if (none || id < 120 || id > 131 || (id > 121 && id < 124) || (id > 125 && id < 130) || (m = GetModuleHandleA("RXCOMCTL.DLL")) == NULL || (HMODULE)hi != m) return NULL;
    e = GetLastError(); rs = FindResourceA(m, (LPCSTR)(ULONG_PTR)id, (LPCSTR)(ULONG_PTR)2); g = rs ? LoadResource(m, rs) : NULL; own = g ? (const BITMAPINFOHEADER *)LockResource(g) : NULL;
    for (k = 0, l = 0; k < 2 && !b && own; k++) {
        if (!k) { if (!rexsh_home(p) || lstrlenA(p) > MAX_PATH) continue; lstrcatA(p, "ORIG\\COMCTL32.DLL"); }
        else { n = GetSystemDirectoryA(p, MAX_PATH); if (!n || n > MAX_PATH) continue; lstrcatA(p, "\\COMCTL32.DLL"); }
        if ((f = file443(p, &n)) == NULL) continue;
        l = 1; d = bitmap443(f, n, id, &sz); o = (const BITMAPINFOHEADER *)d;
        /* (an old one has fewer pictures in a row, or none of a set: RXCOMCTL's own then, which counts on all of them) */
        if (o && o->biSize >= sizeof *o && o->biWidth >= own->biWidth && o->biHeight <= own->biHeight && o->biHeight > 0) b = rexsh_dib_bitmap(d, sz, fl | 0x1000 /* LR_LOADMAP3DCOLORS */);
        rexsh_trace("standard pictures from", p, id, (DWORD)(ULONG_PTR)b);
        VirtualFree(f, 0, MEM_RELEASE);
    }
    if (!l) none = 1;                                       /* no such file at all */
    SetLastError(e); return b;
}
