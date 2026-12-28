/*
 * shimapi282.c - REXSHIM batch 282: Media Foundation's classes where the system has none
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Media Foundation came with Windows Vista.  Before it RetroExtender gives a
 * program its own MFPLAT, MF, MFREADWRITE and RTWORKQ (Wine's, tools/mkwine.sh);
 * the decoders, converters and file formats are in REXMF.DLL (tools/mkmedia.sh)
 * and MP3DMOD.DLL.  Programs reach those in two ways: by class (browsers create
 * the H.264 and AAC decoders with CoCreateInstance) and through the registry
 * (MFTEnumEx, the source resolver).  So, the first time one of them is wanted,
 * they are registered, once per system, as Windows' own are; MFPLAT.DLL asks for
 * it too (RexMfSetup, src/wine/mfplat_late.c).
 */
#include <windows.h>
#include "rexshare.h"
#include "rex.h"
#include "shimhost.h"
#define REXAPI

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

#define M282_NOTREG ((HRESULT)0x80040154L)      /* REGDB_E_CLASSNOTREG */
#define M282_REV    "1"                         /* another registration than before: count it up */

static const char *const dll282[] = { "MF.DLL", "MFREADWRITE.DLL", "REXMF.DLL", "MP3DMOD.DLL" };
enum { D_MF, D_RW, D_REX, D_MP3, D_N };
static const struct { GUID id; BYTE dll; } cls282[] = {
    { { 0x62CE7E72UL, 0x4C71, 0x4D20, { 0xB1, 0x5D, 0x45, 0x28, 0x31, 0xA8, 0x7D, 0x9D } }, D_REX },      /* H.264 decoder */
    { { 0x32D186A7UL, 0x218F, 0x4C75, { 0x88, 0x76, 0xDD, 0x77, 0x27, 0x3A, 0x89, 0x99 } }, D_REX },      /* AAC decoder */
    { { 0x2EEB4ADFUL, 0x4578, 0x4D10, { 0xBC, 0xA7, 0xBB, 0x95, 0x5F, 0x56, 0x32, 0x0A } }, D_REX },      /* Windows Media Audio decoder */
    { { 0x82D353DFUL, 0x90BD, 0x4382, { 0x8B, 0xC2, 0x3F, 0x61, 0x92, 0xB7, 0x6E, 0x34 } }, D_REX },      /* Windows Media Video decoder */
    { { 0xF447B69EUL, 0x1884, 0x4A7E, { 0x80, 0x55, 0x34, 0x6F, 0x74, 0xD6, 0xED, 0xB3 } }, D_REX },      /* resampler */
    { { 0x98230571UL, 0x0087, 0x4204, { 0xB0, 0x20, 0x32, 0x82, 0x53, 0x8E, 0x57, 0xD3 } }, D_REX },      /* colour converter */
    { { 0x88753B26UL, 0x5B24, 0x49BD, { 0xB2, 0xE7, 0x0C, 0x44, 0x5C, 0x78, 0xC9, 0x82 } }, D_REX },      /* video processor */
    { { 0x271C3902UL, 0x6095, 0x4C45, { 0xA2, 0x2F, 0x20, 0x09, 0x18, 0x16, 0xEE, 0x9E } }, D_REX },      /* MPEG-4 files */
    { { 0x7AFA253EUL, 0xF823, 0x42F6, { 0xA5, 0xD9, 0x71, 0x4B, 0xDE, 0x46, 0x74, 0x12 } }, D_REX },      /* AVI files */
    { { 0x42C9B9F5UL, 0x16FC, 0x47EF, { 0xAF, 0x22, 0xDA, 0x05, 0xF7, 0xC8, 0x42, 0xE3 } }, D_REX },      /* WAV files */
    { { 0xA82E50BAUL, 0x8E92, 0x41EB, { 0x9D, 0xF2, 0x43, 0x3F, 0x50, 0xEC, 0x29, 0x93 } }, D_REX },      /* MP3 files */
    { { 0x41457294UL, 0x644C, 0x4298, { 0xA2, 0x8A, 0xBD, 0x69, 0xF2, 0xC0, 0xCF, 0x3B } }, D_REX },      /* Windows Media files */
    { { 0xBBEEA841UL, 0x0A63, 0x4F52, { 0xA7, 0xAB, 0xA9, 0xB3, 0xA8, 0x4E, 0xD3, 0x8A } }, D_MP3 },      /* MP3 decoder */
    { { 0x477EC299UL, 0x1421, 0x4BDD, { 0x97, 0x1F, 0x7C, 0xCB, 0x93, 0x3F, 0x21, 0xAD } }, D_MF },       /* file: */
    { { 0x9EC4B4F9UL, 0x3029, 0x45AD, { 0x94, 0x7B, 0x34, 0x4D, 0xE2, 0xA2, 0x49, 0xE2 } }, D_MF },       /* http:, https: */
    { { 0x48E2ED0FUL, 0x98C2, 0x4A37, { 0xBE, 0xD5, 0x16, 0x63, 0x12, 0xDD, 0xD8, 0x3F } }, D_RW }        /* source reader and sink writer */
};
#define N282 ((int)(sizeof cls282 / sizeof cls282[0]))

