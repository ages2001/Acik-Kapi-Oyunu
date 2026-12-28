/*
 * RetroExtender - REX64: IMAGEHLP.DLL for x64 programs on 32-bit Windows:
 * headers, check sums and signatures of program files.  What it has not
 * says so.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"
#include <imagehlp.h>
static BOOL no(DWORD e) { SetLastError(e); return 0; }
EXP PIMAGE_NT_HEADERS WINAPI ImageNtHeader(PVOID b)
{
    IMAGE_DOS_HEADER *d = b; IMAGE_NT_HEADERS *n; if (!d || d->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    n = (void*)((u8*)b + d->e_lfanew); return n->Signature == IMAGE_NT_SIGNATURE ? n : 0;
}
EXP PVOID WINAPI ImageDirectoryEntryToData(PVOID b, BOOLEAN mapped, USHORT e, PULONG size)
{
    IMAGE_NT_HEADERS *n = ImageNtHeader(b); IMAGE_DATA_DIRECTORY *t; IMAGE_SECTION_HEADER *s; u32 k, i; if (size) *size = 0; if (!n) return 0;
    if (n->OptionalHeader.Magic == 0x20B) { t = ((IMAGE_NT_HEADERS64*)n)->OptionalHeader.DataDirectory; k = ((IMAGE_NT_HEADERS64*)n)->OptionalHeader.NumberOfRvaAndSizes; } else { t = ((IMAGE_NT_HEADERS32*)n)->OptionalHeader.DataDirectory; k = ((IMAGE_NT_HEADERS32*)n)->OptionalHeader.NumberOfRvaAndSizes; }
    if (e >= k || !t[e].VirtualAddress) return 0; if (size) *size = t[e].Size; if (mapped) return (u8*)b + t[e].VirtualAddress;
    s = IMAGE_FIRST_SECTION(n); for (i = 0; i < n->FileHeader.NumberOfSections; i++, s++) if (t[e].VirtualAddress >= s->VirtualAddress && t[e].VirtualAddress < s->VirtualAddress + s->SizeOfRawData) return (u8*)b + t[e].VirtualAddress - s->VirtualAddress + s->PointerToRawData;
    return 0;
}
static u32 sum16(const u8 *p, u32 n, u32 s) { for (; n > 1; n -= 2, p += 2) { s += *(const u16*)p; s = (s & 0xffff) + (s >> 16); } if (n) { s += *p; s = (s & 0xffff) + (s >> 16); } return s; }
static u32 *cksum(IMAGE_NT_HEADERS *n) { return n->OptionalHeader.Magic == 0x20B ? (u32*)&((IMAGE_NT_HEADERS64*)n)->OptionalHeader.CheckSum : (u32*)&((IMAGE_NT_HEADERS32*)n)->OptionalHeader.CheckSum; }
EXP PIMAGE_NT_HEADERS WINAPI CheckSumMappedFile(PVOID b, DWORD len, PDWORD was, PDWORD is)
{
    IMAGE_NT_HEADERS *n = ImageNtHeader(b); u32 s, *c, at; *was = 0; if (!n) { *is = sum16(b, len, 0) + len; return 0; }
    c = cksum(n); at = (u8*)c - (u8*)b; *was = *c; s = sum16(b, at, 0); s = sum16((u8*)b + at + 4, len - at - 4, s); *is = s + len; return n;
}
static DWORD map_sum(HANDLE f, PDWORD was, PDWORD is) { HANDLE m; void *p; DWORD r = CHECKSUM_SUCCESS; if (f == INVALID_HANDLE_VALUE) return CHECKSUM_OPEN_FAILURE; m = CreateFileMappingW(f, 0, PAGE_READONLY, 0, 0, 0); if (!m) r = CHECKSUM_MAP_FAILURE; else { p = MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0); if (!p) r = CHECKSUM_MAPVIEW_FAILURE; else { CheckSumMappedFile(p, GetFileSize(f, 0), was, is); UnmapViewOfFile(p); } CloseHandle(m); } CloseHandle(f); return r; }
EXP DWORD WINAPI MapFileAndCheckSumA(PCSTR f, PDWORD was, PDWORD is) { return map_sum(CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0), was, is); }
EXP DWORD WINAPI MapFileAndCheckSumW(PCWSTR f, PDWORD was, PDWORD is) { return map_sum(CreateFileW(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0), was, is); }
/* ---- signatures: the table at the end of the file ---- */
static BOOL rd(HANDLE f, u32 at, void *p, u32 n) { DWORD k; return SetFilePointer(f, at, 0, FILE_BEGIN) == at && ReadFile(f, p, n, &k, 0) && k == n; }
static BOOL certs(HANDLE f, u32 *at, u32 *size)                  /* where the table is; 0 and 1 for a file without */
{
    u32 pe; union { IMAGE_NT_HEADERS64 a; IMAGE_NT_HEADERS32 b; } h; IMAGE_DOS_HEADER d; IMAGE_DATA_DIRECTORY *t; u32 was = SetFilePointer(f, 0, 0, FILE_CURRENT); BOOL ok;
    ok = rd(f, 0, &d, sizeof d) && d.e_magic == IMAGE_DOS_SIGNATURE && (pe = d.e_lfanew, rd(f, pe, &h, sizeof h.b)) && h.b.Signature == IMAGE_NT_SIGNATURE && (h.b.OptionalHeader.Magic != 0x20B || rd(f, pe, &h, sizeof h.a));
    SetFilePointer(f, was, 0, FILE_BEGIN); if (!ok) return no(ERROR_BAD_EXE_FORMAT); t = h.b.OptionalHeader.Magic == 0x20B ? &h.a.OptionalHeader.DataDirectory[4] : &h.b.OptionalHeader.DataDirectory[4]; *at = t->VirtualAddress; *size = t->Size; return 1;
}
static BOOL nth(HANDLE f, DWORD i, WIN_CERTIFICATE *c, u32 *where)
{
    u32 at, n, e; if (!certs(f, &at, &n)) return 0; for (e = at + n; at && at + 8 <= e; at += (c->dwLength + 7) & ~7u) { if (!rd(f, at, c, 8) || c->dwLength < 8 || c->dwLength > e - at) break; if (!i--) { *where = at; return 1; } } return no(ERROR_INVALID_PARAMETER);
}
EXP BOOL WINAPI ImageGetCertificateHeader(HANDLE f, DWORD i, LPWIN_CERTIFICATE c) { u32 at; return nth(f, i, c, &at); }
EXP BOOL WINAPI ImageGetCertificateData(HANDLE f, DWORD i, LPWIN_CERTIFICATE c, PDWORD n)
{
    WIN_CERTIFICATE h; u32 at; if (!n) return no(ERROR_INVALID_PARAMETER); if (!nth(f, i, &h, &at)) return 0; if (!c || *n < h.dwLength) { *n = h.dwLength; return no(ERROR_INSUFFICIENT_BUFFER); } *n = h.dwLength; return rd(f, at, c, h.dwLength);
}
EXP BOOL WINAPI ImageEnumerateCertificates(HANDLE f, WORD kind, PDWORD count, PDWORD idx, DWORD max)
{
    WIN_CERTIFICATE h; u32 at, i, k = 0; for (i = 0; nth(f, i, &h, &at); i++) if (kind == CERT_SECTION_TYPE_ANY || h.wCertificateType == kind) { if (idx && k < max) idx[k] = i; k++; } *count = k; return 1;
}
EXP BOOL WINAPI ImageAddCertificate(HANDLE f, LPWIN_CERTIFICATE c, PDWORD i) { return no(ERROR_CALL_NOT_IMPLEMENTED); }
EXP BOOL WINAPI ImageRemoveCertificate(HANDLE f, DWORD i) { return no(ERROR_CALL_NOT_IMPLEMENTED); }
/* everything the digest of a signature covers, piece by piece: not the check sum, not the entry of the table, not the table */
EXP BOOL WINAPI ImageGetDigestStream(HANDLE f, DWORD level, DIGEST_FUNCTION fn, DIGEST_HANDLE dh)
{
    u32 size = GetFileSize(f, 0), at, n, end, pe, sum, dir, skip[3][2], i, pos = 0; IMAGE_DOS_HEADER d; IMAGE_NT_HEADERS32 h; static const u32 step = 0x10000; u8 *b; BOOL ok = 1;
    if (!certs(f, &at, &n) || !rd(f, 0, &d, sizeof d) || !rd(f, pe = d.e_lfanew, &h, sizeof h)) return 0; sum = pe + 24 + 64; dir = pe + 24 + (h.OptionalHeader.Magic == 0x20B ? 112 : 96) + 32; end = at ? at : size;
    skip[0][0] = sum; skip[0][1] = sum + 4; skip[1][0] = dir; skip[1][1] = dir + 8; skip[2][0] = end; skip[2][1] = at ? at + n : size; b = VirtualAlloc(0, step, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (!b) return 0;
    for (i = 0; i <= 3 && ok; i++) { u32 to = i < 3 ? skip[i][0] : size; while (pos < to && ok) { u32 k = to - pos < step ? to - pos : step; ok = rd(f, pos, b, k) && fn(dh, b, k); pos += k; } if (i < 3 && pos < skip[i][1]) pos = skip[i][1]; }
    VirtualFree(b, 0, MEM_RELEASE); return ok;
}
int WINAPI DllMain(void *h, unsigned why, void *r) { return 1; }
