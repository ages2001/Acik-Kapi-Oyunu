/*
 * shimapi280.c - REXSHIM batch 280: DirectShow where the system has none
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.x, NT 4.0 and 95 come without DirectShow (ActiveMovie,
 * DirectX Media): CoCreateInstance(CLSID_FilterGraph) finds no class, and a
 * game shows none of its films.  RetroExtender has the classes in DLLs of its
 * own (Wine's QUARTZ, DEVENUM, QEDIT, ... and REXMEDIA with the file formats
 * and codecs - tools/mkwine.sh, tools/mkmedia.sh).  The first time a program
 * asks for one of them on such a system
 *
 *   - the DLL is put into RetroExtender's RT\ folder, prepared for this system
 *     (REXCORE's RexNeedDll), and
 *   - all of them are registered, once per system, as Windows' own are: the
 *     graph builder takes splitters and decoders from the registry, together
 *     with those a program installs itself.
 *
 * A system with a DirectShow of its own keeps it: nothing here is reached,
 * for its CoCreateInstance finds the class.
 */
#include <windows.h>
#include "rexshare.h"
#include "rex.h"
#include "shimhost.h"
#define REXAPI

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

#define M280_NOTREG ((HRESULT)0x80040154L)      /* REGDB_E_CLASSNOTREG */
#define M280_REV    "1"                         /* another registration than before: count it up */

static const char *const dll280[] = { "DEVENUM.DLL", "QUARTZ.DLL", "REXMEDIA.DLL", "QEDIT.DLL", "QCAP.DLL", "AMSTREAM.DLL", "QASF.DLL", "AVIFIL32.DLL" };
enum { D_ENUM, D_QUARTZ, D_MEDIA, D_EDIT, D_CAP, D_AMS, D_ASF, D_AVI, D_N };

