/*
 * shimapi169.c - RetroExtender shim, batch 169: what MFC42.DLL and Visual
 *                Basic 5 ask for
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * GetProcessVersion (Windows NT 3.5, 95): the version of Windows a program is
 * made for, the subsystem version in its header.  MFC 4 draws its windows
 * with the flat borders of Windows 3.1 when it is 3.51 or less - so did every
 * MFC program here, because RetroExtender itself writes 3.10 into the header
 * of a program it prepares (older systems refuse a higher one).  A prepared
 * program is taken for one of Windows 95 / NT 4.0, which is what the original
 * said in all but a few cases.
 *
 * OLEPRO32.DLL (Visual C++ 4, Windows NT 4.0): colours, fonts, pictures and
 * property pages of controls.  Later versions of it only pass on to
 * OLEAUT32.DLL; so does this one, to the system's or to RetroExtender's
 * runtime copy.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#ifndef REXAPI
#define REXAPI
#endif

/* ---- GetProcessVersion ---- */
static DWORD image169(HANDLE p, BYTE *base)                 /* p NULL: this process */
{
    BYTE b[1024]; DWORD got = 0, pe, v; unsigned ns, oh, i;
    if (p) { if (!ReadProcessMemory(p, base, b, sizeof b, &got) || got != sizeof b) return 0; }
    else memcpy(b, base, sizeof b);                         /* (headers are at least a page) */
    pe = *(DWORD *)(b + 0x3C);
    if (b[0] != 'M' || b[1] != 'Z' || pe > sizeof b - 0x60 || memcmp(b + pe, "PE\0\0", 4)) return 0;
    v = MAKELONG(*(WORD *)(b + pe + 0x4A), *(WORD *)(b + pe + 0x48));                /* Minor-, MajorSubsystemVersion */
    ns = *(WORD *)(b + pe + 6); oh = *(WORD *)(b + pe + 20);
    for (i = 0; i < ns && pe + 24 + oh + 40 * (i + 1) <= sizeof b; i++)
        if (!memcmp(b + pe + 24 + oh + 40 * i, ".rex\0", 5) && v < 0x00040000UL) v = 0x00040000UL;
    return v;
}
REXAPI DWORD WINAPI rex_GetProcessVersion(DWORD pid)
{
    typedef DWORD (WINAPI *P)(DWORD); typedef LONG (WINAPI *P_QIP)(HANDLE, int, PVOID, ULONG, ULONG *);
    static P f; static int seen; DWORD v = 0;
    if (!seen) { f = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetProcessVersion"); seen = 1; }
    if (!pid || pid == GetCurrentProcessId()) v = image169(NULL, (BYTE *)GetModuleHandleA(NULL));
    else if (f) return f(pid);
    else if (!(GetVersion() & 0x80000000UL)) {
        HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
        P_QIP q = (P_QIP)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryInformationProcess");
        DWORD_PTR pbi[6]; BYTE *base = NULL; DWORD got = 0;
        if (!h) return 0;                                    /* (the last error says why) */
        if (q && q(h, 0 /* ProcessBasicInformation */, pbi, sizeof pbi, NULL) >= 0 &&
            ReadProcessMemory(h, (BYTE *)pbi[1] + 2 * sizeof(void *), &base, sizeof base, &got) && base) v = image169(h, base);
        CloseHandle(h);
    }
    if (!v) SetLastError(ERROR_INVALID_PARAMETER);
    return v;
}

/* ---- OLEPRO32 ---- */
static FARPROC oa169(const char *n)
{
    static HMODULE m; static int st; FARPROC p;
    if (!st) {
        typedef HMODULE (WINAPI *ND)(LPCSTR); char f[MAX_PATH]; UINT k = GetSystemDirectoryA(f, MAX_PATH - 16);
        m = GetModuleHandleA("OLEAUT32.DLL");
        if (!m && k && k < MAX_PATH - 16) { lstrcpyA(f + k, "\\OLEAUT32.DLL"); if (GetFileAttributesA(f) != 0xFFFFFFFFUL) m = LoadLibraryA(f); }
        if (!m) { HMODULE c = GetModuleHandleA("REXCORE.DLL"); ND nd = c ? (ND)GetProcAddress(c, "RexNeedDll") : NULL; m = nd ? nd("OLEAUT32.DLL") : LoadLibraryA("OLEAUT32.DLL"); }
        st = 1;
    }
    p = m ? GetProcAddress(m, n) : NULL;
    if (!p && (m = GetModuleHandleA("OLEPRO32.DLL")) != NULL) { st = 0; p = GetProcAddress(m, n); }
    return p;
}
#define O169(n, decl, call) \
    REXAPI HRESULT WINAPI rex_##n decl { typedef HRESULT (WINAPI *P) decl; P f = (P)oa169(#n); return f ? f call : E_NOTIMPL; }
O169(OleCreateFontIndirect, (PVOID d, REFIID i, PVOID *o), (d, i, o))
O169(OleCreatePictureIndirect, (PVOID d, REFIID i, BOOL own, PVOID *o), (d, i, own, o))
O169(OleCreatePropertyFrameIndirect, (PVOID p), (p))
O169(OleCreatePropertyFrame, (HWND w, UINT x, UINT y, LPCWSTR cap, ULONG n, PVOID *u, ULONG np, CLSID *pg, LCID l, DWORD r, LPVOID rp), (w, x, y, cap, n, u, np, pg, l, r, rp))
O169(OleLoadPictureEx, (PVOID s, LONG n, BOOL run, REFIID i, DWORD x, DWORD y, DWORD fl, PVOID *o), (s, n, run, i, x, y, fl, o))
/* an OLE colour: 80xxxxxx the system colour xx, 02xxxxxx the nearest colour of the palette, 01xxxxxx an entry of it, 00bbggrr itself */
REXAPI HRESULT WINAPI rex_OleTranslateColor(DWORD c, HPALETTE pal, COLORREF *o)
{
    COLORREF v;
    if (o == NULL) o = &v;
    switch (c >> 24) {
    case 0x00: *o = pal ? (0x02000000UL | c) : c; return S_OK;
    case 0x01: if (pal) { PALETTEENTRY pe; if (!GetPaletteEntries(pal, (UINT)(c & 0xFFFF), 1, &pe)) return E_INVALIDARG; }
               *o = c; return S_OK;
    case 0x02: *o = c; return S_OK;
    case 0x80: if ((c & 0xFFFFFF) > 30) return E_INVALIDARG;
               *o = GetSysColor((int)(c & 0xFF)); return S_OK;
    }
    return E_INVALIDARG;
}
REXAPI HCURSOR WINAPI rex_OleIconToCursor(HINSTANCE h, HICON i) { (void)h; return (HCURSOR)CopyIcon(i); }
