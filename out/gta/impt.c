/* impt.c : (own test program) carries the import table of another program - names only, none of its code - and says what was found.
 *   IMPT [OUT.TXT]
 * That this code runs at all means that the system's loader found every function of the import table.  The names in the
 * section ".names" are looked up at run time as that program would: LoadLibrary, GetProcAddress. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int c, char **v)
{
    BYTE *b = (BYTE *)GetModuleHandleA(NULL); IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + *(DWORD *)(b + 60)); IMAGE_SECTION_HEADER *s = (IMAGE_SECTION_HEADER *)((BYTE *)&nt->OptionalHeader + nt->FileHeader.SizeOfOptionalHeader);
    char out[260], m[1500]; FILE *o; int i, n = 0, z = 0, dl = 0, dn = 0, rn = 0, rz = 0; char *q = NULL, *title = "?"; HMODULE h; m[0] = 0;
    if (c > 1) strcpy(out, v[1]); else { GetModuleFileNameA(NULL, out, 250); strcpy(strrchr(out, '.'), ".TXT"); }
    o = fopen(out, "w"); if (!o) return 3;
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++) if (!memcmp(s[i].Name, ".names", 7)) q = (char *)b + s[i].VirtualAddress;
    if (q) { title = q; q += strlen(q) + 1; }
    while (q && *q == '@') {            /* @dll thunkrva count */
        char dll[64]; DWORD rva; int k, w, bad = 0; sscanf(q + 1, "%s %lx %d", dll, &rva, &w); q += strlen(q) + 1; dl++;
        for (k = 0; k < w; k++) if (!((DWORD *)(b + rva))[k]) bad++;
        n += w; z += bad; fprintf(o, "imports %-14s %3d functions, %d empty\n", dll, w, bad);
    }
    while (q && *q == '!') {            /* !dll, then names, then an empty one */
        char *d = q + 1; h = LoadLibraryA(d); dn++; if (!h) fprintf(o, "run time: %s NOT FOUND, error %lu\n", d, GetLastError());
        for (q += strlen(q) + 1; *q; q += strlen(q) + 1) { rn++; if (!h || !GetProcAddress(h, q)) { rz++; fprintf(o, "run time: %s!%s NOT FOUND\n", d, q); if (strlen(m) < 900) { strcat(m, "\n"); strcat(m, d); strcat(m, "!"); strcat(m, q); } } }
        q++;
    }
    fprintf(o, "%s: import table %d DLLs, %d functions, %d empty; at run time %d DLLs, %d functions, %d not found\n", title, dl, n, z, dn, rn, rz); fclose(o);
    { char w[2000]; sprintf(w, "%s\n\nImport table: %d functions of %d DLLs, %d missing\nLooked up at run time: %d functions of %d DLLs, %d missing%s", title, n, dl, z, rn, dn, rz, m); MessageBoxA(NULL, w, "Function list test (not the game)", MB_OK | (z || rz ? MB_ICONEXCLAMATION : MB_ICONINFORMATION)); }
    return z || rz;
}
