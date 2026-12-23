/*
 * rexuni12.c - REXUNI batch 12: sound, the notification area and the About box
 *              for Unicode programs on Windows 95 / 98 / ME
 * by ages2001
 *
 * WINMM.DLL and SHELL32.DLL have these *W functions there, but each is only
 * "push 78h / call SetLastError / return 0 (or MMSYSERR_NOTSUPPORTED)" -
 * another form than the empty functions of KERNEL32 and USER32, and so nobody
 * had noticed them (found with Sound Recorder, Calculator and Paint of Windows
 * XP on Windows 98).  Their ANSI forms work.
 *
 * winmm    PlaySoundW sndPlaySoundW mciSendStringW mciSendCommandW mciGetErrorStringW
 *          mciGetDeviceIDW mciGetDeviceIDFromElementIDW mmioOpenW mmioRenameW
 *          mmioStringToFOURCCW mmioInstallIOProcW
 *          waveOut / waveIn / midiOut / midiIn GetDevCapsW and GetErrorTextW
 *          auxGetDevCapsW joyGetDevCapsW mixerGetDevCapsW mixerGetLineInfoW
 *          mixerGetLineControlsW mixerGetControlDetailsW
 * shell32  ShellAboutW Shell_NotifyIconW ExtractIconW DoEnvironmentSubstW
 * gdi32    GetCharWidth32W
 */
#include <windows.h>
#include <string.h>
#include "rex.h"

#define U
typedef DWORD_PTR X;                                             /* an argument as it comes */
static FARPROC up12(const char *dll, const char *fn) { HMODULE m = GetModuleHandleA(dll); if (!m) m = LoadLibraryA(dll); return m ? GetProcAddress(m, fn) : NULL; }
#define MM(n) up12("WINMM.DLL", n)
#define SH(n) up12("SHELL32.DLL", n)
#define NOTSUP 8                                                 /* MMSYSERR_NOTSUPPORTED */

static int ptr12(LPCVOID p) { return (ULONG_PTR)p > 0xFFFF; }
static char *a12(LPCWSTR w, char *b, int n) { if (!w) return NULL; if (!ptr12(w)) return (char *)w; if (!WideCharToMultiByte(CP_ACP, 0, w, -1, b, n, NULL, NULL)) b[n - 1] = 0; return b; }
static void w12(const char *a, LPWSTR w, int n) { if (n <= 0) return; if (!MultiByteToWideChar(CP_ACP, 0, a, -1, w, n)) w[n - 1] = 0; }

/* ---- what a device can: head bytes, a name of 32 letters, the rest ---------- */
static UINT caps12(const char *fn, X id, void *out, UINT cb, UINT head, UINT tail)
{
    typedef UINT (WINAPI *P)(X, void *, UINT); P f = (P)MM(fn); BYTE a[512], w[512]; UINT r, n = head + 64 + tail;
    if (!f) return NOTSUP;
    if (!out) return 11;                                          /* MMSYSERR_INVALPARAM */
    memset(a, 0, sizeof a); memset(w, 0, sizeof w);
    if ((r = f(id, a, head + 32 + tail)) != 0) return r;
    memcpy(w, a, head); w12((char *)a + head, (WCHAR *)(w + head), 32); memcpy(w + head + 64, a + head + 32, tail);
    memcpy(out, w, cb < n ? cb : n);
    return 0;
}
U UINT WINAPI rexu_waveOutGetDevCapsW(X id, void *c, UINT n) { return caps12("waveOutGetDevCapsA", id, c, n, 8, 12); }
U UINT WINAPI rexu_waveInGetDevCapsW(X id, void *c, UINT n) { return caps12("waveInGetDevCapsA", id, c, n, 8, 8); }
U UINT WINAPI rexu_midiOutGetDevCapsW(X id, void *c, UINT n) { return caps12("midiOutGetDevCapsA", id, c, n, 8, 12); }
U UINT WINAPI rexu_midiInGetDevCapsW(X id, void *c, UINT n) { return caps12("midiInGetDevCapsA", id, c, n, 8, 4); }
U UINT WINAPI rexu_auxGetDevCapsW(X id, void *c, UINT n) { return caps12("auxGetDevCapsA", id, c, n, 8, 8); }
U UINT WINAPI rexu_mixerGetDevCapsW(X id, void *c, UINT n) { return caps12("mixerGetDevCapsA", id, c, n, 8, 8); }
/* JOYCAPS: two words, the name, 18 numbers, the key's name (32), the driver's (260) */
U UINT WINAPI rexu_joyGetDevCapsW(X id, void *out, UINT cb)
{
    typedef UINT (WINAPI *P)(X, void *, UINT); P f = (P)MM("joyGetDevCapsA"); BYTE a[404], w[728]; UINT r;
    if (!f) return NOTSUP;
    if (!out) return 165;                                         /* JOYERR_PARMS */
    memset(a, 0, sizeof a); memset(w, 0, sizeof w);
    if ((r = f(id, a, sizeof a)) != 0) return r;
    memcpy(w, a, 4); w12((char *)a + 4, (WCHAR *)(w + 4), 32); memcpy(w + 68, a + 36, 76); w12((char *)a + 112, (WCHAR *)(w + 144), 32); w12((char *)a + 144, (WCHAR *)(w + 208), 260);
    memcpy(out, w, cb < sizeof w ? cb : sizeof w);
    return 0;
}

