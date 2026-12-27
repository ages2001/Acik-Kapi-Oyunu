/*
 * dbghelp_late.c - what Wine's DBGHELP.DLL finds in Wine's KERNEL32 only
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Debug information of GCC / Clang names source files the Unix way; Wine
 * turns such a name into a drive letter's.  Here the name is given as it is.
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <winnls.h>

WCHAR * CDECL wine_get_dos_file_name(LPCSTR s)
{
    int n; WCHAR *w;
    if (!s) return NULL;
    n = MultiByteToWideChar(CP_ACP, 0, s, -1, NULL, 0);
    w = HeapAlloc(GetProcessHeap(), 0, (n + 1) * sizeof(WCHAR));
    if (w) MultiByteToWideChar(CP_ACP, 0, s, -1, w, n);
    return w;
}

/* (forwarded to NTDLL.DLL by Wine: Windows NT 3.1 has two of the three there) */
IMAGE_NT_HEADERS * WINAPI ImageNtHeader(void *base)
{
    IMAGE_DOS_HEADER *d = base; IMAGE_NT_HEADERS *n;
    if (!d || d == (void *)-1 || d->e_magic != IMAGE_DOS_SIGNATURE || d->e_lfanew < 0 || d->e_lfanew > 0x10000000) return NULL;
    n = (IMAGE_NT_HEADERS *)((char *)base + d->e_lfanew);
    return n->Signature == IMAGE_NT_SIGNATURE ? n : NULL;
}
IMAGE_SECTION_HEADER * WINAPI ImageRvaToSection(IMAGE_NT_HEADERS *n, void *base, ULONG rva)
{
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(n); int i;
    for (i = 0; i < n->FileHeader.NumberOfSections; i++, s++)
        if (rva >= s->VirtualAddress && rva - s->VirtualAddress < s->SizeOfRawData) return s;
    return NULL;
}
void * WINAPI ImageRvaToVa(IMAGE_NT_HEADERS *n, void *base, ULONG rva, IMAGE_SECTION_HEADER **last)
{
    IMAGE_SECTION_HEADER *s = last ? *last : NULL;
    if (!s || rva < s->VirtualAddress || rva - s->VirtualAddress >= s->SizeOfRawData) {
        s = ImageRvaToSection(n, base, rva);
        if (!s) return NULL;
        if (last) *last = s;
    }
    return (char *)base + (rva - s->VirtualAddress) + s->PointerToRawData;
}
