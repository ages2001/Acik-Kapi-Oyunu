/*
 * dllhang.c - a DLL whose start does not come back, or falls over: does REX_TRACE say so?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Built once, used twice: DLLHANG.EXE makes a copy of itself, marked as a DLL, HANGDLL.DLL, and loads it.
 * DLLHANG OUT.TXT hang | fall | good
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int c, char **v)
{
    FILE *o; HMODULE m; char d[MAX_PATH], *p; static BYTE b[0x20000]; DWORD n = 0; HANDLE h; IMAGE_NT_HEADERS *nt;
    static const BYTE hang[] = { 0xEB, 0xFE }, fall[] = { 0x33, 0xC0, 0x8B, 0x00 }, good[] = { 0x33, 0xC0, 0x40, 0xC2, 0x0C, 0x00 }; const BYTE *code = good; int len = sizeof good; IMAGE_SECTION_HEADER *s; DWORD at;
    if (c < 3 || !(o = fopen(v[1], "w"))) return 2;
    GetModuleFileNameA(NULL, d, MAX_PATH); h = CreateFileA(d, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); ReadFile(h, b, sizeof b, &n, NULL); CloseHandle(h);
    if (!strcmp(v[2], "hang")) { code = hang; len = sizeof hang; } else if (!strcmp(v[2], "fall")) { code = fall; len = sizeof fall; }
    nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); nt->FileHeader.Characteristics |= IMAGE_FILE_DLL; nt->OptionalHeader.DataDirectory[1].VirtualAddress = nt->OptionalHeader.DataDirectory[1].Size = 0;
    nt->OptionalHeader.ImageBase = 0x30000000; nt->FileHeader.Characteristics &= ~1; nt->OptionalHeader.CheckSum = 0;
    for (s = (IMAGE_SECTION_HEADER *)((BYTE *)&nt->OptionalHeader + nt->FileHeader.SizeOfOptionalHeader), at = nt->OptionalHeader.AddressOfEntryPoint; at < s->VirtualAddress || at >= s->VirtualAddress + s->SizeOfRawData; s++) ;
    memcpy(b + s->PointerToRawData + at - s->VirtualAddress, code, (size_t)len);
    p = strrchr(d, '\\'); strcpy(p + 1, "HANGDLL.DLL"); h = CreateFileA(d, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); WriteFile(h, b, n, &n, NULL); CloseHandle(h);
    fprintf(o, "loading %s (%s)\n", d, v[2]); fflush(o); m = LoadLibraryA(d); fprintf(o, "back: %p, error %lu\n", (void *)m, GetLastError()); fclose(o); return m == NULL;
}
