/*
 * oltest.c - RetroExtender probe: does OLE start?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * OLTEST output-file [o]
 *
 * Calls CoInitialize, then (with "o") OleInitialize, printing each result
 * and the time it took, flushing the file before every call - a call that
 * never returns leaves the line before it.  Delphi programs call
 * OleInitialize in TApplication.Create; HxD 2.5 hung there on NT 3.51.
 */
#include <windows.h>
#include <stdio.h>

typedef HRESULT (WINAPI *P_CI)(LPVOID);
int main(int argc, char **argv)
{
    FILE *o; HMODULE ole; P_CI ci, oi; DWORD t; HRESULT hr;
    if (argc < 2 || (o = fopen(argv[1], "w")) == NULL) return 2;
    fprintf(o, "OLTEST version %08lx\n", GetVersion()); fflush(o);
    ole = LoadLibraryA("OLE32.DLL");
    fprintf(o, "OLE32 %p\n", (void *)ole); fflush(o);
    if (!ole) { fclose(o); return 1; }
    ci = (P_CI)GetProcAddress(ole, "CoInitialize"); oi = (P_CI)GetProcAddress(ole, "OleInitialize");
    fprintf(o, "calling CoInitialize\n"); fflush(o);
    t = GetTickCount(); hr = ci ? ci(NULL) : E_FAIL;
    fprintf(o, "CoInitialize %08lx in %lu ms\n", (unsigned long)hr, GetTickCount() - t); fflush(o);
    if (argc > 2 && argv[2][0] == 'o') {
        fprintf(o, "calling OleInitialize\n"); fflush(o);
        t = GetTickCount(); hr = oi ? oi(NULL) : E_FAIL;
        fprintf(o, "OleInitialize %08lx in %lu ms\n", (unsigned long)hr, GetTickCount() - t); fflush(o);
    }
    fclose(o);
    return 0;
}
