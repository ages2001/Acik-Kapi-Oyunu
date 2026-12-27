/*
 * resdll.c - RetroExtender: a DLL of resources only, without a relocation
 *            table, whose address is taken (rexpe_no_fixups, rexpe_mark)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   RESDLL REXLDR.EXE FOLDER
 *
 * Makes such a DLL in FOLDER, with this program's own base address, and loads
 * it as it is: NT 3.1 refuses it (error 193), later systems do not.  Another
 * one is prepared by REXLDR; it must load and its resource must be right.
 * (Another, because NT 3.1 keeps a DLL whose load failed in the process and
 * gives that to the next load of the same name.)  The same marked for Windows
 * 6.1 shows that the version in the header is nothing a DLL is refused for.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int ok, bad;
static void is(const char *what, long got, long want)
{
    if (got == want) { ok++; printf("ok   %s\n", what); } else { bad++; printf("FAIL %s: %ld, not %ld\n", what, got, want); }
}

/* headers, one section .rsrc at 1000h: type 10 (RCDATA), name 1, "REX!" */
static int make(const char *f, DWORD base, int major, int minor)
{
    static BYTE b[0x600]; IMAGE_DOS_HEADER *d = (IMAGE_DOS_HEADER *)b; IMAGE_NT_HEADERS *n = (IMAGE_NT_HEADERS *)(b + 0x80);
    IMAGE_SECTION_HEADER *s = (IMAGE_SECTION_HEADER *)(n + 1); DWORD *r = (DWORD *)(b + 0x400), w; HANDLE h; BOOL g;
    memset(b, 0, sizeof b);
    d->e_magic = 0x5A4D; d->e_lfanew = 0x80;
    n->Signature = 0x4550; n->FileHeader.Machine = 0x14C; n->FileHeader.NumberOfSections = 1;
    n->FileHeader.SizeOfOptionalHeader = sizeof n->OptionalHeader; n->FileHeader.Characteristics = 0x2102;      /* DLL, 32 bits, runnable; not "stripped" */
    n->OptionalHeader.Magic = 0x10B; n->OptionalHeader.SizeOfInitializedData = 0x200; n->OptionalHeader.BaseOfCode = n->OptionalHeader.BaseOfData = 0x1000;
    n->OptionalHeader.ImageBase = base; n->OptionalHeader.SectionAlignment = 0x1000; n->OptionalHeader.FileAlignment = 0x200;
    n->OptionalHeader.MajorOperatingSystemVersion = 4; n->OptionalHeader.MajorSubsystemVersion = (WORD)major; n->OptionalHeader.MinorSubsystemVersion = (WORD)minor;
    n->OptionalHeader.SizeOfImage = 0x2000; n->OptionalHeader.SizeOfHeaders = 0x400; n->OptionalHeader.Subsystem = 2; n->OptionalHeader.NumberOfRvaAndSizes = 16;
    n->OptionalHeader.DataDirectory[2].VirtualAddress = 0x1000; n->OptionalHeader.DataDirectory[2].Size = 0x5C;
    memcpy(s->Name, ".rsrc", 5); s->Misc.VirtualSize = 0x5C; s->VirtualAddress = 0x1000; s->SizeOfRawData = 0x200; s->PointerToRawData = 0x400; s->Characteristics = 0x40000040UL;
    r[3] = 0x10000; r[4] = 10; r[5] = 0x80000018UL;
    r[9] = 0x10000; r[10] = 1; r[11] = 0x80000030UL;
    r[15] = 0x10000; r[16] = 0x409; r[17] = 0x48;
    r[18] = 0x1058; r[19] = 4; memcpy(r + 22, "REX!", 4);
    SetFileAttributesA(f, FILE_ATTRIBUTE_NORMAL);
    h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    g = WriteFile(h, b, sizeof b, &w, NULL); CloseHandle(h);
    return g && w == sizeof b;
}

static int right(HMODULE m)                       /* the resource is there and is what was written */
{
    HRSRC r = FindResourceA(m, MAKEINTRESOURCE(1), MAKEINTRESOURCE(10)); HGLOBAL g = r ? LoadResource(m, r) : NULL; const char *p = g ? (const char *)LockResource(g) : NULL;
    return p && SizeofResource(m, r) == 4 && !memcmp(p, "REX!", 4);
}

static int prep(const char *ldr, const char *f)
{
    STARTUPINFOA si; PROCESS_INFORMATION pi; char c[2 * MAX_PATH]; DWORD x = 99;
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    wsprintfA(c, "%s /PREP %s", ldr, f);
    if (!CreateProcessA(ldr, c, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return -1;
    WaitForSingleObject(pi.hProcess, 60000); GetExitCodeProcess(pi.hProcess, &x); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return (int)x;
}

int main(int c, char **v)
{
    static const struct { const char *file, *second; int major, minor; } T[] = { { "RESA.DLL", "RESA2.DLL", 3, 10 }, { "RESB.DLL", "RESB2.DLL", 6, 1 } };
    int i; HMODULE m; char f[MAX_PATH], w[80]; DWORD own = (DWORD)GetModuleHandleA(NULL);
    if (c < 3) { printf("RESDLL REXLDR.EXE FOLDER\n"); return 2; }
    SetErrorMode(SEM_FAILCRITICALERRORS);
    for (i = 0; i < 2; i++) {
        wsprintfA(f, "%s\\%s", v[2], T[i].file);
        is("made", make(f, own, T[i].major, T[i].minor), 1);
        m = LoadLibraryA(f);
        printf("     %s, base %lx, marked %d.%d, as it is: %lx, error %lu\n", T[i].file, own, T[i].major, T[i].minor, (DWORD)m, m ? 0 : GetLastError());
        if (m) { is("its resource", right(m), 1); FreeLibrary(m); }
        DeleteFileA(f);
        wsprintfA(f, "%s\\%s", v[2], T[i].second);
        is("made again", make(f, own, T[i].major, T[i].minor), 1);
        printf("     REXLDR /PREP: %d\n", prep(v[1], f));
        m = LoadLibraryA(f);
        wsprintfA(w, "loads after that (error %lu)", m ? 0 : GetLastError()); is(w, m != NULL, 1);
        if (m) { is("its resource", right(m), 1); is("freed", FreeLibrary(m) != 0, 1); }
        DeleteFileA(f);
    }
    printf("%d right, %d wrong\n", ok, bad);
    return bad != 0;
}
