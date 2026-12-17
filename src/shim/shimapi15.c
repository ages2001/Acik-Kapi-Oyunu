/*
 * shimapi15.c - REXSHIM batch 15: what Qt 5.6 programs (MultiMC, the
 * Minecraft launcher) import beyond the earlier batches
 * by ages2001
 *
 * Found by tools/simrex.py against MultiMC's Qt5Core / Qt5Gui / Qt5Network /
 * qwindows.dll on NT 3.1 ... NT 4.0 and Windows 95 / 98.  As everywhere in
 * REXSHIM: the host's own function when it has one, otherwise what the call
 * can mean on a system without the feature.
 *
 *   kernel32  GetConsoleWindow (no console window handle before 2000: NULL),
 *             GetVolumeNameForVolumeMountPointW (no volume GUIDs: fails),
 *             CheckRemoteDebuggerPresent (never), IsValidLanguageGroup,
 *             GetCurrencyFormatW (number format + the locale's symbol)
 *   user32    CharNextExA, RealGetWindowClassW
 *   gdi32     RemoveFontResourceExW, DescribePixelFormat, GetPixelFormat
 *   winsock   WSAAccept, WSAHtonl / WSAHtons / WSANtohl / WSANtohs
 *   ole       CoGetMalloc (an IMalloc over the process heap where OLE32 is
 *             missing), OleIsCurrentClipboard, SystemTimeToVariantTime
 *   others    WNetGetUniversalNameW, DnsQuery_W / DnsRecordListFree,
 *             GetNetworkParams, CertCreateCertificateContext (not available:
 *             each fails with its documented error)
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
static FARPROC p15(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
/* the host's function, never REXSHIM's own */
static FARPROC host15(const char *dll, const char *fn)
{
    FARPROC f = p15(dll, fn);
    HMODULE self = GetModuleHandleA("REXSHIM.DLL");
    MEMORY_BASIC_INFORMATION mi;
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}
static int wl15(LPCWSTR s) { int n = 0; if (s) while (s[n]) n++; return n; }

/* ======================================================================== */
/*  kernel32                                                                */
/* ======================================================================== */
REXAPI HWND WINAPI rex_GetConsoleWindow(void)
{
    typedef HWND (WINAPI *P)(void);
    P h = (P)host15("KERNEL32.DLL", "GetConsoleWindow");
    return h ? h() : NULL;
}

REXAPI BOOL WINAPI rex_GetVolumeNameForVolumeMountPointW(LPCWSTR mp, LPWSTR out, DWORD cch)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, LPWSTR, DWORD);
    P h = (P)host15("KERNEL32.DLL", "GetVolumeNameForVolumeMountPointW");
    if (h) return h(mp, out, cch);
    if (out && cch) out[0] = 0;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);   /* no volume GUID names before Windows 2000 */
    return FALSE;
}

REXAPI BOOL WINAPI rex_CheckRemoteDebuggerPresent(HANDLE proc, PBOOL present)
{
    typedef BOOL (WINAPI *P)(HANDLE, PBOOL);
    P h = (P)host15("KERNEL32.DLL", "CheckRemoteDebuggerPresent");
    if (h) return h(proc, present);
    if (!present || !proc) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *present = FALSE;
    return TRUE;
}

REXAPI BOOL WINAPI rex_IsValidLanguageGroup(DWORD grp, DWORD flags)
{
    typedef BOOL (WINAPI *P)(DWORD, DWORD);
    P h = (P)host15("KERNEL32.DLL", "IsValidLanguageGroup");
    UINT acp;
    if (h) return h(grp, flags);
    (void)flags;
    acp = GetACP();
    switch (grp) {                     /* the group of the system code page is installed */
    case 1:  return TRUE;                                   /* Western Europe / US */
    case 2:  return acp == 1250;                            /* Central Europe */
    case 3:  return acp == 1257;                            /* Baltic */
    case 4:  return acp == 1253;                            /* Greek */
    case 5:  return acp == 1251;                            /* Cyrillic */
    case 6:  return acp == 1254;                            /* Turkic */
    case 7:  return acp == 932;                             /* Japanese */
    case 8:  return acp == 949;                             /* Korean */
    case 9:  return acp == 950;                             /* Traditional Chinese */
    case 10: return acp == 936;                             /* Simplified Chinese */
    case 11: return acp == 874;                             /* Thai */
    case 12: return acp == 1255;                            /* Hebrew */
    case 13: return acp == 1256;                            /* Arabic */
    case 14: return acp == 1258;                            /* Vietnamese */
    }
    return FALSE;
}