/* ---- errors in words -------------------------------------------------------- */
static UINT text12(const char *fn, UINT e, LPWSTR w, UINT n)
{
    typedef UINT (WINAPI *P)(UINT, LPSTR, UINT); P f = (P)MM(fn); char a[260]; UINT r;
    if (!f) return NOTSUP;
    a[0] = 0; r = f(e, a, sizeof a); if (w && n) w12(a, w, (int)n);
    return r;
}
U UINT WINAPI rexu_waveOutGetErrorTextW(UINT e, LPWSTR w, UINT n) { return text12("waveOutGetErrorTextA", e, w, n); }
U UINT WINAPI rexu_waveInGetErrorTextW(UINT e, LPWSTR w, UINT n) { return text12("waveInGetErrorTextA", e, w, n); }
U UINT WINAPI rexu_midiOutGetErrorTextW(UINT e, LPWSTR w, UINT n) { return text12("midiOutGetErrorTextA", e, w, n); }
U UINT WINAPI rexu_midiInGetErrorTextW(UINT e, LPWSTR w, UINT n) { return text12("midiInGetErrorTextA", e, w, n); }
U BOOL WINAPI rexu_mciGetErrorStringW(DWORD e, LPWSTR w, UINT n)
{
    typedef BOOL (WINAPI *P)(DWORD, LPSTR, UINT); P f = (P)MM("mciGetErrorStringA"); char a[260]; BOOL r;
    if (!f || !w || !n) return FALSE;
    a[0] = 0; r = f(e, a, sizeof a); w12(a, w, (int)n);
    return r;
}

/* ---- sounds ----------------------------------------------------------------- */
U BOOL WINAPI rexu_PlaySoundW(LPCWSTR s, HMODULE m, DWORD fl)
{
    typedef BOOL (WINAPI *P)(LPCSTR, HMODULE, DWORD); P f = (P)MM("PlaySoundA"); char a[MAX_PATH];
    if (!f) return FALSE;
    return f((fl & 4 /* SND_MEMORY */) && !(fl & 0x40000) ? (LPCSTR)s : (fl & 0x110000) == 0x110000 /* SND_ALIAS_ID */ ? (LPCSTR)s : a12(s, a, sizeof a), m, fl);
}
U BOOL WINAPI rexu_sndPlaySoundW(LPCWSTR s, UINT fl)
{
    typedef BOOL (WINAPI *P)(LPCSTR, UINT); P f = (P)MM("sndPlaySoundA"); char a[MAX_PATH];
    return f ? f(fl & 4 ? (LPCSTR)s : a12(s, a, sizeof a), fl) : FALSE;
}