static const struct { GUID id; BYTE dll; } cls280[] = {
    { { 0xE436EBB3UL, 0x524F, 0x11CE, { 0x9F, 0x53, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70 } }, D_QUARTZ },     /* FilterGraph (the first: "is there a DirectShow?") */
    { { 0xE436EBB8UL, 0x524F, 0x11CE, { 0x9F, 0x53, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70 } }, D_QUARTZ },     /* FilterGraphNoThread */
    { { 0xE436EBB1UL, 0x524F, 0x11CE, { 0x9F, 0x53, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70 } }, D_QUARTZ },     /* SystemClock */
    { { 0xE436EBB2UL, 0x524F, 0x11CE, { 0x9F, 0x53, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70 } }, D_QUARTZ },     /* FilterMapper */
    { { 0xE436EBB5UL, 0x524F, 0x11CE, { 0x9F, 0x53, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70 } }, D_QUARTZ },     /* AsyncReader */
    { { 0xCDA42200UL, 0xBD88, 0x11D0, { 0xBD, 0x4E, 0x00, 0xA0, 0xC9, 0x11, 0xCE, 0x86 } }, D_QUARTZ },     /* FilterMapper2 */
    { { 0x1E651CC0UL, 0xB199, 0x11D0, { 0x82, 0x12, 0x00, 0xC0, 0x4F, 0xC3, 0x2C, 0x45 } }, D_QUARTZ },     /* MemoryAllocator */
    { { 0x060AF76CUL, 0x68DD, 0x11D0, { 0x8F, 0xC1, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0x9D } }, D_QUARTZ },     /* SeekingPassThru */
    { { 0xCF49D4E0UL, 0x1115, 0x11CE, { 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70 } }, D_QUARTZ },     /* AVI Decompressor */
    { { 0x79376820UL, 0x07D0, 0x11CF, { 0xA2, 0x4D, 0x00, 0x20, 0xAF, 0xD7, 0x97, 0x67 } }, D_QUARTZ },     /* DirectSound renderer */
    { { 0xE30629D1UL, 0x27E5, 0x11CE, { 0x87, 0x5D, 0x00, 0x60, 0x8C, 0xB7, 0x80, 0x66 } }, D_QUARTZ },     /* waveOut renderer */
    { { 0x70E102B0UL, 0x5556, 0x11CE, { 0x97, 0xC0, 0x00, 0xAA, 0x00, 0x55, 0x59, 0x5A } }, D_QUARTZ },     /* VideoRenderer */
    { { 0x6BC1CFFAUL, 0x8FC1, 0x4261, { 0xAC, 0x22, 0xCF, 0xB4, 0xCC, 0x38, 0xDB, 0x50 } }, D_QUARTZ },     /* VideoRendererDefault */
    { { 0x6A08CF80UL, 0x0E18, 0x11CF, { 0xA2, 0x4D, 0x00, 0x20, 0xAF, 0xD7, 0x97, 0x67 } }, D_QUARTZ },     /* ACM Wrapper */
    { { 0xB87BEB7BUL, 0x8D29, 0x423F, { 0xAE, 0x4D, 0x65, 0x82, 0xC1, 0x01, 0x75, 0xAC } }, D_QUARTZ },     /* VideoMixingRenderer (7) */
    { { 0x51B4ABF3UL, 0x748F, 0x4E3B, { 0xA2, 0x76, 0xC8, 0x28, 0x33, 0x0E, 0x92, 0x6A } }, D_QUARTZ },     /* VideoMixingRenderer9 */
    { { 0x99D54F63UL, 0x1A69, 0x41AE, { 0xAA, 0x4D, 0xC9, 0x76, 0xEB, 0x3F, 0x07, 0x13 } }, D_QUARTZ },     /* AllocPresenter */
    { { 0x336475D0UL, 0x942A, 0x11CE, { 0xA8, 0x70, 0x00, 0xAA, 0x00, 0x2F, 0xEA, 0xB5 } }, D_QUARTZ },     /* MPEG-I Stream Splitter */
    { { 0x1B544C20UL, 0xFD0B, 0x11CE, { 0x8C, 0x63, 0x00, 0xAA, 0x00, 0x44, 0xB5, 0x1E } }, D_QUARTZ },     /* AVI Splitter */
    { { 0xD51BD5A1UL, 0x7548, 0x11CF, { 0xA5, 0x20, 0x00, 0x80, 0xC7, 0x7E, 0xF5, 0x8A } }, D_QUARTZ },     /* Wave Parser */
    { { 0x4A2286E0UL, 0x7BEF, 0x11CE, { 0x9B, 0xD9, 0x00, 0x00, 0xE2, 0x02, 0x59, 0x9C } }, D_QUARTZ },     /* MPEG Audio Decoder */
    { { 0xFEB50740UL, 0x7BEF, 0x11CE, { 0x9B, 0xD9, 0x00, 0x00, 0xE2, 0x02, 0x59, 0x9C } }, D_QUARTZ },     /* MPEG Video Decoder */
    { { 0x62BE5D10UL, 0x60EB, 0x11D0, { 0xBD, 0x3B, 0x00, 0xA0, 0xC9, 0x11, 0xCE, 0x86 } }, D_ENUM },       /* SystemDeviceEnum */
    { { 0x4315D437UL, 0x5B8C, 0x11D0, { 0xBD, 0x3B, 0x00, 0xA0, 0xC9, 0x11, 0xCE, 0x86 } }, D_ENUM },       /* CDeviceMoniker */
    { { 0xF9D8D64EUL, 0xA144, 0x47DC, { 0x8E, 0xE0, 0xF5, 0x34, 0x98, 0x37, 0x2C, 0x29 } }, D_MEDIA },      /* every file format */
    { { 0x272BFBFBUL, 0x50D0, 0x4078, { 0xB6, 0x00, 0x1E, 0x95, 0x9C, 0x30, 0x13, 0x37 } }, D_MEDIA },      /* what QUARTZ.DLL's splitters and decoders are made of */
    { { 0xC9F285F8UL, 0x4380, 0x4121, { 0x97, 0x1F, 0x49, 0xA9, 0x53, 0x16, 0xC2, 0x7B } }, D_MEDIA },
    { { 0x5ED2E5F6UL, 0xBF3E, 0x4180, { 0x83, 0xA4, 0x48, 0x47, 0xCC, 0x5B, 0x4E, 0xA3 } }, D_MEDIA },
    { { 0x84CD8E3EUL, 0xB221, 0x434A, { 0x88, 0x82, 0x9D, 0x6C, 0x8D, 0xF4, 0x90, 0xE1 } }, D_MEDIA },
    { { 0xA8EDBF98UL, 0x2442, 0x42C5, { 0x85, 0xA1, 0xAB, 0x05, 0xA5, 0x80, 0xDF, 0x53 } }, D_MEDIA },
    { { 0x3F839EC7UL, 0x5EA6, 0x49E1, { 0x80, 0xC2, 0x1E, 0xA3, 0x00, 0xF8, 0xB0, 0xE0 } }, D_MEDIA },
    { { 0x38BE3000UL, 0xDBF4, 0x11D0, { 0x86, 0x0E, 0x00, 0xA0, 0x24, 0xCF, 0xEF, 0x6D } }, D_MEDIA },      /* MPEG Layer-3 Decoder */
    { { 0x78530B75UL, 0x61F9, 0x11D2, { 0x8C, 0xAD, 0x00, 0xA0, 0x24, 0x58, 0x09, 0x02 } }, D_EDIT },       /* AMTimeline */
    { { 0x65BD0711UL, 0x24D2, 0x4FF7, { 0x93, 0x24, 0xED, 0x2E, 0x5D, 0x3A, 0xBA, 0xFA } }, D_EDIT },       /* MediaDet */
    { { 0xC1F400A4UL, 0x3F08, 0x11D3, { 0x9F, 0x0B, 0x00, 0x60, 0x08, 0x03, 0x9E, 0x37 } }, D_EDIT },       /* NullRenderer */
    { { 0xC1F400A0UL, 0x3F08, 0x11D3, { 0x9F, 0x0B, 0x00, 0x60, 0x08, 0x03, 0x9E, 0x37 } }, D_EDIT },       /* SampleGrabber */
    { { 0xE30629D2UL, 0x27E5, 0x11CE, { 0x87, 0x5D, 0x00, 0x60, 0x8C, 0xB7, 0x80, 0x66 } }, D_CAP },        /* AudioRecord */
    { { 0xD76E2820UL, 0x1563, 0x11CF, { 0xAC, 0x98, 0x00, 0xAA, 0x00, 0x4C, 0x0F, 0xA9 } }, D_CAP },        /* AVICo */
    { { 0xE2510970UL, 0xF137, 0x11CE, { 0x8B, 0x67, 0x00, 0xAA, 0x00, 0xA3, 0xF1, 0xA6 } }, D_CAP },        /* AviDest */
    { { 0xBF87B6E0UL, 0x8C27, 0x11D0, { 0xB3, 0xF0, 0x00, 0xAA, 0x00, 0x37, 0x61, 0xC5 } }, D_CAP },        /* CaptureGraphBuilder */
    { { 0xBF87B6E1UL, 0x8C27, 0x11D0, { 0xB3, 0xF0, 0x00, 0xAA, 0x00, 0x37, 0x61, 0xC5 } }, D_CAP },        /* CaptureGraphBuilder2 */
    { { 0x8596E5F0UL, 0x0DA5, 0x11D0, { 0xBD, 0x21, 0x00, 0xA0, 0xC9, 0x11, 0xCE, 0x86 } }, D_CAP },        /* FileWriter */
    { { 0xCC58E280UL, 0x8AA1, 0x11D1, { 0xB3, 0xF1, 0x00, 0xAA, 0x00, 0x37, 0x61, 0xC5 } }, D_CAP },        /* SmartTee */
    { { 0x1B544C22UL, 0xFD0B, 0x11CE, { 0x8C, 0x63, 0x00, 0xAA, 0x00, 0x44, 0xB5, 0x1E } }, D_CAP },        /* VfwCapture */
    { { 0x49C47CE0UL, 0x9BA4, 0x11D0, { 0x82, 0x12, 0x00, 0xC0, 0x4F, 0xC3, 0x2C, 0x45 } }, D_AMS },        /* MediaStreamFilter */
    { { 0x49C47CE4UL, 0x9BA4, 0x11D0, { 0x82, 0x12, 0x00, 0xC0, 0x4F, 0xC3, 0x2C, 0x45 } }, D_AMS },        /* AMDirectDrawStream */
    { { 0x8496E040UL, 0xAF4C, 0x11D0, { 0x82, 0x12, 0x00, 0xC0, 0x4F, 0xC3, 0x2C, 0x45 } }, D_AMS },        /* AMAudioStream */
    { { 0x49C47CE5UL, 0x9BA4, 0x11D0, { 0x82, 0x12, 0x00, 0xC0, 0x4F, 0xC3, 0x2C, 0x45 } }, D_AMS },        /* AMMultiMediaStream */
    { { 0xF2468580UL, 0xAF8A, 0x11D0, { 0x82, 0x12, 0x00, 0xC0, 0x4F, 0xC3, 0x2C, 0x45 } }, D_AMS },        /* AMAudioData */
    { { 0x94297043UL, 0xBD82, 0x4DFD, { 0xB0, 0xDE, 0x81, 0x77, 0x73, 0x9C, 0x6D, 0x20 } }, D_ASF },        /* DMOWrapperFilter */
    { { 0x187463A0UL, 0x5BB7, 0x11D3, { 0xAC, 0xBE, 0x00, 0x80, 0xC7, 0x5E, 0x24, 0x6E } }, D_ASF },        /* WMAsfReader */
    /* Video for Windows' own classes: where the system has no AVIFIL32.DLL either (NT 3.x) */
    { { 0x00020000UL, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } }, D_AVI },        /* AVIFile */
    { { 0x00020001UL, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } }, D_AVI },        /* ICMStream */
    { { 0x00020003UL, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } }, D_AVI },        /* WAVFile */
    { { 0x0002000FUL, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } }, D_AVI }         /* ACMStream */
};
#define N280 ((int)(sizeof cls280 / sizeof cls280[0]))

