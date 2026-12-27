/*
 * rexperf.h - performance counters of products this system cannot load (REXSHIM's LODCTR, REXLDR)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A service whose key has a subkey Performance with a value Library adds its
 * counters to HKEY_PERFORMANCE_DATA: ADVAPI32 loads the DLL into every program
 * that asks for performance data.  The programs of the system itself do that -
 * Dr. Watson for its list of tasks, the Performance Monitor, the Resource Kit's
 * tools - and they do not run through RetroExtender.  Measured on Windows
 * NT 3.1 with the .NET Framework 3.5 installed: every program that crashed
 * brought "Dr. Watson: The procedure entry point InterlockedCompareExchange
 * could not be located in KERNEL32.dll" (mscoree.dll, the library of
 * .NETFramework) instead of Dr. Watson's own window.
 *
 * So the library's name goes into the value RexLibrary where this system's own
 * loader cannot take the DLL: made for a later Windows, functions missing, or
 * not to be found under its name.  The system's programs then see the
 * system's counters; a program that runs through RetroExtender gets all of
 * them (src/core/rexpdata.h) and still finds a value Library (rexcore.c).
 */
#ifndef REXPERF_H
#define REXPERF_H
#include <windows.h>
#define REXPF_VALUE "RexLibrary"

static DWORD rexpf_off(const IMAGE_NT_HEADERS32 *nt, DWORD size, DWORD rva)
{
    const IMAGE_SECTION_HEADER *s = (const IMAGE_SECTION_HEADER *)((const BYTE *)&nt->OptionalHeader + nt->FileHeader.SizeOfOptionalHeader); int i; DWORD o;
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++, s++)
        if (rva >= s->VirtualAddress && rva - s->VirtualAddress < s->SizeOfRawData) { o = rva - s->VirtualAddress + s->PointerToRawData; return o < size - 64 ? o : 0; }
    return 0;
}
/* 1: this system's own loader cannot take the DLL */
static int rexpf_foreign(const char *lib)
{
    char x[MAX_PATH], f[MAX_PATH]; const char *q; HANDLE h, m; BYTE *b; DWORD size, v = GetVersion(), o; int r = 1, sep = 0, n; const IMAGE_NT_HEADERS32 *nt;
    if (v & 0x80000000UL) return 0;
    n = (int)ExpandEnvironmentStringsA(lib, x, MAX_PATH); if (n <= 0 || n >= MAX_PATH) return 0;
    for (q = x; *q; q++) if (*q == '\\' || *q == '/' || *q == ':') sep = 1;
    if (sep) lstrcpyA(f, x);
    else { n = (int)GetSystemDirectoryA(f, MAX_PATH); if (n <= 0 || n + lstrlenA(x) + 2 >= MAX_PATH) return 0; lstrcatA(f, "\\"); lstrcatA(f, x); }
    h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return GetFileAttributesA(f) == 0xFFFFFFFFUL && LOBYTE(LOWORD(v)) < 4;
    size = GetFileSize(h, NULL); m = CreateFileMappingA(h, NULL, PAGE_READONLY, 0, 0, NULL); b = m ? (BYTE *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : NULL;
    if (b && size > 1024 && b[0] == 'M' && b[1] == 'Z' && (o = *(DWORD *)(b + 60)) < size - 512 && *(DWORD *)(b + o) == IMAGE_NT_SIGNATURE) {
        nt = (const IMAGE_NT_HEADERS32 *)(b + o); r = 0;
        if (nt->OptionalHeader.MajorSubsystemVersion > LOBYTE(LOWORD(v)) || (nt->OptionalHeader.MajorSubsystemVersion == LOBYTE(LOWORD(v)) && nt->OptionalHeader.MinorSubsystemVersion > HIBYTE(LOWORD(v)))) r = 1;
        o = !r && nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC && nt->OptionalHeader.NumberOfRvaAndSizes > 1 ? rexpf_off(nt, size, nt->OptionalHeader.DataDirectory[1].VirtualAddress) : 0;
        while (o && !r && o < size - sizeof(IMAGE_IMPORT_DESCRIPTOR)) {
            const IMAGE_IMPORT_DESCRIPTOR *d = (const IMAGE_IMPORT_DESCRIPTOR *)(b + o); DWORD dn, t; HMODULE dll; int own = 0;
            if (!d->Name) break;
            dn = rexpf_off(nt, size, d->Name); t = rexpf_off(nt, size, d->OriginalFirstThunk ? d->OriginalFirstThunk : (DWORD)d->FirstThunk);
            if (!dn || !t) break;
            dll = GetModuleHandleA((const char *)(b + dn)); if (!dll) { UINT em = SetErrorMode(SEM_FAILCRITICALERRORS); dll = LoadLibraryA((const char *)(b + dn)); own = 1; SetErrorMode(em); }
            if (!dll) { r = 1; break; }
            for (; !r && t < size - 4 && *(DWORD *)(b + t); t += 4) {
                DWORD i = *(DWORD *)(b + t), no;
                if (i & 0x80000000UL) { if (!GetProcAddress(dll, (LPCSTR)(ULONG_PTR)(i & 0xFFFF))) r = 1; }
                else { no = rexpf_off(nt, size, i); if (no && !GetProcAddress(dll, (LPCSTR)(b + no + 2))) r = 1; }
            }
            if (own) FreeLibrary(dll);
            o += sizeof *d;
        }
    }
    if (b) UnmapViewOfFile(b);
    if (m) CloseHandle(m);
    CloseHandle(h);
    return r;
}
/* k: a service's key Performance, open for reading and writing.  1: moved now */
static int rexpf_move(HKEY k)
{
    char lib[MAX_PATH + 1]; DWORD n = MAX_PATH, t = 0;
    if (RegQueryValueExA(k, "Library", NULL, &t, (BYTE *)lib, &n) != ERROR_SUCCESS || (t != REG_SZ && t != REG_EXPAND_SZ) || !n) return 0;
    lib[n] = 0;
    if (!lib[0] || !rexpf_foreign(lib)) return 0;
    if (RegSetValueExA(k, REXPF_VALUE, 0, t, (const BYTE *)lib, n) != ERROR_SUCCESS) return 0;
    return RegDeleteValueA(k, "Library") == ERROR_SUCCESS;
}
#endif