/* ---- files of WINMM --------------------------------------------------------- */
U HANDLE WINAPI rexu_mmioOpenW(LPWSTR s, LPVOID info, DWORD fl)
{
    typedef HANDLE (WINAPI *P)(LPSTR, LPVOID, DWORD); P f = (P)MM("mmioOpenA"); char a[MAX_PATH + 8], *q; HANDLE h;
    if (!f) return NULL;
    q = a12(s, a, MAX_PATH); h = f(q, info, fl);
    if (h && q == a && (fl & 0x100 /* MMIO_PARSE: the full name goes back */)) w12(a, s, 128);
    return h;
}
U UINT WINAPI rexu_mmioRenameW(LPCWSTR s, LPCWSTR d, LPVOID info, DWORD fl)
{
    typedef UINT (WINAPI *P)(LPCSTR, LPCSTR, LPVOID, DWORD); P f = (P)MM("mmioRenameA"); char a[MAX_PATH], b[MAX_PATH];
    return f ? f(a12(s, a, sizeof a), a12(d, b, sizeof b), info, fl) : NOTSUP;
}
U DWORD WINAPI rexu_mmioStringToFOURCCW(LPCWSTR s, UINT fl)
{
    typedef DWORD (WINAPI *P)(LPCSTR, UINT); P f = (P)MM("mmioStringToFOURCCA"); char a[16];
    return f ? f(a12(s, a, sizeof a), fl) : 0;
}
U LPVOID WINAPI rexu_mmioInstallIOProcW(DWORD cc, LPVOID fn, DWORD fl) { typedef LPVOID (WINAPI *P)(DWORD, LPVOID, DWORD); P f = (P)MM("mmioInstallIOProcA"); return f ? f(cc, fn, fl & ~0x01000000UL /* MMIO_UNICODEPROC */) : NULL; }

/* ---- media control ---------------------------------------------------------- */
U DWORD WINAPI rexu_mciSendStringW(LPCWSTR cmd, LPWSTR ret, UINT n, HWND cb)
{
    typedef DWORD (WINAPI *P)(LPCSTR, LPSTR, UINT, HWND); P f = (P)MM("mciSendStringA"); char a[1024], *o; DWORD r;
    if (!f) return 263;                                           /* MCIERR_INVALID_DEVICE_NAME */
    if (!ret || !n) return f(a12(cmd, a, sizeof a), NULL, 0, cb);
    if ((o = (char *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n + 1)) == NULL) return 264;      /* MCIERR_OUT_OF_MEMORY */
    r = f(a12(cmd, a, sizeof a), o, n, cb); w12(o, ret, (int)n); HeapFree(GetProcessHeap(), 0, o);
    return r;
}
U DWORD WINAPI rexu_mciGetDeviceIDW(LPCWSTR s) { typedef DWORD (WINAPI *P)(LPCSTR); P f = (P)MM("mciGetDeviceIDA"); char a[MAX_PATH]; return f ? f(a12(s, a, sizeof a)) : 0; }
U DWORD WINAPI rexu_mciGetDeviceIDFromElementIDW(DWORD e, LPCWSTR s) { typedef DWORD (WINAPI *P)(DWORD, LPCSTR); P f = (P)MM("mciGetDeviceIDFromElementIDA"); char a[MAX_PATH]; return f ? f(e, a12(s, a, sizeof a)) : 0; }
U DWORD WINAPI rexu_mciSendCommandW(UINT dev, UINT msg, X fl, X parm)
{
    typedef DWORD (WINAPI *P)(UINT, UINT, X, X); P f = (P)MM("mciSendCommandA"); X p[8]; X *q = (X *)parm; char a[3][MAX_PATH], *o; DWORD r;
    if (!f) return 263;
    if (!q) return f(dev, msg, fl, parm);
    switch (msg) {
    case 0x803:                                                   /* MCI_OPEN: what comes back is the number of the device */
        memcpy(p, q, 5 * sizeof(X));
        if ((fl & 0x2000) && !(fl & 0x1000)) p[2] = (X)a12((LPCWSTR)q[2], a[0], MAX_PATH);
        if ((fl & 0x200) && !(fl & 0x800)) p[3] = (X)a12((LPCWSTR)q[3], a[1], MAX_PATH);
        if (fl & 0x400) p[4] = (X)a12((LPCWSTR)q[4], a[2], MAX_PATH);
        r = f(dev, msg, fl, (X)p); q[1] = p[1];
        return r;
    case 0x80A: case 0x810:                                       /* MCI_INFO, MCI_SYSINFO: a text comes back, except the number of devices */
        if (msg == 0x810 && (fl & 0x100)) return f(dev, msg, fl, parm);
        if (!q[1] || !q[2]) return f(dev, msg, fl, parm);
        if ((o = (char *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)q[2] + 1)) == NULL) return 264;
        memcpy(p, q, (msg == 0x80A ? 3 : 5) * sizeof(X)); p[1] = (X)o; r = f(dev, msg, fl, (X)p);
        w12(o, (LPWSTR)q[1], (int)q[2]); q[2] = p[2]; HeapFree(GetProcessHeap(), 0, o);
        return r;
    case 0x813: case 0x850:                                       /* MCI_SAVE, MCI_LOAD */
        if (!(fl & 0x100)) break;
        p[0] = q[0]; p[1] = (X)a12((LPCWSTR)q[1], a[0], MAX_PATH); p[2] = p[3] = p[4] = p[5] = 0;
        return f(dev, msg, fl, (X)p);
    case 0x841:                                                   /* MCI_WINDOW: a title */
        if (!(fl & 0x40000)) break;
        memcpy(p, q, 4 * sizeof(X)); p[3] = (X)a12((LPCWSTR)q[3], a[0], MAX_PATH);
        return f(dev, msg, fl, (X)p);
    }
    return f(dev, msg, fl, parm);
}