static int same280(const GUID *a, const GUID *b) { const DWORD *x = (const DWORD *)a, *y = (const DWORD *)b; return x[0] == y[0] && x[1] == y[1] && x[2] == y[2] && x[3] == y[3]; }

/* the DLL, prepared for this system (REXCORE: beside the program or in RT\) */
static HMODULE need280(int k)
{
    typedef HMODULE (WINAPI *ND)(LPCSTR);
    static HMODULE m[D_N]; HMODULE core; ND nd;
    if (m[k]) return m[k];
    core = GetModuleHandleA("REXCORE.DLL");
    nd = core ? (ND)GetProcAddress(core, "RexNeedDll") : NULL;
    m[k] = nd ? nd(dll280[k]) : NULL;
    if (!m[k]) rexsh_trace("DirectShow: DLL not there", dll280[k], GetLastError(), 0);
    return m[k];
}

/* is a DirectShow registered whose file is there?  Ours counts only as this version registers it. */
static int have280(void)
{
    char p[MAX_PATH], *f = p, t[8]; DWORD n = sizeof p, ty; HKEY h; int ok, i;
    if (RegOpenKeyExA(HKEY_CLASSES_ROOT, "CLSID\\{E436EBB3-524F-11CE-9F53-0020AF0BA770}\\InprocServer32", 0, KEY_READ, &h) != ERROR_SUCCESS) return 0;
    ok = RegQueryValueExA(h, NULL, NULL, &ty, (BYTE *)p, &n) == ERROR_SUCCESS && n > 1;
    RegCloseKey(h);
    if (!ok) return 0;
    p[MAX_PATH - 1] = 0;
    for (i = 0; p[i]; i++) if (p[i] == '\\' || p[i] == '/' || p[i] == ':') f = p + i + 1;
    if (f == p) return 1;                                         /* a bare name: the system's own */
    if (GetFileAttributesA(p) == 0xFFFFFFFFUL) return 0;          /* RetroExtender was somewhere else then */
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Com", 0, KEY_READ, &h) != ERROR_SUCCESS) return 1;
    n = sizeof p;
    ok = RegQueryValueExA(h, "QUARTZ.DLL", NULL, &ty, (BYTE *)p, &n) == ERROR_SUCCESS;       /* ours? */
    n = sizeof t; t[0] = 0;
    if (ok) ok = RegQueryValueExA(h, "DirectShow", NULL, &ty, (BYTE *)t, &n) != ERROR_SUCCESS || lstrcmpA(t, M280_REV);
    RegCloseKey(h);
    return !ok;
}