/* GetCurrencyFormatW where the host has no W version (NT 3.1): the number
 * formatted by the host's (or REXSHIM's) GetNumberFormatW with two decimals,
 * then the locale's currency symbol placed by its positive / negative order */
int WINAPI rex_GetNumberFormatW(LCID, DWORD, LPCWSTR, const void *, LPWSTR, int);   /* shimapi12.c */
REXAPI int WINAPI rex_GetCurrencyFormatW(LCID lc, DWORD fl, LPCWSTR val, const void *fmt, LPWSTR out, int cch)
{
    typedef int (WINAPI *P)(LCID, DWORD, LPCWSTR, const void *, LPWSTR, int);
    P h = (P)host15("KERNEL32.DLL", "GetCurrencyFormatW");
    WCHAR num[128], sym[16], res[160];
    char asym[16];
    int neg = 0, n, k = 0, i;
    if (h && !(GetVersion() & 0x80000000UL)) return h(lc, fl, val, fmt, out, cch);
    if (!val || (cch && !out)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    (void)fmt;
    while (*val == L' ') val++;
    if (*val == L'-') { neg = 1; val++; }
    n = rex_GetNumberFormatW(lc, fl & 0x80000000UL, val, NULL, num, 128);
    if (n <= 0) return 0;
    {   /* NT 3.1 has GetLocaleInfoW only, Windows 95 a working A only */
        typedef int (WINAPI *PLW)(LCID, DWORD, LPWSTR, int);
        typedef int (WINAPI *PLA)(LCID, DWORD, LPSTR, int);
        PLW lw = (PLW)host15("KERNEL32.DLL", "GetLocaleInfoW");
        PLA la = (PLA)host15("KERNEL32.DLL", "GetLocaleInfoA");
        sym[0] = 0; asym[0] = 0;
        if (!(GetVersion() & 0x80000000UL) && lw) lw(lc, 0x14 /* LOCALE_SCURRENCY */, sym, 16);
        if (!sym[0] && la && la(lc, 0x14, asym, sizeof asym) > 0) MultiByteToWideChar(CP_ACP, 0, asym, -1, sym, 16);
        if (!sym[0]) { sym[0] = L'$'; sym[1] = 0; }
    }
    if (neg) res[k++] = L'-';
    for (i = 0; sym[i] && k < 150; i++) res[k++] = sym[i];
    for (i = 0; num[i] && k < 158; i++) res[k++] = num[i];
    res[k++] = 0;
    if (!cch) return k;
    if (cch < k) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    memcpy(out, res, (size_t)k * sizeof(WCHAR));
    return k;
}

/* ======================================================================== */
/*  user32 / gdi32                                                          */
/* ======================================================================== */
REXAPI LPSTR WINAPI rex_CharNextExA(WORD cp, LPCSTR p, DWORD fl)
{
    typedef LPSTR (WINAPI *P)(WORD, LPCSTR, DWORD);
    typedef BOOL (WINAPI *PL)(UINT, BYTE);
    P h = (P)host15("USER32.DLL", "CharNextExA");
    PL lead = (PL)host15("KERNEL32.DLL", "IsDBCSLeadByteEx");
    if (h) return h(cp, p, fl);
    if (!p || !*p) return (LPSTR)p;
    if ((lead ? lead(cp, (BYTE)*p) : IsDBCSLeadByte((BYTE)*p)) && p[1]) return (LPSTR)p + 2;
    return (LPSTR)p + 1;
}

REXAPI UINT WINAPI rex_RealGetWindowClassW(HWND w, LPWSTR out, UINT cch)
{
    typedef UINT (WINAPI *P)(HWND, LPWSTR, UINT);
    P h = (P)host15("USER32.DLL", "RealGetWindowClassW");
    char a[256]; int n;
    if (h && !(GetVersion() & 0x80000000UL)) return h(w, out, cch);
    if (!out || !cch) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    n = GetClassNameA(w, a, sizeof a);                 /* no superclass tracking here */
    if (n <= 0) { out[0] = 0; return 0; }
    n = MultiByteToWideChar(CP_ACP, 0, a, n, out, (int)cch - 1);
    out[n] = 0;
    return (UINT)n;
}

REXAPI BOOL WINAPI rex_RemoveFontResourceExW(LPCWSTR name, DWORD fl, PVOID res)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, DWORD, PVOID);
    typedef BOOL (WINAPI *PW)(LPCWSTR);
    typedef BOOL (WINAPI *PA)(LPCSTR);
    P h = (P)host15("GDI32.DLL", "RemoveFontResourceExW");
    PW w = (PW)host15("GDI32.DLL", "RemoveFontResourceW");
    PA a = (PA)host15("GDI32.DLL", "RemoveFontResourceA");
    char an[MAX_PATH];
    if (h) return h(name, fl, res);
    if (!name) return FALSE;
    if (w && !(GetVersion() & 0x80000000UL)) return w(name);
    if (a && WideCharToMultiByte(CP_ACP, 0, name, -1, an, MAX_PATH, NULL, NULL)) return a(an);
    return FALSE;
}