/* ---- the mixer -------------------------------------------------------------- */
#define S16 16
#define S64 64
U UINT WINAPI rexu_mixerGetLineInfoW(HANDLE o, BYTE *l, DWORD fl)
{
    typedef UINT (WINAPI *P)(HANDLE, void *, DWORD); P f = (P)MM("mixerGetLineInfoA"); BYTE a[168]; UINT r;
    if (!f) return NOTSUP;
    if (!l || *(DWORD *)l < 280) return 11;
    memset(a, 0, sizeof a); memcpy(a, l, 40); *(DWORD *)a = sizeof a;
    memcpy(a + 120, l + 200, 16); WideCharToMultiByte(CP_ACP, 0, (WCHAR *)(l + 216), -1, (char *)a + 136, 32, NULL, NULL); a[167] = 0;
    if ((r = f(o, a, fl)) != 0) return r;
    memcpy(l + 4, a + 4, 36); w12((char *)a + 40, (WCHAR *)(l + 40), S16); w12((char *)a + 56, (WCHAR *)(l + 72), S64); memcpy(l + 200, a + 120, 16); w12((char *)a + 136, (WCHAR *)(l + 216), 32);
    return 0;
}
typedef struct { DWORD cb, line, id, n, cbc; BYTE *c; } LC12;     /* MIXERLINECONTROLS */
U UINT WINAPI rexu_mixerGetLineControlsW(HANDLE o, LC12 *c, DWORD fl)
{
    typedef UINT (WINAPI *P)(HANDLE, void *, DWORD); P f = (P)MM("mixerGetLineControlsA"); LC12 a; DWORD i, n; UINT r;
    if (!f) return NOTSUP;
    if (!c || c->cb < sizeof *c || !c->c || c->cbc < 228) return 11;
    n = (fl & 0xF) ? 1 : c->n; if (!n || n > 0x10000UL) return 11;
    a = *c; a.cbc = 148; if ((a.c = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n * 148)) == NULL) return 7;      /* MMSYSERR_NOMEM */
    if ((r = f(o, &a, fl)) == 0) {
        c->line = a.line; c->id = a.id; c->n = a.n;
        for (i = 0; i < n; i++) {
            const BYTE *s = a.c + i * 148; BYTE *d = c->c + i * c->cbc;
            memcpy(d, s, 20); *(DWORD *)d = 228; w12((const char *)s + 20, (WCHAR *)(d + 20), S16); w12((const char *)s + 36, (WCHAR *)(d + 52), S64); memcpy(d + 180, s + 100, 48);
        }
    }
    HeapFree(GetProcessHeap(), 0, a.c);
    return r;
}
typedef struct { DWORD cb, id, ch, items, cbd; BYTE *p; } CD12;   /* MIXERCONTROLDETAILS */
U UINT WINAPI rexu_mixerGetControlDetailsW(HANDLE o, CD12 *c, DWORD fl)
{
    typedef UINT (WINAPI *P)(HANDLE, void *, DWORD); P f = (P)MM("mixerGetControlDetailsA"); CD12 a; DWORD i, n; UINT r;
    if (!f) return NOTSUP;
    if (!c || (fl & 0xF) != 1 /* MIXER_GETCONTROLDETAILSF_LISTTEXT */) return f(o, c, fl);
    if (!c->p || c->cbd < 136) return 11;
    n = (c->ch ? c->ch : 1) * (c->items ? c->items : 1); if (n > 0x10000UL) return 11;
    a = *c; a.cbd = 72; if ((a.p = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n * 72)) == NULL) return 7;
    if ((r = f(o, &a, fl)) == 0) for (i = 0; i < n; i++) { memcpy(c->p + i * c->cbd, a.p + i * 72, 8); w12((char *)a.p + i * 72 + 8, (WCHAR *)(c->p + i * c->cbd + 8), S64); }
    HeapFree(GetProcessHeap(), 0, a.p);
    return r;
}