/* 1: the system (or a program's installer) has brought a DirectShow */
int rexsh_dshow_native(void)
{
    char p[MAX_PATH], q[MAX_PATH]; DWORD n = sizeof p, ty; HKEY h; int ok;
    if (RegOpenKeyExA(HKEY_CLASSES_ROOT, "CLSID\\{E436EBB3-524F-11CE-9F53-0020AF0BA770}\\InprocServer32", 0, KEY_READ, &h) != ERROR_SUCCESS) return 0;
    ok = RegQueryValueExA(h, NULL, NULL, &ty, (BYTE *)p, &n) == ERROR_SUCCESS && n > 1;
    RegCloseKey(h);
    if (!ok) return 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Com", 0, KEY_READ, &h) != ERROR_SUCCESS) return 1;
    n = sizeof q; ok = RegQueryValueExA(h, "QUARTZ.DLL", NULL, &ty, (BYTE *)q, &n) == ERROR_SUCCESS && !lstrcmpiA(p, q);      /* ours */
    RegCloseKey(h);
    return !ok;
}

/* Registers them all.  QUARTZ's registration makes monikers of DEVENUM's, and
 * DEVENUM's writes its categories with QUARTZ's filter mapper: DEVENUM comes
 * first (its classes; the categories fail there) and once more after QUARTZ.
 * HKLM\Software\RetroExtender\Com is REXUNINS's list (REXLDR /UNREGCOM). */