/* OpenGL pixel formats on NT 3.1: from an installed OPENGL32.DLL, else none */
FARPROC rexsh_glpf(const char *name);                       /* shimapi14.c */
REXAPI int WINAPI rex_DescribePixelFormat(HDC dc, int i, UINT cb, LPVOID pfd)
{
    typedef int (WINAPI *P)(HDC, int, UINT, LPVOID);
    P h = (P)host15("GDI32.DLL", "DescribePixelFormat");
    if (!h) h = (P)rexsh_glpf("DescribePixelFormat");
    if (h) return h(dc, i, cb, pfd);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}
REXAPI int WINAPI rex_GetPixelFormat(HDC dc)
{
    typedef int (WINAPI *P)(HDC);
    P h = (P)host15("GDI32.DLL", "GetPixelFormat");
    if (!h) h = (P)rexsh_glpf("GetPixelFormat");
    if (h) return h(dc);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}

/* ======================================================================== */
/*  Winsock 2 calls over Winsock 1.1                                        */
/* ======================================================================== */
static FARPROC sk15(const char *fn)
{
    FARPROC f = host15("WS2_32.DLL", fn);
    return f ? f : host15("WSOCK32.DLL", fn);
}
static void wsaset15(int e) { typedef void (WINAPI *P)(int); P s = (P)sk15("WSASetLastError"); if (s) s(e); }

REXAPI UINT_PTR WINAPI rex_WSAAccept(UINT_PTR s, void *addr, int *len, LPVOID cond, DWORD_PTR data)
{
    typedef UINT_PTR (WINAPI *P)(UINT_PTR, void *, int *, LPVOID, DWORD_PTR);
    typedef UINT_PTR (WINAPI *PA)(UINT_PTR, void *, int *);
    P h = (P)host15("WS2_32.DLL", "WSAAccept");
    PA acc = (PA)sk15("accept");
    if (h) return h(s, addr, len, cond, data);
    (void)data;
    /* a condition callback decides before the connection is accepted,
     * which Winsock 1.1 cannot do */
    if (cond || !acc) { wsaset15(10045); return (UINT_PTR)~(UINT_PTR)0; }
    return acc(s, addr, len);
}
static unsigned long swap32_15(unsigned long v)
{ return ((v & 0xFF) << 24) | ((v & 0xFF00) << 8) | ((v >> 8) & 0xFF00) | ((v >> 24) & 0xFF); }
REXAPI int WINAPI rex_WSAHtonl(UINT_PTR s, unsigned long v, unsigned long *out)
{ (void)s; if (!out) { wsaset15(10014); return -1; } *out = swap32_15(v); return 0; }
REXAPI int WINAPI rex_WSANtohl(UINT_PTR s, unsigned long v, unsigned long *out)
{ (void)s; if (!out) { wsaset15(10014); return -1; } *out = swap32_15(v); return 0; }
REXAPI int WINAPI rex_WSAHtons(UINT_PTR s, unsigned short v, unsigned short *out)
{ (void)s; if (!out) { wsaset15(10014); return -1; } *out = (unsigned short)((v << 8) | (v >> 8)); return 0; }
REXAPI int WINAPI rex_WSANtohs(UINT_PTR s, unsigned short v, unsigned short *out)
{ (void)s; if (!out) { wsaset15(10014); return -1; } *out = (unsigned short)((v << 8) | (v >> 8)); return 0; }

