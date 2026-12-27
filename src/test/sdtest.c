/*
 * sdtest.c - RetroExtender probe: SDDL conversions
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * SDTEST output-file DLL
 *
 * Converts SID strings and security descriptor strings with the DLL named
 * (ADVAPI32.DLL of a system that has them, or REXSHIM.DLL) and back, and
 * writes each result as text and as bytes, so two systems' answers compare,
 * and whether a mutex can be made with the descriptor.  (REXSHIM leaves the
 * mandatory labels of Windows Vista, "ML", out: a mutex with one is refused on
 * NT 3.1, error 1314.)
 */
#include <windows.h>
#include <stdio.h>

typedef BOOL (WINAPI *S2S)(LPCWSTR, PSID *);
typedef BOOL (WINAPI *SS2)(PSID, LPWSTR *);
typedef BOOL (WINAPI *D2S)(LPCWSTR, DWORD, PVOID *, PULONG);
typedef BOOL (WINAPI *SD2)(PVOID, DWORD, DWORD, LPWSTR *, PULONG);
static FILE *out;
static void pw(const WCHAR *w) { for (; w && *w; w++) fputc(*w < 128 ? (char)*w : '?', out); }
static void hex(const BYTE *b, unsigned n) { unsigned i; for (i = 0; i < n; i++) fprintf(out, "%02x", b[i]); }
int main(int argc, char **argv)
{
    static const WCHAR *sids[] = { L"WD", L"SY", L"BA", L"LW", L"AC", L"S-1-5-21-1-2-3-500", L"S-1-0x123456789ABC-7", L"DA", L"S-1-5", L"XX" };
    static const WCHAR *sds[] = { L"D:(A;;GA;;;WD)", L"S:(ML;;NW;;;LW)", L"O:BAG:SYD:PAI(A;OICI;FA;;;SY)(A;;0x1200a9;;;BU)(D;;GW;;;AN)",
                                  L"D:(A;;GA;;;WD)S:(ML;;NW;;;LW)", L"D:NO_ACCESS_CONTROL", L"D:(OA;;CR;;;WD)", L"D:(A;;GA;;;DA)" };
    HMODULE m; S2S s2s; SS2 ss2; D2S d2s; SD2 sd2; int i;
    if (argc < 3) { printf("SDTEST output-file DLL\n"); return 2; }
    out = fopen(argv[1], "w");
    if (!out) return 2;
    m = LoadLibraryA(argv[2]);
    if (!m) { fprintf(out, "%s: not loaded %lu\n", argv[2], GetLastError()); return 1; }
    s2s = (S2S)GetProcAddress(m, "ConvertStringSidToSidW");
    ss2 = (SS2)GetProcAddress(m, "ConvertSidToStringSidW");
    d2s = (D2S)GetProcAddress(m, "ConvertStringSecurityDescriptorToSecurityDescriptorW");
    sd2 = (SD2)GetProcAddress(m, "ConvertSecurityDescriptorToStringSecurityDescriptorW");
    fprintf(out, "SDTEST %s host 0x%08lx\n", argv[2], (unsigned long)GetVersion());
    for (i = 0; s2s && i < 10; i++) {
        PSID p = NULL; LPWSTR w = NULL; BOOL r;
        SetLastError(0); r = s2s(sids[i], &p);
        fprintf(out, "sid "); pw(sids[i]); fprintf(out, " -> %d err %lu ", r, GetLastError());
        if (r) { hex((BYTE *)p, 8 + 4 * ((BYTE *)p)[1]); if (ss2 && ss2(p, &w)) { fprintf(out, " back "); pw(w); LocalFree(w); } LocalFree(p); }
        fprintf(out, "\n");
    }
    for (i = 0; d2s && i < 7; i++) {
        PVOID sd = NULL; ULONG n = 0; LPWSTR w = NULL; BOOL r;
        SetLastError(0); r = d2s(sds[i], 1, &sd, &n);
        fprintf(out, "sd "); pw(sds[i]); fprintf(out, " -> %d err %lu size %lu ", r, GetLastError(), n);
        if (r) { hex((BYTE *)sd, n); if (sd2 && sd2(sd, 1, 0x1F, &w, NULL)) { fprintf(out, " back "); pw(w); LocalFree(w); }
            { SECURITY_ATTRIBUTES a; HANDLE h; a.nLength = sizeof a; a.lpSecurityDescriptor = sd; a.bInheritHandle = FALSE; SetLastError(0); h = CreateMutexA(&a, FALSE, NULL); fprintf(out, h ? " mutex yes" : " mutex NO (%lu)", GetLastError()); if (h) CloseHandle(h); }
            LocalFree(sd); }
        fprintf(out, "\n");
    }
    fclose(out);
    return 0;
}
