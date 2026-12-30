/*
 * shimapi472.c - REXSHIM batch 472: CLSID_GlobalOptions where the system's OLE32 does not know it
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2.
 *
 * Windows Vista (XP SP2 for a part) lets a program say that COM shall not
 * catch exceptions in its servers' methods, so that faults are reported
 * instead of hidden.  Google's updater asks for it first thing and ends itself
 * when the class is not registered (NT 4.0: 80040154, exit code 80000003).
 *
 * The OLE32 and RPCRT4 of the older systems always catch them, and nothing
 * here changes that.  So the object says what is true: Query answers
 * "handled", asking for "handled" is S_OK, asking for the other thing is
 * S_FALSE - understood, but it stays as it is.  Properties of later Windows
 * versions are E_INVALIDARG, as on every Windows that does not know them.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
#define NOCLASS472 ((HRESULT)0x80040154L)
#define NOIFACE472 ((HRESULT)0x80004002L)
#define POINTER472 ((HRESULT)0x80004003L)
typedef struct { const void *v; } GO472;
static const GUID C_GO = { 0x0000034B, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, I_GO = { 0x0000015B, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, I_UNK = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static HRESULT WINAPI go_qi(GO472 *t, const GUID *i, void **out)
{
    if (!out) return POINTER472;
    *out = NULL;
    if (!i || (memcmp(i, &I_GO, 16) && memcmp(i, &I_UNK, 16))) return NOIFACE472;
    *out = t; return S_OK;
}
static ULONG WINAPI go_ref(GO472 *t) { (void)t; return 1; }                    /* (one object, it stays) */
static HRESULT WINAPI go_set(GO472 *t, int prop, ULONG_PTR val)
{
    (void)t;
    if (prop != 1 /* COMGLB_EXCEPTION_HANDLING */ || val > 2) return E_INVALIDARG;
    if (val == 0 /* COMGLB_EXCEPTION_HANDLE */) return S_OK;
    rexsh_trace("COM of this Windows goes on catching exceptions in servers, asked not to", NULL, (DWORD)val, 0);
    return S_FALSE;
}
static HRESULT WINAPI go_query(GO472 *t, int prop, ULONG_PTR *val)
{
    (void)t;
    if (!val) return POINTER472;
    if (prop != 1) return E_INVALIDARG;
    *val = 0; return S_OK;
}
static const void *const V_GO[] = { (void *)go_qi, (void *)go_ref, (void *)go_ref, (void *)go_set, (void *)go_query };
static GO472 g_go = { V_GO };
HRESULT rexsh_globalopt_create(const GUID *clsid, const GUID *iid, void **out)
{
    if (memcmp(clsid, &C_GO, 16)) return NOCLASS472;
    return go_qi(&g_go, iid, out);
}
