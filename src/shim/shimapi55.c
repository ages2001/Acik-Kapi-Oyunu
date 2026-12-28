/*
 * shimapi55.c - RetroExtender shim: WLDAP32 for systems without an LDAP
 *               client (Windows NT 3.x, Windows 95 without the directory
 *               services client), and CertFreeCertificateChainEngine
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Programs built with libcurl import WLDAP32 by ordinal for ldap:// URLs
 * (Notepad++'s updater GUP.EXE, many download clients).  Where the system
 * has no WLDAP32 the program did not start at all: the loader's "DLL not
 * found" box.  With this batch the import resolves and the program runs;
 * an LDAP connection cannot be made (there is no LDAP client on the system):
 *
 *   ldap_init / ldap_open / ldap_sslinit (A and W): NULL, LdapGetLastError
 *     LDAP_UNAVAILABLE;
 *   the calls on a connection: LDAP_PARAM_ERROR (there is none to call on);
 *   the result walkers: NULL; ldap_msgfree / ldap_value_free(_len):
 *     LDAP_SUCCESS; ldap_memfree / ber_free: nothing to free;
 *   ldap_err2string (A, W): the LDAP result texts;
 *   LdapGetLastError, LdapMapErrorToWin32.
 * The ordinals are WLDAP32's (rexordmap.h), the same on 95, 98, NT 4 and 2000.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
static FARPROC host55(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi; DWORD e = GetLastError();
    if (!m) m = rexsh_host_lib(dll);
    f = m ? GetProcAddress(m, fn) : NULL;
    SetLastError(e);
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}
#define L55(fn) host55("WLDAP32.DLL", fn)

#define LDAP_SUCCESS55      0x00
#define LDAP_UNAVAILABLE55  0x34
#define LDAP_PARAM_ERROR55  0x59
static DWORD last55;

static const struct { ULONG code; const char *text; } err55[] = {
    { 0x00, "Success" }, { 0x01, "Operations Error" }, { 0x02, "Protocol Error" }, { 0x03, "Timelimit Exceeded" },
    { 0x04, "Sizelimit Exceeded" }, { 0x05, "Compare False" }, { 0x06, "Compare True" },
    { 0x07, "Auth Method Not Supported" }, { 0x08, "Strong Auth Required" }, { 0x09, "Referral (v2)" },
    { 0x0A, "Referral" }, { 0x0B, "Admin Limit Exceeded" }, { 0x0C, "Unavailable Critical Extension" },
    { 0x0D, "Confidentiality Required" }, { 0x0E, "SASL Bind In Progress" }, { 0x10, "No Such Attribute" },
    { 0x11, "Undefined Type" }, { 0x12, "Inappropriate Matching" }, { 0x13, "Constraint Violation" },
    { 0x14, "Attribute Or Value Exists" }, { 0x15, "Invalid Syntax" }, { 0x20, "No Such Object" },
    { 0x21, "Alias Problem" }, { 0x22, "Invalid DN Syntax" }, { 0x23, "Is Leaf" }, { 0x24, "Alias Deref Problem" },
    { 0x30, "Inappropriate Authentication" }, { 0x31, "Invalid Credentials" }, { 0x32, "Insufficient Rights" },
    { 0x33, "Busy" }, { 0x34, "Unavailable" }, { 0x35, "Unwilling To Perform" }, { 0x36, "Loop Detected" },
    { 0x40, "Naming Violation" }, { 0x41, "Object Class Violation" }, { 0x42, "Not Allowed On Nonleaf" },
    { 0x43, "Not Allowed On RDN" }, { 0x44, "Already Exists" }, { 0x45, "No Object Class Mods" },
    { 0x46, "Results Too Large" }, { 0x47, "Affects Multiple DSAs" }, { 0x50, "Other" },
    { 0x51, "Server Down" }, { 0x52, "Local Error" }, { 0x53, "Encoding Error" }, { 0x54, "Decoding Error" },
    { 0x55, "Timeout" }, { 0x56, "Auth Unknown" }, { 0x57, "Filter Error" }, { 0x58, "User Cancelled" },
    { 0x59, "Parameter Error" }, { 0x5A, "No Memory" }, { 0x5B, "Can't connect to the LDAP server" },
    { 0x5C, "Not Supported" }, { 0x5D, "Control Not Found" }, { 0x5E, "No Results Returned" },
    { 0x5F, "More Results To Return" }, { 0x60, "Client Loop" }, { 0x61, "Referral Limit Exceeded" } };
static const char *text55(ULONG e)
{
    int k;
    for (k = 0; k < (int)(sizeof err55 / sizeof err55[0]); k++) if (err55[k].code == e) return err55[k].text;
    return "Unknown error";
}
REXAPI char *__cdecl rex_ldap_err2stringA(ULONG e)
{
    typedef char *(__cdecl *P)(ULONG);
    P h = (P)L55("ldap_err2stringA");
    if (h) return h(e);
    return (char *)text55(e);
}
REXAPI WCHAR *__cdecl rex_ldap_err2stringW(ULONG e)
{
    typedef WCHAR *(__cdecl *P)(ULONG);
    static WCHAR buf[64][64]; static LONG slot;
    P h = (P)L55("ldap_err2stringW");
    WCHAR *w;
    if (h) return h(e);
    w = buf[(rexl_add(&slot, 1) & 0x7FFFFFFF) % 64];
    MultiByteToWideChar(CP_ACP, 0, text55(e), -1, w, 64);
    return w;
}

/* connections: none can be made */
#define OPEN55(name, decl, args) \
REXAPI void *__cdecl rex_##name decl \
{ typedef void *(__cdecl *P) decl; P h = (P)L55(#name); if (h) return h args; last55 = LDAP_UNAVAILABLE55; SetLastError(ERROR_NOT_SUPPORTED); return NULL; }
OPEN55(ldap_initA, (const char *host, ULONG port), (host, port))
OPEN55(ldap_initW, (const WCHAR *host, ULONG port), (host, port))
OPEN55(ldap_openA, (const char *host, ULONG port), (host, port))
OPEN55(ldap_openW, (const WCHAR *host, ULONG port), (host, port))
OPEN55(ldap_sslinitA, (const char *host, ULONG port, int secure), (host, port, secure))
OPEN55(ldap_sslinitW, (const WCHAR *host, ULONG port, int secure), (host, port, secure))

/* calls on a connection (there is none) */
#define CALL55(name, decl, args) \
REXAPI ULONG __cdecl rex_##name decl \
{ typedef ULONG (__cdecl *P) decl; P h = (P)L55(#name); if (h) return h args; last55 = LDAP_PARAM_ERROR55; return LDAP_PARAM_ERROR55; }
CALL55(ldap_bind_s, (void *ld, const char *dn, const char *cred, ULONG m), (ld, dn, cred, m))
CALL55(ldap_bind_sW, (void *ld, const WCHAR *dn, const WCHAR *cred, ULONG m), (ld, dn, cred, m))
CALL55(ldap_simple_bind_s, (void *ld, const char *dn, const char *pw), (ld, dn, pw))
CALL55(ldap_simple_bind_sW, (void *ld, const WCHAR *dn, const WCHAR *pw), (ld, dn, pw))
CALL55(ldap_unbind_s, (void *ld), (ld))
CALL55(ldap_unbind, (void *ld), (ld))
CALL55(ldap_search_s, (void *ld, const char *base, ULONG scope, const char *flt, char **attrs, ULONG only, void **res), (ld, base, scope, flt, attrs, only, res))
CALL55(ldap_search_sW, (void *ld, const WCHAR *base, ULONG scope, const WCHAR *flt, WCHAR **attrs, ULONG only, void **res), (ld, base, scope, flt, attrs, only, res))
CALL55(ldap_set_option, (void *ld, int opt, const void *v), (ld, opt, v))
CALL55(ldap_set_optionW, (void *ld, int opt, const void *v), (ld, opt, v))
CALL55(ldap_get_option, (void *ld, int opt, void *v), (ld, opt, v))

/* result walkers: no results exist */
#define NULL55(name, decl, args) \
REXAPI void *__cdecl rex_##name decl \
{ typedef void *(__cdecl *P) decl; P h = (P)L55(#name); if (h) return h args; return NULL; }
NULL55(ldap_first_entry, (void *ld, void *res), (ld, res))
NULL55(ldap_next_entry, (void *ld, void *e), (ld, e))
NULL55(ldap_get_dn, (void *ld, void *e), (ld, e))
NULL55(ldap_get_dnW, (void *ld, void *e), (ld, e))
NULL55(ldap_first_attribute, (void *ld, void *e, void **ber), (ld, e, ber))
NULL55(ldap_first_attributeW, (void *ld, void *e, void **ber), (ld, e, ber))
NULL55(ldap_next_attribute, (void *ld, void *e, void *ber), (ld, e, ber))
NULL55(ldap_next_attributeW, (void *ld, void *e, void *ber), (ld, e, ber))
NULL55(ldap_get_values_len, (void *ld, void *e, const char *a), (ld, e, a))
NULL55(ldap_get_values_lenW, (void *ld, void *e, const WCHAR *a), (ld, e, a))

/* what Outlook's address book asks for as well (batch 171) */
NULL55(ldap_get_values, (void *ld, void *e, const char *a), (ld, e, a))
NULL55(ldap_get_valuesW, (void *ld, void *e, const WCHAR *a), (ld, e, a))
CALL55(ldap_abandon, (void *ld, ULONG id), (ld, id))
CALL55(ldap_connect, (void *ld, void *timeout), (ld, timeout))
CALL55(ldap_result2error, (void *ld, void *res, ULONG freeit), (ld, res, freeit))
CALL55(ldap_search_ext, (void *ld, const char *base, ULONG scope, const char *flt, char **attrs, ULONG only, void *sc, void *cc, ULONG tl, ULONG sl, ULONG *id), (ld, base, scope, flt, attrs, only, sc, cc, tl, sl, id))
CALL55(ldap_search_extW, (void *ld, const WCHAR *base, ULONG scope, const WCHAR *flt, WCHAR **attrs, ULONG only, void *sc, void *cc, ULONG tl, ULONG sl, ULONG *id), (ld, base, scope, flt, attrs, only, sc, cc, tl, sl, id))
REXAPI ULONG __cdecl rex_ldap_result(void *ld, ULONG id, ULONG all, void *timeout, void **res)
{ typedef ULONG (__cdecl *P)(void *, ULONG, ULONG, void *, void **); P h = (P)L55("ldap_result"); if (h) return h(ld, id, all, timeout, res); if (res) *res = NULL; last55 = LDAP_PARAM_ERROR55; return 0xFFFFFFFFUL; }
REXAPI ULONG __cdecl rex_ldap_count_entries(void *ld, void *res)
{ typedef ULONG (__cdecl *P)(void *, void *); P h = (P)L55("ldap_count_entries"); if (h) return h(ld, res); return 0; }
REXAPI ULONG __cdecl rex_ldap_count_values(char **v)
{ typedef ULONG (__cdecl *P)(char **); P h = (P)L55("ldap_count_values"); ULONG n = 0; if (h) return h(v); while (v && v[n]) n++; return n; }
REXAPI ULONG __cdecl rex_ldap_count_valuesW(WCHAR **v)
{ typedef ULONG (__cdecl *P)(WCHAR **); P h = (P)L55("ldap_count_valuesW"); ULONG n = 0; if (h) return h(v); while (v && v[n]) n++; return n; }
REXAPI ULONG __cdecl rex_ldap_value_free(char **v)
{ typedef ULONG (__cdecl *P)(char **); P h = (P)L55("ldap_value_free"); if (h) return h(v); return LDAP_SUCCESS55; }
REXAPI ULONG __cdecl rex_ldap_value_freeW(WCHAR **v)
{ typedef ULONG (__cdecl *P)(WCHAR **); P h = (P)L55("ldap_value_freeW"); if (h) return h(v); return LDAP_SUCCESS55; }

REXAPI ULONG __cdecl rex_ldap_msgfree(void *m)
{ typedef ULONG (__cdecl *P)(void *); P h = (P)L55("ldap_msgfree"); if (h) return h(m); return LDAP_SUCCESS55; }
REXAPI ULONG __cdecl rex_ldap_value_free_len(void *v)
{ typedef ULONG (__cdecl *P)(void *); P h = (P)L55("ldap_value_free_len"); if (h) return h(v); return LDAP_SUCCESS55; }
REXAPI void __cdecl rex_ldap_memfree(void *p)
{ typedef void (__cdecl *P)(void *); P h = (P)L55("ldap_memfree"); if (h) h(p); }
REXAPI void __cdecl rex_ldap_memfreeW(void *p)
{ typedef void (__cdecl *P)(void *); P h = (P)L55("ldap_memfreeW"); if (h) h(p); }
REXAPI void __cdecl rex_ber_free(void *b, int f)
{ typedef void (__cdecl *P)(void *, int); P h = (P)L55("ber_free"); if (h) h(b, f); }
REXAPI ULONG __cdecl rex_LdapGetLastError(void)
{ typedef ULONG (__cdecl *P)(void); P h = (P)L55("LdapGetLastError"); if (h) return h(); return last55; }
REXAPI ULONG __cdecl rex_LdapMapErrorToWin32(ULONG e)
{
    typedef ULONG (__cdecl *P)(ULONG);
    P h = (P)L55("LdapMapErrorToWin32");
    if (h) return h(e);
    switch (e) {
    case 0x00: return ERROR_SUCCESS;
    case 0x34: case 0x51: case 0x5B: return ERROR_NOT_SUPPORTED;
    case 0x59: return ERROR_INVALID_PARAMETER;
    case 0x5A: return ERROR_NOT_ENOUGH_MEMORY;
    case 0x55: return ERROR_TIMEOUT;
    case 0x31: return ERROR_LOGON_FAILURE;
    case 0x32: return ERROR_ACCESS_DENIED;
    case 0x20: return ERROR_FILE_NOT_FOUND;
    default: return ERROR_GEN_FAILURE;
    }
}

/* ---- CRYPT32 ----------------------------------------------------------- */
REXAPI void WINAPI rex_CertFreeCertificateChainEngine(HANDLE e)
{
    typedef void (WINAPI *P)(HANDLE);
    P h = (P)host55("CRYPT32.DLL", "CertFreeCertificateChainEngine");
    if (h) h(e);                                       /* REXSHIM makes no engines: nothing to free */
}
