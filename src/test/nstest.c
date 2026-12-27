/* nstest.c - probe: private namespaces for kernel objects (batch 344)  by the Retro Driver Consortium (initial development: ages2001)
 * two aliases for one boundary meet the same object; another boundary does not; NSTEST.TXT has the answers */
#include <windows.h>
#include <stdio.h>
typedef HANDLE (WINAPI *P1)(LPCWSTR, ULONG); typedef BOOL (WINAPI *P2)(HANDLE *, PSID); typedef HANDLE (WINAPI *P3)(LPSECURITY_ATTRIBUTES, LPVOID, LPCWSTR); typedef HANDLE (WINAPI *P4)(LPVOID, LPCWSTR); typedef BOOLEAN (WINAPI *P5)(HANDLE, ULONG); typedef void (WINAPI *P6)(HANDLE);
static FILE *o; static int bad;
static void ok(int c, const char *t) { if (!c) bad++; fprintf(o, "%s %s (%lu)\n", c ? "ok  " : "FAIL", t, GetLastError()); }
int main(void)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"); P1 cb = (P1)GetProcAddress(k, "CreateBoundaryDescriptorW"); P2 as = (P2)GetProcAddress(k, "AddSIDToBoundaryDescriptor"); P3 cn = (P3)GetProcAddress(k, "CreatePrivateNamespaceW"); P4 on = (P4)GetProcAddress(k, "OpenPrivateNamespaceW"); P5 cl = (P5)GetProcAddress(k, "ClosePrivateNamespace"); P6 db = (P6)GetProcAddress(k, "DeleteBoundaryDescriptor");
    static BYTE all[] = { 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 }, none[] = { 1, 1, 0, 0, 0, 0, 0, 5, 99, 0, 0, 0 }; HANDLE b, c, n1, n2, n3, h, g; char *p, *q;
    o = fopen("NSTEST.TXT", "w"); if (!o) return 1;
    if (!cb || !as || !cn || !on || !cl || !db) { fprintf(o, "not there\n"); fclose(o); return 1; }
    b = cb(L"RexTestBoundary", 0); ok(b != NULL, "a boundary"); ok(as(&b, all), "for everybody");
    SetLastError(0); ok(on(b, L"early") == NULL && GetLastError() == ERROR_PATH_NOT_FOUND, "no namespace yet: 3");
    n1 = cn(NULL, b, L"RexWriter"); ok(n1 != NULL, "a namespace");
    SetLastError(0); ok(cn(NULL, b, L"RexOther") == NULL && GetLastError() == ERROR_ALREADY_EXISTS, "a second time: 183");
    n2 = on(b, L"RexReader"); ok(n2 != NULL, "opened with another alias");
    h = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, L"RexWriter\\Block"); ok(h != NULL, "a section in it"); p = h ? MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, 0) : NULL; if (p) lstrcpyA(p, "seen");
    g = OpenFileMappingA(FILE_MAP_READ, FALSE, "rexreader\\Block"); ok(g != NULL, "found by the other alias"); q = g ? MapViewOfFile(g, FILE_MAP_READ, 0, 0, 0) : NULL; ok(q && !lstrcmpA(q, "seen"), "the same memory");
    SetLastError(0); ok(OpenFileMappingW(FILE_MAP_READ, FALSE, L"Block") == NULL, "not outside of it");
    c = cb(L"RexTestBoundary2", 0); n3 = cn(NULL, c, L"RexThird"); ok(n3 != NULL, "another boundary, another namespace"); ok(OpenFileMappingW(FILE_MAP_READ, FALSE, L"RexThird\\Block") == NULL, "without the section");
    if (!(GetVersion() & 0x80000000UL)) { HANDLE d = cb(L"RexTestBoundary3", 0); as(&d, none); SetLastError(0); ok(cn(NULL, d, L"RexNo") == NULL && GetLastError() == ERROR_ACCESS_DENIED, "an account that is not ours: 5"); db(d); }
    ok(cl(n1, 0) && cl(n2, 0) && cl(n3, 0), "closed"); SetLastError(0); ok(!on(b, L"late") && GetLastError() == ERROR_PATH_NOT_FOUND, "gone: 3"); db(b); db(c);
    fprintf(o, "%d failed\n", bad); fclose(o); return bad != 0;
}
