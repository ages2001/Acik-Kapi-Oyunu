/*
 * actest.c - RetroExtender probe: the Audio Compression Manager (batch 54)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * ACTEST output-file
 *
 * From REXSHIM.DLL (the system's MSACM32 where there is one): the driver's
 * details, acmMetrics, the PCM formats acmFormatEnum lists, acmFormatSuggest,
 * and a stream converting one second of a 440 Hz tone from 44.1 kHz 16 bit
 * stereo to 22.05 kHz 8 bit mono (in two buffers): bytes used and made,
 * the peak of the result and the zero crossings (440 per second expected).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

static FILE *out;
static HMODULE dll;
static FARPROC fn(const char *name)
{
    FARPROC f = dll ? GetProcAddress(dll, name) : NULL;
    if (!f) fprintf(out, "%s: missing\n", name);
    return f;
}
typedef struct { WORD tag, ch; DWORD rate, bps; WORD align, bits, cb; } WFX;
typedef struct {
    DWORD cbStruct, fdwStatus; DWORD_PTR dwUser; LPBYTE pbSrc; DWORD cbSrcLength, cbSrcLengthUsed; DWORD_PTR dwSrcUser;
    LPBYTE pbDst; DWORD cbDstLength, cbDstLengthUsed; DWORD_PTR dwDstUser; DWORD_PTR reserved[10];
} ASH;
typedef struct { DWORD cbStruct, dwFormatIndex, dwFormatTag, fdwSupport; WFX *pwfx; DWORD cbwfx; char szFormat[128]; } AFD;
typedef struct {
    DWORD cbStruct, fccType, fccComp; WORD wMid, wPid; DWORD vdwACM, vdwDriver, fdwSupport, cFormatTags, cFilterTags; HICON hicon;
    char szShortName[32], szLongName[128], szCopyright[80], szLicensing[128], szFeatures[512];
} ADD;
static int nfmt;
static BOOL CALLBACK fcb(HANDLE id, AFD *d, DWORD_PTR inst, DWORD sup)
{
    (void)id; (void)inst; (void)sup;
    if (nfmt < 4 || d->dwFormatIndex == 27) fprintf(out, "  format %lu: %s\n", (unsigned long)d->dwFormatIndex, d->szFormat);
    nfmt++;
    return TRUE;
}
static BOOL CALLBACK dcb(HANDLE id, DWORD_PTR inst, DWORD sup)
{
    typedef MMRESULT (WINAPI *DD)(HANDLE, ADD *, DWORD);
    DD dd = (DD)fn("acmDriverDetailsA"); ADD a;
    (void)inst;
    memset(&a, 0, sizeof a); a.cbStruct = sizeof a;
    if (dd && dd(id, &a, 0) == 0) fprintf(out, "driver: %s / %s support=0x%lx tags=%lu\n", a.szShortName, a.szLongName, (unsigned long)sup, (unsigned long)a.cFormatTags);
    return TRUE;
}
int main(int argc, char **argv)
{
    typedef MMRESULT (WINAPI *DE)(BOOL (CALLBACK *)(HANDLE, DWORD_PTR, DWORD), DWORD_PTR, DWORD);
    typedef MMRESULT (WINAPI *MET)(HANDLE, UINT, LPVOID);
    typedef MMRESULT (WINAPI *FE)(HANDLE, AFD *, BOOL (CALLBACK *)(HANDLE, AFD *, DWORD_PTR, DWORD), DWORD_PTR, DWORD);
    typedef MMRESULT (WINAPI *SUG)(HANDLE, WFX *, WFX *, DWORD, DWORD);
    typedef MMRESULT (WINAPI *SO)(HANDLE *, HANDLE, WFX *, WFX *, void *, DWORD_PTR, DWORD_PTR, DWORD);
    typedef MMRESULT (WINAPI *SS)(HANDLE, DWORD, LPDWORD, DWORD);
    typedef MMRESULT (WINAPI *SH)(HANDLE, ASH *, DWORD);
    typedef MMRESULT (WINAPI *SC)(HANDLE, DWORD);
    static short src[44100 * 2]; static BYTE dst[30000];
    WFX ws, wd, sg; HANDLE st = NULL; DWORD need = 0, v = 0, made = 0, k; int peak = 0, cross = 0, prev = 0;
    DE de; MET met; FE fe; SUG sug; SO so; SS ss; SH prep, conv, unprep; SC cl;
    if (argc < 2) { printf("usage: ACTEST output-file\n"); return 2; }
    out = fopen(argv[1], "w");
    if (!out) return 1;
    dll = LoadLibraryA("REXSHIM.DLL");
    fprintf(out, "ACTEST version %08lx REXSHIM %s\n", (unsigned long)GetVersion(), dll ? "loaded" : "missing");
    de = (DE)fn("acmDriverEnum"); met = (MET)fn("acmMetrics"); fe = (FE)fn("acmFormatEnumA"); sug = (SUG)fn("acmFormatSuggest");
    so = (SO)fn("acmStreamOpen"); ss = (SS)fn("acmStreamSize"); prep = (SH)fn("acmStreamPrepareHeader");
    conv = (SH)fn("acmStreamConvert"); unprep = (SH)fn("acmStreamUnprepareHeader"); cl = (SC)fn("acmStreamClose");
    if (!de || !met || !fe || !sug || !so || !ss || !prep || !conv || !unprep || !cl) { fclose(out); return 1; }
    de(dcb, 0, 0);
    if (met(NULL, 2, &v) == 0) fprintf(out, "codecs %lu\n", (unsigned long)v);
    if (met(NULL, 50, &v) == 0) fprintf(out, "max format size %lu\n", (unsigned long)v);
    {
        AFD d; WFX w; memset(&d, 0, sizeof d); memset(&w, 0, sizeof w);
        d.cbStruct = sizeof d; d.pwfx = &w; d.cbwfx = sizeof w; d.dwFormatTag = 1;
        nfmt = 0; fe(NULL, &d, fcb, 0, 0);
        fprintf(out, "formats listed %d\n", nfmt);
    }
    ws.tag = 1; ws.ch = 2; ws.rate = 44100; ws.bits = 16; ws.align = 4; ws.bps = 44100 * 4; ws.cb = 0;
    memset(&sg, 0, sizeof sg); sg.tag = 1; sg.ch = 1;
    if (sug(NULL, &ws, &sg, sizeof sg, 0x10000 | 0x20000) == 0)
        fprintf(out, "suggest (PCM, mono) -> %lu Hz %u bit %u ch align %u\n", (unsigned long)sg.rate, sg.bits, sg.ch, sg.align);
    wd.tag = 1; wd.ch = 1; wd.rate = 22050; wd.bits = 8; wd.align = 1; wd.bps = 22050; wd.cb = 0;
    fprintf(out, "query 44.1k/16/2 -> 22.05k/8/1: %u\n", so(NULL, NULL, &ws, &wd, NULL, 0, 0, 1));
    if (so(&st, NULL, &ws, &wd, NULL, 0, 0, 0) || !st) { fprintf(out, "open failed\n"); fclose(out); return 1; }
    ss(st, sizeof src, &need, 0);
    fprintf(out, "size for %lu source bytes: %lu\n", (unsigned long)sizeof src, (unsigned long)need);
    for (k = 0; k < 44100; k++) { short x = (short)(16000 * sin(2 * 3.14159265358979 * 440.0 * k / 44100.0)); src[2 * k] = x; src[2 * k + 1] = x; }
    for (k = 0; k < 2; k++) {
        ASH h; memset(&h, 0, sizeof h);
        h.cbStruct = sizeof h; h.pbSrc = (LPBYTE)src + k * (sizeof src / 2); h.cbSrcLength = sizeof src / 2;
        h.pbDst = dst + made; h.cbDstLength = sizeof dst - made;
        prep(st, &h, 0);
        fprintf(out, "convert %lu: %u", (unsigned long)k, conv(st, &h, k == 0 ? 0x10 : 0x20));
        fprintf(out, " used %lu made %lu status 0x%lx\n", (unsigned long)h.cbSrcLengthUsed, (unsigned long)h.cbDstLengthUsed, (unsigned long)h.fdwStatus);
        made += h.cbDstLengthUsed;
        unprep(st, &h, 0);
    }
    for (k = 0; k < made; k++) {
        int x = (int)dst[k] - 128, sgn = x > 0 ? 1 : x < 0 ? -1 : 0;
        if ((x < 0 ? -x : x) > peak) peak = x < 0 ? -x : x;
        if (sgn && prev && sgn != prev) cross++;
        if (sgn) prev = sgn;
    }
    fprintf(out, "result %lu bytes, peak %d of 127, sign changes %d (880 expected for 1 s of 440 Hz)\n", (unsigned long)made, peak, cross);
    cl(st, 0);
    fprintf(out, "done\n");
    fclose(out);
    return 0;
}
