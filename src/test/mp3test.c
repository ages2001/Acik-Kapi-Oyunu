/*
 * mp3test.c - MP3TEST.EXE: MPEG layer 3 through the Audio Compression Manager,
 *             the way players and games do it
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   MP3TEST [-dll NAME] IN.MP3 OUT.WAV [bytes per call [rate [bits [channels]]]]
 *
 * Lists the drivers and their format tags, opens a stream from
 * WAVE_FORMAT_MPEGLAYER3 to PCM and writes what comes out as a WAV file:
 * compare it with another decoder's (or with another system's) by
 * tools/sndcmp.py -two A.WAV B.WAV.  The functions are looked up at run time in
 * MSACM32.DLL, or in the DLL named: REXSHIM.DLL under Wine, there with
 * REX_TEST_OWNACM=1 for REX's own ACM instead of Wine's.
 */
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { DWORD cbStruct, fdwStatus; DWORD dwUser; LPBYTE pbSrc; DWORD cbSrcLength, cbSrcLengthUsed; DWORD dwSrcUser;
    LPBYTE pbDst; DWORD cbDstLength, cbDstLengthUsed; DWORD dwDstUser; DWORD reserved[10]; } ASH;
typedef struct { DWORD cbStruct, index, tag, size, support, formats; char name[48]; } TAG;
typedef struct { DWORD cbStruct, type, comp; WORD mid, pid; DWORD acm, ver, support, tags, filters; HICON icon;
    char sname[32], lname[128], copy[80], lic[128], feat[512]; } DRV;
typedef BOOL (CALLBACK *ENUMCB)(HANDLE, DWORD, DWORD);
static MMRESULT (WINAPI *pEnum)(ENUMCB, DWORD, DWORD);
static MMRESULT (WINAPI *pDetails)(HANDLE, DRV *, DWORD);
static MMRESULT (WINAPI *pOpen)(HANDLE *, HANDLE, DWORD);
static MMRESULT (WINAPI *pClose)(HANDLE, DWORD);
static MMRESULT (WINAPI *pTag)(HANDLE, TAG *, DWORD);
static MMRESULT (WINAPI *pMetrics)(HANDLE, UINT, LPVOID);
static MMRESULT (WINAPI *pSuggest)(HANDLE, WAVEFORMATEX *, WAVEFORMATEX *, DWORD, DWORD);
static MMRESULT (WINAPI *pSOpen)(HANDLE *, HANDLE, WAVEFORMATEX *, WAVEFORMATEX *, void *, DWORD, DWORD, DWORD);
static MMRESULT (WINAPI *pSSize)(HANDLE, DWORD, DWORD *, DWORD);
static MMRESULT (WINAPI *pSPrep)(HANDLE, ASH *, DWORD);
static MMRESULT (WINAPI *pSConv)(HANDLE, ASH *, DWORD);
static MMRESULT (WINAPI *pSUnprep)(HANDLE, ASH *, DWORD);
static MMRESULT (WINAPI *pSClose)(HANDLE, DWORD);
static HANDLE mp3drv;

static BOOL CALLBACK driver(HANDLE id, DWORD inst, DWORD support)
{
    DRV d; TAG t; HANDLE h; DWORD i; MMRESULT r;
    (void)inst;
    memset(&d, 0, sizeof d); d.cbStruct = sizeof d;
    r = pDetails(id, &d, 0);
    printf("driver: %s (%s), support %lX, %lu tags, details %u\n", d.lname, d.sname, support, d.tags, r);
    r = pOpen(&h, id, 0);
    if (r) { printf("  acmDriverOpen: %u\n", r); return TRUE; }
    for (i = 0; i < d.tags; i++) {
        memset(&t, 0, sizeof t); t.cbStruct = sizeof t; t.index = i;
        r = pTag(h, &t, 0);
        printf("  tag %lu: %04lX %s, format %lu bytes, support %lX, %lu standard formats, %u\n", i, t.tag, t.name, t.size, t.support, t.formats, r);
        if (!r && t.tag == 0x55) mp3drv = id;
    }
    pClose(h, 0);
    return TRUE;
}
static const short kbps[2][16] = { { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 }, { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 } };
static const long hz[4][3] = { { 11025, 12000, 8000 }, { 0, 0, 0 }, { 22050, 24000, 16000 }, { 44100, 48000, 32000 } };

