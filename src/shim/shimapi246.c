/*
 * shimapi246.c - RetroExtender shim, batch 246: the signature of a file REX
 *                prepared is that of its original
 * by ages2001
 *
 * A program REXLDR prepared in place is another file to whoever checks its
 * signature, and programs check their own: Rufus 4.16 asks "This version of
 * Rufus was not produced by its official developer(s)" (seen on Windows 95; on
 * NT 3.x every file function is REXSHIM's and shows the original anyway).  The
 * checks open the file themselves, by its path, out of the reach of REXCORE's
 * hook for a program's own file:
 *   CryptQueryObject                    the certificate in a file
 *   WinVerifyTrust, WinVerifyTrustEx    whether the file is what was signed
 * get the path of the original (shimapi167.c, rexsh_orig_w), on every system,
 * and then go on to the system's functions or REXNET.DLL's.  Nothing else is
 * changed: what those say about the original is the answer.  A file that is
 * not REX's work is passed on as it is.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
#define CAP246 (MAX_PATH * 2)
const WCHAR *rexsh_orig_w(const WCHAR *p, WCHAR *out);          /* shimapi167.c */
ULONG_PTR WINAPI rexn_CryptQueryObject(ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR);     /* shimapi180.c */
ULONG_PTR WINAPI rexn_WinVerifyTrust(ULONG_PTR, ULONG_PTR, ULONG_PTR);
ULONG_PTR WINAPI rexn_WinVerifyTrustEx(ULONG_PTR, ULONG_PTR, ULONG_PTR);

typedef struct { DWORD cb; LPCWSTR path; HANDLE file; void *subject; } FILEINFO246;                                             /* WINTRUST_FILE_INFO */
typedef struct { DWORD cb; void *policy, *sip; DWORD ui, revoke, choice; void *what; DWORD action; HANDLE state; } TRUST246;       /* the first fields of WINTRUST_DATA */
#define BY_FILE 1       /* CERT_QUERY_OBJECT_FILE, WTD_CHOICE_FILE */
#define CLOSE246 2      /* WTD_STATEACTION_CLOSE */

REXAPI BOOL WINAPI rexo_CryptQueryObject(DWORD t, const void *o, DWORD ct, DWORD ft, DWORD f, DWORD *enc, DWORD *con, DWORD *fmt, void *store, void *msg, void *ctx)
{
    WCHAR b[CAP246];
    if (t == BY_FILE && o) o = rexsh_orig_w((const WCHAR *)o, b);
    return (BOOL)rexn_CryptQueryObject(t, (ULONG_PTR)o, ct, ft, f, (ULONG_PTR)enc, (ULONG_PTR)con, (ULONG_PTR)fmt, (ULONG_PTR)store, (ULONG_PTR)msg, (ULONG_PTR)ctx);
}
static LONG trust246(HWND w, const GUID *g, void *data, int ex)
{
    TRUST246 *d = (TRUST246 *)data; FILEINFO246 *f = NULL, c; WCHAR b[CAP246]; const WCHAR *p; LONG r;
    if (d && d->cb >= sizeof *d && d->choice == BY_FILE && d->what && d->action != CLOSE246) {
        f = (FILEINFO246 *)d->what; p = f->path && f->cb >= sizeof c - sizeof(void *) ? rexsh_orig_w(f->path, b) : f->path;
        if (p != f->path) { memset(&c, 0, sizeof c); memcpy(&c, f, f->cb < sizeof c ? f->cb : sizeof c); if (c.cb > sizeof c) c.cb = sizeof c; c.path = p; c.file = NULL; d->what = &c; }      /* (the handle is that of the prepared file) */
        else f = NULL;
    }
    r = (LONG)(ex ? rexn_WinVerifyTrustEx((ULONG_PTR)w, (ULONG_PTR)g, (ULONG_PTR)data) : rexn_WinVerifyTrust((ULONG_PTR)w, (ULONG_PTR)g, (ULONG_PTR)data));
    if (f) d->what = f;
    return r;
}
REXAPI LONG WINAPI rexo_WinVerifyTrust(HWND w, const GUID *g, void *data) { return trust246(w, g, data, 0); }
REXAPI LONG WINAPI rexo_WinVerifyTrustEx(HWND w, const GUID *g, void *data) { return trust246(w, g, data, 1); }

/* bound on every system: rexh_signed() in rexhost.h */
int rexsh_signed_override(const char *name)
{ return !rexl_ncmp(name, "CryptQueryObject") || !rexl_ncmp(name, "WinVerifyTrust") || !rexl_ncmp(name, "WinVerifyTrustEx"); }