/* ---- shell32 ---------------------------------------------------------------- */
U int WINAPI rexu_ShellAboutW(HWND h, LPCWSTR app, LPCWSTR other, HICON ic)
{
    typedef int (WINAPI *P)(HWND, LPCSTR, LPCSTR, HICON); P f = (P)SH("ShellAboutA"); char a[512], b[512];
    return f ? f(h, a12(app, a, sizeof a), a12(other, b, sizeof b), ic) : 0;
}
/* NOTIFYICONDATA: a tip of 64 letters before Windows 2000, then 128, state, balloon.  What is larger than the shell here knows
 * is cut (it asks for the size it was made for). */
U BOOL WINAPI rexu_Shell_NotifyIconW(DWORD m, const DWORD *d)
{
    typedef BOOL (WINAPI *P)(DWORD, void *); P f = (P)SH("Shell_NotifyIconA"); struct { DWORD cb; HWND w; UINT id, fl, msg; HICON ic; char tip[64]; } a;
    if (!f || !d) return FALSE;
    if (m > 2) { if (m == 4 /* NIM_SETVERSION */ || m == 3) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; } }
    memset(&a, 0, sizeof a); memcpy(&a, d, 24); a.cb = sizeof a; a.fl &= 7;
    if ((a.fl & 4) && d[0] >= 24 + 2 * sizeof(WCHAR)) { WCHAR t[64]; int i; for (i = 0; i < 63 && ((const WCHAR *)(d + 6))[i]; i++) t[i] = ((const WCHAR *)(d + 6))[i]; t[i] = 0; WideCharToMultiByte(CP_ACP, 0, t, -1, a.tip, 64, NULL, NULL); a.tip[63] = 0; }
    return f(m, &a);
}
U HICON WINAPI rexu_ExtractIconW(HINSTANCE hi, LPCWSTR file, UINT i)
{
    typedef HICON (WINAPI *P)(HINSTANCE, LPCSTR, UINT); P f = (P)SH("ExtractIconA"); char a[MAX_PATH];
    return f ? f(hi, a12(file, a, sizeof a), i) : NULL;
}
U DWORD WINAPI rexu_DoEnvironmentSubstW(LPWSTR s, UINT n)
{
    DWORD k; char *a, *b; DWORD r = MAKELONG(n, FALSE);
    if (!s || !n) return r;
    a = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n * 4 + 8); if (!a) return r;
    b = a + n * 2 + 4;
    if (WideCharToMultiByte(CP_ACP, 0, s, -1, a, (int)n * 2, NULL, NULL) && (k = ExpandEnvironmentStringsA(a, b, n * 2)) != 0 && k <= n * 2 && (UINT)MultiByteToWideChar(CP_ACP, 0, b, -1, NULL, 0) <= n) { w12(b, s, (int)n); r = MAKELONG(lstrlenW(s), TRUE); }
    HeapFree(GetProcessHeap(), 0, a);
    return r;
}

/* ---- gdi32 ------------------------------------------------------------------ */
BOOL WINAPI rexu_GetCharWidthW(HDC dc, UINT first, UINT last, LPINT w);      /* rexuni7.c */
U BOOL WINAPI rexu_GetCharWidth32W(HDC dc, UINT first, UINT last, LPINT w) { return rexu_GetCharWidthW(dc, first, last, w); }