static int same282(const GUID *a, const GUID *b) { const DWORD *x = (const DWORD *)a, *y = (const DWORD *)b; return x[0] == y[0] && x[1] == y[1] && x[2] == y[2] && x[3] == y[3]; }
static HMODULE need282(int k)                            /* the DLL, prepared for this system (REXCORE: beside the program or in RT\) */
{
    typedef HMODULE (WINAPI *ND)(LPCSTR);
    static HMODULE m[D_N]; HMODULE core; ND nd;
    if (m[k]) return m[k];
    core = GetModuleHandleA("REXCORE.DLL");
    nd = core ? (ND)GetProcAddress(core, "RexNeedDll") : NULL;
    m[k] = nd ? nd(dll282[k]) : NULL;
    if (!m[k]) rexsh_trace("Media Foundation: DLL not there", dll282[k], GetLastError(), 0);
    return m[k];
}
/* is it registered, by this version, with files that are there?  A Media Foundation of the system's counts. */
static int have282(void)
{
    static const char key[] = "CLSID\\{62CE7E72-4C71-4D20-B15D-452831A87D9D}\\InprocServer32";
    char p[MAX_PATH], q[MAX_PATH], t[8]; DWORD n = sizeof p, ty; HKEY h; int ok;
    if (RegOpenKeyExA(HKEY_CLASSES_ROOT, key, 0, KEY_READ, &h) != ERROR_SUCCESS) return 0;
    ok = RegQueryValueExA(h, NULL, NULL, &ty, (BYTE *)p, &n) == ERROR_SUCCESS && n > 1;
    RegCloseKey(h);
    if (!ok) return 0;
    p[MAX_PATH - 1] = 0;
    if (p[0] && p[1] == ':' && GetFileAttributesA(p) == 0xFFFFFFFFUL) return 0;      /* RetroExtender was somewhere else then */
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Com", 0, KEY_READ, &h) != ERROR_SUCCESS) return 1;
    n = sizeof q; ok = RegQueryValueExA(h, "REXMF.DLL", NULL, &ty, (BYTE *)q, &n) == ERROR_SUCCESS;                /* ours? */
    n = sizeof t; t[0] = 0;
    if (ok) ok = RegQueryValueExA(h, "MediaFoundation", NULL, &ty, (BYTE *)t, &n) != ERROR_SUCCESS || lstrcmpA(t, M282_REV);
    RegCloseKey(h);
    return !ok;
}
/* HKLM\Software\RetroExtender\Com is REXUNINS's list (REXLDR /UNREGCOM) */
REXAPI void WINAPI rex_RexMfSetup(void)
{
    static LONG once; char p[MAX_PATH]; HKEY h = NULL; DWORD disp; int i; HANDLE mx;
    if (InterlockedExchange(&once, 1)) return;
    mx = rexl_share_mutex("RetroExtenderMediaFoundation");
    if (mx) WaitForSingleObject(mx, 120000);
    if (!have282()) {
        RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Com", 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &h, &disp);
        for (i = 0; i < D_N; i++) {
            HMODULE m = need282(i); HRESULT (WINAPI *reg)(void) = m ? (HRESULT (WINAPI *)(void))GetProcAddress(m, "DllRegisterServer") : NULL;
            if (!reg) continue;
            rexsh_trace("Media Foundation: registered", dll282[i], (DWORD)reg(), 0);
            if (h && GetModuleFileNameA(m, p, sizeof p)) RegSetValueExA(h, dll282[i], 0, REG_SZ, (const BYTE *)p, (DWORD)lstrlenA(p) + 1);
        }
        if (h) { RegSetValueExA(h, "MediaFoundation", 0, REG_SZ, (const BYTE *)M282_REV, sizeof M282_REV); RegCloseKey(h); }
    }
    if (mx) { ReleaseMutex(mx); CloseHandle(mx); }
}
/* the class object of one of these classes; REGDB_E_CLASSNOTREG for any other (shimapi280.c) */
HRESULT rexsh_mf_class(const GUID *clsid, const GUID *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(const GUID *, const GUID *, void **);
    int k; HMODULE m; P get; HRESULT hr;
    for (k = 0; k < N282 && !same282(&cls282[k].id, clsid); k++) {}
    if (k == N282 || (m = need282(cls282[k].dll)) == NULL || (get = (P)GetProcAddress(m, "DllGetClassObject")) == NULL) return M282_NOTREG;
    rex_RexMfSetup();
    hr = get(clsid, iid, out);
    rexsh_trace("Media Foundation class", dll282[cls282[k].dll], clsid->Data1, (DWORD)hr);
    return hr == (HRESULT)0x80040111L ? M282_NOTREG : hr;         /* CLASS_E_CLASSNOTAVAILABLE */
}
