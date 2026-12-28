/*
 * shimapi7.c - RetroExtender missing-API implementations, batch 7
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Calls that later Windows 95 updates (IE 3/4 common controls, the OLE /
 * DCOM95 update) added and that Windows 95 RTM and NT 3.x lack, as imported
 * by applications that officially supported "Windows 95 with updates", such
 * as Firefox 2:
 *
 *   comctl32  InitCommonControlsEx  -> InitCommonControls (registers every
 *             class the host's common-controls DLL has)
 *   oleaut32  SafeArrayGetVartype   (from the array's feature flags / the
 *             stored VARTYPE), BSTR_UserSize/Marshal/Unmarshal/Free (the
 *             wire format of a BSTR for cross-process COM proxies)
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
#define R_E_INVALIDARG ((LONG)0x80070057L)
#define R_S_OK 0L

static FARPROC proc7(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = rexsh_host_lib(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}

/* ---- comctl32 ------------------------------------------------------------ */
REXAPI BOOL WINAPI rex_InitCommonControlsEx(const void *icc)
{
    typedef void (WINAPI *P)(void);
    P f = (P)proc7("COMCTL32.DLL", "InitCommonControls");
    (void)icc;
    if (!f) return FALSE;
    f();
    return TRUE;
}

/* ---- oleaut32: SAFEARRAY element type ------------------------------------ */
/* SAFEARRAY: USHORT cDims; USHORT fFeatures; ...  The VARTYPE, when the array
 * has one (FADF_HAVEVARTYPE), is stored in the 4 bytes before the header. */
REXAPI LONG WINAPI rex_SafeArrayGetVartype(void *psa, USHORT *vt)
{
    USHORT f;
    if (!psa || !vt) return R_E_INVALIDARG;
    f = ((USHORT *)psa)[1];
    if (f & 0x0080)      *vt = (USHORT)((DWORD *)psa)[-1];   /* FADF_HAVEVARTYPE */
    else if (f & 0x0100) *vt = 8;    /* FADF_BSTR     -> VT_BSTR     */
    else if (f & 0x0200) *vt = 13;   /* FADF_UNKNOWN  -> VT_UNKNOWN  */
    else if (f & 0x0400) *vt = 9;    /* FADF_DISPATCH -> VT_DISPATCH */
    else if (f & 0x0800) *vt = 12;   /* FADF_VARIANT  -> VT_VARIANT  */
    else if (f & 0x0020) *vt = 36;   /* FADF_RECORD   -> VT_RECORD   */
    else return R_E_INVALIDARG;
    return R_S_OK;
}

/* ---- oleaut32: BSTR wire marshalling (FLAGGED_WORD_BLOB) ----------------- *
 * NDR form: DWORD maxcount, DWORD fFlags (byte length or ~0 for NULL),
 * DWORD actual count, WCHAR data[count] - aligned to 4 bytes.             */
typedef unsigned short *REX_BSTR;
static ULONG bstr_bytes(REX_BSTR b) { return b ? ((ULONG *)b)[-1] : 0; }

REXAPI ULONG WINAPI rex_BSTR_UserSize(ULONG *flags, ULONG start, REX_BSTR *pb)
{
    ULONG n = pb ? bstr_bytes(*pb) : 0;
    (void)flags;
    start = (start + 3) & ~3UL;
    return start + 12 + ((n + 1) & ~1UL);
}

REXAPI unsigned char *WINAPI rex_BSTR_UserMarshal(ULONG *flags, unsigned char *buf, REX_BSTR *pb)
{
    REX_BSTR b = pb ? *pb : NULL;
    ULONG n = bstr_bytes(b), cnt = (n + 1) / 2;
    (void)flags;
    buf = (unsigned char *)(((ULONG_PTR)buf + 3) & ~(ULONG_PTR)3);
    ((ULONG *)buf)[0] = cnt;
    ((ULONG *)buf)[1] = b ? n : 0xFFFFFFFFUL;
    ((ULONG *)buf)[2] = cnt;
    if (cnt) memcpy(buf + 12, b, cnt * 2);
    return buf + 12 + cnt * 2;
}

REXAPI unsigned char *WINAPI rex_BSTR_UserUnmarshal(ULONG *flags, unsigned char *buf, REX_BSTR *pb)
{
    typedef REX_BSTR (WINAPI *ALLOC)(const char *, UINT);
    typedef void (WINAPI *FREE)(REX_BSTR);
    ALLOC alloc = (ALLOC)proc7("OLEAUT32.DLL", "SysAllocStringByteLen");
    FREE fr = (FREE)proc7("OLEAUT32.DLL", "SysFreeString");
    ULONG bytes, cnt;
    (void)flags;
    buf = (unsigned char *)(((ULONG_PTR)buf + 3) & ~(ULONG_PTR)3);
    bytes = ((ULONG *)buf)[1];
    cnt = ((ULONG *)buf)[2];
    if (pb) {
        if (*pb && fr) fr(*pb);
        *pb = (bytes == 0xFFFFFFFFUL || !alloc) ? NULL : alloc((const char *)(buf + 12), bytes);
    }
    return buf + 12 + cnt * 2;
}

REXAPI void WINAPI rex_BSTR_UserFree(ULONG *flags, REX_BSTR *pb)
{
    typedef void (WINAPI *FREE)(REX_BSTR);
    FREE fr = (FREE)proc7("OLEAUT32.DLL", "SysFreeString");
    (void)flags;
    if (pb && *pb && fr) { fr(*pb); *pb = NULL; }
}