static void setup280(void)
{
    static const BYTE order[] = { D_ENUM, D_QUARTZ, D_ENUM, D_MEDIA, D_EDIT, D_CAP, D_AMS, D_ASF };
    char p[MAX_PATH]; HKEY h = NULL; DWORD disp; int i; HANDLE mx = rexl_share_mutex("RetroExtenderDirectShow");
    if (mx) WaitForSingleObject(mx, 120000);
    if (!have280()) {
        RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Com", 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &h, &disp);
        for (i = 0; i < (int)sizeof order; i++) {
            HMODULE m = need280(order[i]); HRESULT hr = E_FAIL;
            HRESULT (WINAPI *reg)(void) = m ? (HRESULT (WINAPI *)(void))GetProcAddress(m, "DllRegisterServer") : NULL;
            if (!reg) continue;
            hr = reg();
            rexsh_trace("DirectShow: registered", dll280[order[i]], (DWORD)hr, 0);
            if (h && GetModuleFileNameA(m, p, sizeof p)) RegSetValueExA(h, dll280[order[i]], 0, REG_SZ, (const BYTE *)p, (DWORD)lstrlenA(p) + 1);
        }
        if (h) { RegSetValueExA(h, "DirectShow", 0, REG_SZ, (const BYTE *)M280_REV, sizeof M280_REV); RegCloseKey(h); }
    }
    if (mx) { ReleaseMutex(mx); CloseHandle(mx); }
}

/* the class object of one of these classes; REGDB_E_CLASSNOTREG for any other */
HRESULT rexsh_mf_class(const GUID *clsid, const GUID *iid, void **out);      /* shimapi282.c: Media Foundation's */
HRESULT rexsh_dshow_class(const GUID *clsid, const GUID *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(const GUID *, const GUID *, void **);
    static LONG once; int k; HMODULE m; P get; HRESULT hr;
    for (k = 0; k < N280 && !same280(&cls280[k].id, clsid); k++) {}
    if (k == N280) return rexsh_mf_class(clsid, iid, out);
    if ((m = need280(cls280[k].dll)) == NULL || (get = (P)GetProcAddress(m, "DllGetClassObject")) == NULL) return M280_NOTREG;
    if (cls280[k].dll != D_AVI && !InterlockedExchange(&once, 1)) setup280();      /* (asked for again from in there: the classes are made, the registry fills) */
    hr = get(clsid, iid, out);
    rexsh_trace("DirectShow class", dll280[cls280[k].dll], clsid->Data1, (DWORD)hr);
    return hr == (HRESULT)0x80040111L ? M280_NOTREG : hr;         /* CLASS_E_CLASSNOTAVAILABLE */
}
HRESULT rexsh_dshow_create(const GUID *clsid, const GUID *iid, void **out)
{
    static const GUID fac = { 1, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    void *c = NULL; HRESULT hr = rexsh_dshow_class(clsid, &fac, &c);
    if (hr < 0) return hr;
    hr = ((HRESULT (WINAPI *)(void *, void *, const GUID *, void **))(*(void ***)c)[3])(c, NULL, iid, out);
    ((ULONG (WINAPI *)(void *))(*(void ***)c)[2])(c);
    return hr;
}

/* the class objects of classes that are in no registry (shimapi16.c: RexGetClassObject, shimapi49.c) */
HRESULT rexsh_dx_class(const GUID *clsid, const GUID *iid, void **out);      /* shimapi120.c */
HRESULT rexsh_class_object(const GUID *clsid, const GUID *iid, void **out)
{
    HRESULT hr;
    if (!clsid || !iid || !out) return E_INVALIDARG;
    *out = NULL;
    hr = rexsh_dx_class(clsid, iid, out);
    return hr == M280_NOTREG ? rexsh_dshow_class(clsid, iid, out) : hr;
}