int main(int argc, char **argv)
{
    HMODULE m; FILE *f, *o; BYTE *in, *out; long size, at; int v, chunk; DWORD max = 0, cbout, total = 0, t0, ms, left, calls = 0, unused = 0;
    BYTE sf[64]; WAVEFORMATEX *s = (WAVEFORMATEX *)sf, d, g; BYTE gf[256]; HANDLE hs; ASH a; MMRESULT r; DWORD head[11];
    const char *dll = "MSACM32.DLL";
    if (argc > 2 && !strcmp(argv[1], "-dll")) { dll = argv[2]; argc -= 2; argv += 2; }
    if (argc < 3) { printf("MP3TEST [-dll NAME] IN.MP3 OUT.WAV [bytes per call [rate [bits [channels]]]]\n"); return 2; }
    m = LoadLibraryA(dll); if (!m) { printf("no %s\n", dll); return 1; }
#define GET(p, n) *(FARPROC *)&p = GetProcAddress(m, n); if (!p) { printf("no %s\n", n); return 1; }
    GET(pEnum, "acmDriverEnum") GET(pDetails, "acmDriverDetailsA") GET(pOpen, "acmDriverOpen") GET(pClose, "acmDriverClose") GET(pTag, "acmFormatTagDetailsA")
    GET(pMetrics, "acmMetrics") GET(pSuggest, "acmFormatSuggest") GET(pSOpen, "acmStreamOpen") GET(pSSize, "acmStreamSize") GET(pSPrep, "acmStreamPrepareHeader")
    GET(pSConv, "acmStreamConvert") GET(pSUnprep, "acmStreamUnprepareHeader") GET(pSClose, "acmStreamClose")
    f = fopen(argv[1], "rb"); if (!f) { printf("no %s\n", argv[1]); return 1; }
    fseek(f, 0, 2); size = ftell(f); fseek(f, 0, 0); in = (BYTE *)malloc(size); fread(in, 1, size, f); fclose(f);
    printf("acmDriverEnum: %u\n", pEnum(driver, 0, 0));
    r = pMetrics(NULL, 50, &max); printf("largest format: %lu bytes (%u)\n", max, r);
    /* the first frame says what it is */
    at = 0; if (size > 10 && !memcmp(in, "ID3", 3)) at = 10 + (((long)(in[6] & 127) << 21) | ((long)(in[7] & 127) << 14) | ((long)(in[8] & 127) << 7) | (in[9] & 127));
    while (at + 4 < size && !(in[at] == 0xFF && (in[at + 1] & 0xE6) == 0xE2 && (in[at + 2] >> 4) != 15 && (in[at + 2] & 12) != 12)) at++;
    v = (in[at + 1] >> 3) & 3;
    memset(sf, 0, sizeof sf);
    s->wFormatTag = 0x55; s->nChannels = (WORD)((in[at + 3] >> 6) == 3 ? 1 : 2); s->nSamplesPerSec = hz[v][(in[at + 2] >> 2) & 3];
    s->nAvgBytesPerSec = kbps[v != 3][in[at + 2] >> 4] * 125L; s->nBlockAlign = 1; s->cbSize = 12;
    ((WORD *)sf)[9] = 1; *(DWORD *)(sf + 20) = 2; ((WORD *)sf)[12] = (WORD)((v == 3 ? 1152L : 576L) * s->nAvgBytesPerSec / s->nSamplesPerSec); ((WORD *)sf)[13] = 1; ((WORD *)sf)[14] = 1393;
    printf("first frame at %ld: %lu Hz, %u channels, %lu bytes a second, %u bytes a frame\n", at, s->nSamplesPerSec, s->nChannels, s->nAvgBytesPerSec, ((WORD *)sf)[12]);
    memset(gf, 0, sizeof gf); r = pSuggest(NULL, s, (WAVEFORMATEX *)gf, max > 18 && max < sizeof gf ? max : 18, 0); g = *(WAVEFORMATEX *)gf;
    printf("acmFormatSuggest: %u, tag %u, %lu Hz, %u bits, %u channels\n", r, g.wFormatTag, g.nSamplesPerSec, g.wBitsPerSample, g.nChannels);
    chunk = argc > 3 ? atoi(argv[3]) : 522;
    d = g; if (r) { d.wFormatTag = 1; d.nSamplesPerSec = s->nSamplesPerSec; d.nChannels = s->nChannels; d.wBitsPerSample = 16; d.cbSize = 0; }
    if (argc > 4 && atol(argv[4])) d.nSamplesPerSec = atol(argv[4]);
    if (argc > 5) d.wBitsPerSample = (WORD)atoi(argv[5]);
    if (argc > 6) d.nChannels = (WORD)atoi(argv[6]);
    d.nBlockAlign = (WORD)(d.nChannels * d.wBitsPerSample / 8); d.nAvgBytesPerSec = d.nSamplesPerSec * d.nBlockAlign;
    r = pSOpen(&hs, NULL, &d, s, NULL, 0, 0, 1); printf("PCM to MP3 (query): %u\n", r);
    r = pSOpen(&hs, mp3drv ? NULL : mp3drv, s, &d, NULL, 0, 0, 0); printf("acmStreamOpen to %lu Hz, %u bits, %u channels: %u\n", d.nSamplesPerSec, d.wBitsPerSample, d.nChannels, r);
    if (r) return 1;
    r = pSSize(hs, chunk, &cbout, 0); printf("acmStreamSize of %d bytes: %lu (%u)\n", chunk, cbout, r); if (r) return 1;
    out = (BYTE *)malloc(cbout); o = fopen(argv[2], "wb"); if (!o || !out) { printf("cannot write %s\n", argv[2]); return 1; }
    memset(head, 0, sizeof head); fwrite(head, 1, 44, o);
    t0 = GetTickCount();
    for (left = (DWORD)size; ; ) {
        DWORD n = left < (DWORD)chunk ? left : (DWORD)chunk;
        memset(&a, 0, sizeof a); a.cbStruct = sizeof a; a.pbSrc = in + (size - left); a.cbSrcLength = n ? n : 1; a.pbDst = out; a.cbDstLength = cbout;
        if (!n) break;
        r = pSPrep(hs, &a, 0); if (r) { printf("prepare: %u\n", r); break; }
        r = pSConv(hs, &a, n == left ? 0x24 : 4); if (r) { printf("convert: %u at %lu\n", r, size - left); break; }
        calls++; if (a.cbSrcLengthUsed != n) unused++;
        fwrite(out, 1, a.cbDstLengthUsed, o); total += a.cbDstLengthUsed;
        pSUnprep(hs, &a, 0);
        if (!a.cbSrcLengthUsed && !a.cbDstLengthUsed) { printf("stuck at %lu\n", size - left); break; }
        left -= a.cbSrcLengthUsed;
    }
    ms = GetTickCount() - t0; pSClose(hs, 0);
    memcpy(head, "RIFF", 4); head[1] = total + 36; memcpy(head + 2, "WAVEfmt ", 8); head[4] = 16; memcpy(head + 5, &d, 16); memcpy(head + 9, "data", 4); head[10] = total;
    fseek(o, 0, 0); fwrite(head, 1, 44, o); fclose(o);
    printf("%lu calls (%lu with a rest), %lu bytes = %lu ms of sound in %lu ms\n", calls, unused, total, (DWORD)((double)total * 1000 / d.nAvgBytesPerSec), ms);
    return 0;
}
