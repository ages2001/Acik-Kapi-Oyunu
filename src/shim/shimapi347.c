/*
 * shimapi347.c - REXSHIM batch 347: image lists of the common controls 6
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * ImageList_WriteEx, ImageList_ReadEx and HIMAGELIST_QueryInterface came with
 * COMCTL32 6 (Windows XP).  Delphi programs take ImageList_WriteEx when it is
 * there and stop with "Failed to write ImageList data to stream" when it
 * fails (HxD).  The picture format is the one of ImageList_Write in both
 * forms (ILP_NORMAL, ILP_DOWNLEVEL): what is written here is read here.
 * An image list of the runtime's COMCTL32 begins with its IImageList.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#define REXAPI
typedef struct { HRESULT (WINAPI *qi)(void *, const GUID *, void **); ULONG (WINAPI *add)(void *); ULONG (WINAPI *rel)(void *); } VT347;
#define E_POINTER347 ((HRESULT)0x80004003L)
#define E_FAIL347 ((HRESULT)0x80004005L)
#define E_INVALID347 ((HRESULT)0x80070057L)

static HMODULE cc347(void) { HMODULE m = GetModuleHandleA("RXCOMCTL.DLL"); return m ? m : GetModuleHandleA("COMCTL32.DLL"); }
static FARPROC il347(const char *n) { HMODULE m = cc347(); return m ? GetProcAddress(m, n) : NULL; }

REXAPI HRESULT WINAPI rex_HIMAGELIST_QueryInterface(void *il, const GUID *iid, void **out)
{
    VT347 *v; HMODULE m = GetModuleHandleA("RXCOMCTL.DLL"); MEMORY_BASIC_INFORMATION mi;
    if (!out) return E_POINTER347;
    *out = NULL;
    if (!il) return E_INVALID347;
    if (!m || IsBadReadPtr(il, sizeof(void *))) return (HRESULT)0x80004002L;                   /* COMCTL32 5's lists have no interface */
    v = *(VT347 **)il;
    if (!VirtualQuery(v, &mi, sizeof mi) || mi.AllocationBase != (void *)m) return E_INVALID347;
    return v->qi(il, iid, out);
}
REXAPI HRESULT WINAPI rex_ImageList_WriteEx(void *il, DWORD fl, void *stream)
{
    typedef BOOL (WINAPI *P)(void *, void *); P f;
    if (!il || !stream || fl > 1) return E_INVALID347;
    f = (P)il347("ImageList_Write");
    if (!f) return (HRESULT)0x80004001L;
    return f(il, stream) ? S_OK : E_FAIL347;
}
REXAPI HRESULT WINAPI rex_ImageList_ReadEx(DWORD fl, void *stream, const GUID *iid, void **out)
{
    typedef void *(WINAPI *P)(void *); typedef BOOL (WINAPI *D)(void *); P f; D d; void *il; HRESULT r;
    if (!out) return E_POINTER347;
    *out = NULL;
    if (!stream || fl > 1) return E_INVALID347;
    f = (P)il347("ImageList_Read"); d = (D)il347("ImageList_Destroy");
    if (!f) return (HRESULT)0x80004001L;
    il = f(stream);
    if (!il) return E_FAIL347;
    r = rex_HIMAGELIST_QueryInterface(il, iid, out);
    if (d) d(il);                                            /* (the interface has its own count) */
    return r;
}