/* ======================================================================== */
/*  OLE                                                                     */
/* ======================================================================== */
/* an IMalloc over the process heap, for hosts without OLE32 (NT 3.1) */
typedef struct RX15_MALLOC RX15_MALLOC;
typedef struct {
    HRESULT (WINAPI *QueryInterface)(RX15_MALLOC *, const GUID *, void **);
    ULONG   (WINAPI *AddRef)(RX15_MALLOC *);
    ULONG   (WINAPI *Release)(RX15_MALLOC *);
    void *  (WINAPI *Alloc)(RX15_MALLOC *, SIZE_T);
    void *  (WINAPI *Realloc)(RX15_MALLOC *, void *, SIZE_T);
    void    (WINAPI *Free)(RX15_MALLOC *, void *);
    SIZE_T  (WINAPI *GetSize)(RX15_MALLOC *, void *);
    int     (WINAPI *DidAlloc)(RX15_MALLOC *, void *);
    void    (WINAPI *HeapMinimize)(RX15_MALLOC *);
} RX15_MALLOC_VTBL;
struct RX15_MALLOC { const RX15_MALLOC_VTBL *v; };
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);                 /* shimapi11.c */
LPVOID WINAPI rex_CoTaskMemRealloc(LPVOID p, SIZE_T n);
void WINAPI rex_CoTaskMemFree(LPVOID p);
static const GUID iid_unk15    = { 0x00000000, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID iid_malloc15 = { 0x00000002, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static HRESULT WINAPI m15_qi(RX15_MALLOC *t, const GUID *iid, void **out)
{
    if (!out) return (HRESULT)0x80004003L;
    if (!memcmp(iid, &iid_unk15, sizeof(GUID)) || !memcmp(iid, &iid_malloc15, sizeof(GUID))) { *out = t; return S_OK; }
    *out = NULL;
    return (HRESULT)0x80004002L;                        /* E_NOINTERFACE */
}
static ULONG WINAPI m15_ref(RX15_MALLOC *t) { (void)t; return 1; }       /* static object */
static void *WINAPI m15_alloc(RX15_MALLOC *t, SIZE_T n) { (void)t; return rex_CoTaskMemAlloc(n); }
static void *WINAPI m15_realloc(RX15_MALLOC *t, void *p, SIZE_T n) { (void)t; return rex_CoTaskMemRealloc(p, n); }
static void WINAPI m15_free(RX15_MALLOC *t, void *p) { (void)t; rex_CoTaskMemFree(p); }
static SIZE_T WINAPI m15_size(RX15_MALLOC *t, void *p)
{ (void)t; return p ? HeapSize(GetProcessHeap(), 0, p) : (SIZE_T)-1; }
static int WINAPI m15_did(RX15_MALLOC *t, void *p) { (void)t; (void)p; return -1; }   /* cannot tell */
static void WINAPI m15_min(RX15_MALLOC *t) { (void)t; }
static const RX15_MALLOC_VTBL g_m15v = { m15_qi, m15_ref, m15_ref, m15_alloc, m15_realloc, m15_free,
                                         m15_size, m15_did, m15_min };
static RX15_MALLOC g_m15 = { &g_m15v };

REXAPI HRESULT WINAPI rex_CoGetMalloc(DWORD ctx, void **out)
{
    typedef HRESULT (WINAPI *P)(DWORD, void **);
    P h = (P)host15("OLE32.DLL", "CoGetMalloc");
    if (h) return h(ctx, out);
    if (!out) return (HRESULT)0x80070057L;
    if (ctx != 1) { *out = NULL; return (HRESULT)0x80070057L; }     /* MEMCTX_TASK only */
    *out = &g_m15;
    return S_OK;
}

REXAPI HRESULT WINAPI rex_OleIsCurrentClipboard(LPVOID obj)
{
    typedef HRESULT (WINAPI *P)(LPVOID);
    P h = (P)host15("OLE32.DLL", "OleIsCurrentClipboard");
    if (h) return h(obj);
    return S_FALSE;                       /* no OLE clipboard: never the current one */
}

/* SystemTimeToVariantTime: days since 30 December 1899, time as the fraction */
REXAPI int WINAPI rex_SystemTimeToVariantTime(const SYSTEMTIME *st, double *out)
{
    typedef int (WINAPI *P)(const SYSTEMTIME *, double *);
    static const int cum[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    P h = (P)host15("OLEAUT32.DLL", "SystemTimeToVariantTime");
    long y, days;
    int leap;
    if (h) return h(st, out);
    if (!st || !out) return FALSE;
    if (st->wYear < 100 || st->wYear > 9999 || st->wMonth < 1 || st->wMonth > 12 || st->wDay < 1 ||
        st->wDay > 31 || st->wHour > 23 || st->wMinute > 59 || st->wSecond > 59) return FALSE;
    y = (long)st->wYear;
    leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    /* days from 1 January 0001 to the date, minus those to 30 December 1899 (693593) */
    days = (y - 1) * 365L + (y - 1) / 4 - (y - 1) / 100 + (y - 1) / 400
         + cum[st->wMonth - 1] + (leap && st->wMonth > 2 ? 1 : 0) + (st->wDay - 1) - 693593L;
    *out = (double)days + ((double)st->wHour * 3600.0 + (double)st->wMinute * 60.0 + (double)st->wSecond) / 86400.0;
    return TRUE;
}

/* ======================================================================== */
/*  services that do not exist on these systems                             */
/* ======================================================================== */
REXAPI DWORD WINAPI rex_WNetGetUniversalNameW(LPCWSTR path, DWORD lvl, LPVOID buf, LPDWORD size)
{
    typedef DWORD (WINAPI *P)(LPCWSTR, DWORD, LPVOID, LPDWORD);
    P h = (P)host15("MPR.DLL", "WNetGetUniversalNameW");
    if (h && !(GetVersion() & 0x80000000UL)) return h(path, lvl, buf, size);
    (void)path; (void)lvl; (void)buf; (void)size;
    return 2250;                                   /* ERROR_NOT_CONNECTED: a local path */
}

REXAPI LONG WINAPI rex_DnsQuery_W(LPCWSTR name, WORD type, DWORD opt, LPVOID extra, LPVOID *res, LPVOID rsv)
{
    typedef LONG (WINAPI *P)(LPCWSTR, WORD, DWORD, LPVOID, LPVOID *, LPVOID);
    P h = (P)host15("DNSAPI.DLL", "DnsQuery_W");
    if (h) return h(name, type, opt, extra, res, rsv);
    (void)wl15;
    if (res) *res = NULL;
    return 9002;                                   /* DNS_ERROR_RCODE_SERVER_FAILURE: no resolver API */
}
REXAPI void WINAPI rex_DnsRecordListFree(LPVOID list, int type)
{
    typedef void (WINAPI *P)(LPVOID, int);
    P h = (P)host15("DNSAPI.DLL", "DnsRecordListFree");
    if (h) h(list, type);
}

/* GetNetworkParams: shimapi43.c */

REXAPI LPVOID WINAPI rex_CertCreateCertificateContext(DWORD enc, const BYTE *der, DWORD cb)
{
    typedef LPVOID (WINAPI *P)(DWORD, const BYTE *, DWORD);
    P h = (P)host15("CRYPT32.DLL", "CertCreateCertificateContext");
    if (h) return h(enc, der, cb);
    (void)enc; (void)der; (void)cb;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);       /* no certificate store on this system */
    return NULL;
}
