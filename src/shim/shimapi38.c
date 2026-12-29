/*
 * shimapi38.c - RetroExtender shim: SDDL - security identifiers and security
 *               descriptors as strings (Windows 2000)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ConvertStringSidToSid(A/W)   "S-1-5-32-544" and the two-letter SDDL
 *       aliases (WD, SY, BA, BU, AU, ... the integrity levels LW / ME / HI /
 *       SI, AC); aliases that name a domain account (DA, DU, LA, ...) need a
 *       domain or machine SID these systems do not keep: ERROR_INVALID_SID;
 *   ConvertSidToStringSid(A/W)
 *   ConvertStringSecurityDescriptorToSecurityDescriptor(A/W)  "O:", "G:",
 *       "D:" and "S:" with the ACL flags P / AI / AR and ACEs of the types A,
 *       D, AU, AL, ML (rights as hex numbers or the SDDL codes - GA GR GW GX,
 *       RC SD WD WO, RP WP CC DC LC SW LO DT CR, FA FR FW FX, KA KR KW KX,
 *       NR NW NX); object ACEs (OA / OD ...) are refused with
 *       ERROR_INVALID_PARAMETER; SDDL_REVISION_1 only;
 *   ConvertSecurityDescriptorToStringSecurityDescriptor(A/W)  the reverse,
 *       for absolute and self-relative descriptors.
 *
 * Chromium makes "WD" (Everyone) and the low-integrity label for its shared
 * memory and pipes and CHECKs the result; on NT 3.1 these were "not
 * implemented" stubs.  The descriptors are built byte by byte in the
 * self-relative layout NT uses (so Windows 9x, which has no security API,
 * gets the same answer); the results are LocalAlloc'd, as the system's are.
 * Where ADVAPI32 has the functions (Windows 2000 and later) they are used.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

static FARPROC host38(const char *fn)
{   /* ADVAPI32's own export, never REXSHIM's */
    HMODULE m = GetModuleHandleA("ADVAPI32.DLL"), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi; DWORD e = GetLastError();
    if (!m) m = LoadLibraryA("ADVAPI32.DLL");
    f = m ? GetProcAddress(m, fn) : NULL;
    SetLastError(e);                                    /* the lookup leaves no error behind */
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}

/* ---- SIDs as bytes: revision, count, 6-byte authority (big-endian), subauthorities */
typedef struct { BYTE b[8 + 15 * 4]; } RX_SIDBUF;
static int sidlen38(const BYTE *s) { return 8 + 4 * s[1]; }
static int sidok38(const BYTE *s) { return s && !IsBadReadPtr(s, 8) && s[0] == 1 && s[1] <= 15 && !IsBadReadPtr(s, sidlen38(s)); }
static void mksid38(BYTE *s, ULONGLONG auth, int n, const DWORD *sub)
{
    int i;
    s[0] = 1; s[1] = (BYTE)n;
    for (i = 0; i < 6; i++) s[2 + i] = (BYTE)(auth >> (8 * (5 - i)));
    for (i = 0; i < n; i++) memcpy(s + 8 + 4 * i, &sub[i], 4);
}

static const struct { char a[3]; BYTE auth; BYTE n; DWORD sub[5]; } g_alias[] = {
    { "WD", 1, 1, { 0 } },            { "CO", 3, 1, { 0 } },            { "CG", 3, 1, { 1 } },
    { "OW", 3, 1, { 4 } },            { "NU", 5, 1, { 2 } },            { "IU", 5, 1, { 4 } },
    { "SU", 5, 1, { 6 } },            { "AN", 5, 1, { 7 } },            { "ED", 5, 1, { 9 } },
    { "PS", 5, 1, { 10 } },           { "AU", 5, 1, { 11 } },           { "RC", 5, 1, { 12 } },
    { "SY", 5, 1, { 18 } },           { "LS", 5, 1, { 19 } },           { "NS", 5, 1, { 20 } },
    { "WR", 5, 1, { 33 } },
    { "BA", 5, 2, { 32, 544 } },      { "BU", 5, 2, { 32, 545 } },      { "BG", 5, 2, { 32, 546 } },
    { "PU", 5, 2, { 32, 547 } },      { "AO", 5, 2, { 32, 548 } },      { "SO", 5, 2, { 32, 549 } },
    { "PO", 5, 2, { 32, 550 } },      { "BO", 5, 2, { 32, 551 } },      { "RE", 5, 2, { 32, 552 } },
    { "RU", 5, 2, { 32, 554 } },      { "RD", 5, 2, { 32, 555 } },      { "NO", 5, 2, { 32, 556 } },
    { "MU", 5, 2, { 32, 558 } },      { "LU", 5, 2, { 32, 559 } },      { "IS", 5, 2, { 32, 568 } },
    { "CY", 5, 2, { 32, 569 } },      { "ER", 5, 2, { 32, 573 } },      { "CD", 5, 2, { 32, 574 } },
    { "RA", 5, 2, { 32, 575 } },      { "ES", 5, 2, { 32, 576 } },      { "MS", 5, 2, { 32, 577 } },
    { "HA", 5, 2, { 32, 578 } },      { "AA", 5, 2, { 32, 579 } },      { "RM", 5, 2, { 32, 580 } },
    { "LW", 16, 1, { 0x1000 } },      { "ME", 16, 1, { 0x2000 } },      { "MP", 16, 1, { 0x2100 } },
    { "HI", 16, 1, { 0x3000 } },      { "SI", 16, 1, { 0x4000 } },
    { "AC", 15, 2, { 2, 1 } },        { "AS", 18, 1, { 1 } },           { "SS", 18, 1, { 2 } },
    { "UD", 5, 5, { 84, 0, 0, 0, 0 } }
};
static const char g_domalias[][3] = { "DA", "DU", "DG", "DC", "DD", "CA", "SA", "EA", "PA", "RS", "LA", "LG", "CN", "AP", "KA", "EK", "RO" };

/* parse one SID at *p (string "S-..." or an alias), advance *p; 0 on failure */
static int sidparse38(const WCHAR **pp, BYTE *out)
{
    const WCHAR *p = *pp; int i;
    if ((p[0] == 'S' || p[0] == 's') && p[1] == '-') {
        DWORD sub[15]; int n = 0; ULONGLONG auth = 0, rev = 0;
        p += 2;
        if (*p < '0' || *p > '9') return 0;
        while (*p >= '0' && *p <= '9') rev = rev * 10 + (ULONGLONG)(*p++ - '0');
        if (rev != 1 || *p != '-') return 0;
        p++;
        if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
            p += 2;
            for (;;) {
                int d = *p >= '0' && *p <= '9' ? *p - '0' : *p >= 'a' && *p <= 'f' ? *p - 'a' + 10 : *p >= 'A' && *p <= 'F' ? *p - 'A' + 10 : -1;
                if (d < 0) break;
                auth = auth * 16 + (ULONGLONG)d; p++;
            }
        } else {
            if (*p < '0' || *p > '9') return 0;
            while (*p >= '0' && *p <= '9') auth = auth * 10 + (ULONGLONG)(*p++ - '0');
        }
        if (auth >> 48) return 0;
        while (*p == '-') {
            ULONGLONG v = 0;
            p++;
            if (*p < '0' || *p > '9' || n >= 15) return 0;
            while (*p >= '0' && *p <= '9') { v = v * 10 + (ULONGLONG)(*p++ - '0'); if (v > 0xFFFFFFFFULL) return 0; }
            sub[n++] = (DWORD)v;
        }
        if (!n) return 0;
        mksid38(out, auth, n, sub);
        *pp = p;
        return 1;
    }
    for (i = 0; i < (int)(sizeof g_alias / sizeof g_alias[0]); i++)
        if ((p[0] & ~32) == g_alias[i].a[0] && (p[1] & ~32) == g_alias[i].a[1]) {
            mksid38(out, g_alias[i].auth, g_alias[i].n, g_alias[i].sub);
            *pp = p + 2;
            return 1;
        }
    for (i = 0; i < (int)(sizeof g_domalias / sizeof g_domalias[0]); i++)
        if ((p[0] & ~32) == g_domalias[i][0] && (p[1] & ~32) == g_domalias[i][1]) return -1;   /* needs a domain */
    return 0;
}
static WCHAR *a2w38(LPCSTR a)
{
    int n; WCHAR *w;
    if (!a) return NULL;
    n = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0);
    w = (WCHAR *)LocalAlloc(LMEM_FIXED, n * sizeof(WCHAR));
    if (w) MultiByteToWideChar(CP_ACP, 0, a, -1, w, n);
    return w;
}
static char *w2a38(const WCHAR *w)
{
    int n; char *a;
    n = WideCharToMultiByte(CP_ACP, 0, w, -1, NULL, 0, NULL, NULL);
    a = (char *)LocalAlloc(LMEM_FIXED, n);
    if (a) WideCharToMultiByte(CP_ACP, 0, w, -1, a, n, NULL, NULL);
    return a;
}

REXAPI BOOL WINAPI rex_ConvertStringSidToSidW(LPCWSTR s, PSID *out)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, PSID *);
    P h = (P)host38("ConvertStringSidToSidW");
    BYTE b[8 + 60]; const WCHAR *p = s; int r; BYTE *m;
    /* (2000's knows "S-1-..." only, XP's not the names that came later: "BA" of Java 8's installer was no valid SID on 2000) */
    if (h) { if (h(s, out)) return TRUE; if (GetLastError() != ERROR_INVALID_SID) return FALSE; }
    if (!s || !out) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *out = NULL;
    r = sidparse38(&p, b);
    if (r <= 0 || *p) { SetLastError(ERROR_INVALID_SID); return FALSE; }
    m = (BYTE *)LocalAlloc(LMEM_FIXED, sidlen38(b));
    if (!m) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    memcpy(m, b, sidlen38(b));
    *out = (PSID)m;
    return TRUE;
}
REXAPI BOOL WINAPI rex_ConvertStringSidToSidA(LPCSTR s, PSID *out)
{
    typedef BOOL (WINAPI *P)(LPCSTR, PSID *);
    P h = (P)host38("ConvertStringSidToSidA");
    WCHAR *w; BOOL r;
    if (h) { if (h(s, out)) return TRUE; if (GetLastError() != ERROR_INVALID_SID) return FALSE; }
    if (!s || !out) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    w = a2w38(s);
    if (!w) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    r = rex_ConvertStringSidToSidW(w, out);
    LocalFree(w);
    return r;
}
static int sidstr38(const BYTE *s, WCHAR *out)      /* out: at least 200 chars */
{
    char a[200]; int i, n; ULONGLONG auth = 0;
    for (i = 0; i < 6; i++) auth = (auth << 8) | s[2 + i];
    if (auth >> 32) n = wsprintfA(a, "S-1-0x%04lX%08lX", (DWORD)(auth >> 32), (DWORD)auth);
    else n = wsprintfA(a, "S-1-%lu", (DWORD)auth);
    for (i = 0; i < s[1]; i++) { DWORD v; memcpy(&v, s + 8 + 4 * i, 4); n += wsprintfA(a + n, "-%lu", v); }
    return MultiByteToWideChar(CP_ACP, 0, a, -1, out, 200) - 1;
}
REXAPI BOOL WINAPI rex_ConvertSidToStringSidW(PSID sid, LPWSTR *out)
{
    typedef BOOL (WINAPI *P)(PSID, LPWSTR *);
    P h = (P)host38("ConvertSidToStringSidW");
    WCHAR b[200]; int n;
    if (h) return h(sid, out);
    if (!out) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *out = NULL;
    if (!sidok38((const BYTE *)sid)) { SetLastError(ERROR_INVALID_SID); return FALSE; }
    n = sidstr38((const BYTE *)sid, b);
    *out = (LPWSTR)LocalAlloc(LMEM_FIXED, (n + 1) * sizeof(WCHAR));
    if (!*out) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    memcpy(*out, b, (n + 1) * sizeof(WCHAR));
    return TRUE;
}
REXAPI BOOL WINAPI rex_ConvertSidToStringSidA(PSID sid, LPSTR *out)
{
    typedef BOOL (WINAPI *P)(PSID, LPSTR *);
    P h = (P)host38("ConvertSidToStringSidA");
    LPWSTR w;
    if (h) return h(sid, out);
    if (!out) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *out = NULL;
    if (!rex_ConvertSidToStringSidW(sid, &w)) return FALSE;
    *out = w2a38(w);
    LocalFree(w);
    if (!*out) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    return TRUE;
}

/* ---- security descriptors -------------------------------------------------- */
static const struct { char c[3]; DWORD m; } g_rights[] = {
    { "GA", 0x10000000 }, { "GR", 0x80000000 }, { "GW", 0x40000000 }, { "GX", 0x20000000 },
    { "RC", 0x00020000 }, { "SD", 0x00010000 }, { "WD", 0x00040000 }, { "WO", 0x00080000 },
    { "RP", 0x00000010 }, { "WP", 0x00000020 }, { "CC", 0x00000001 }, { "DC", 0x00000002 },
    { "LC", 0x00000004 }, { "SW", 0x00000008 }, { "LO", 0x00000080 }, { "DT", 0x00000040 },
    { "CR", 0x00000100 }, { "FA", 0x001F01FF }, { "FR", 0x00120089 }, { "FW", 0x00120116 },
    { "FX", 0x001200A0 }, { "KA", 0x000F003F }, { "KR", 0x00020019 }, { "KW", 0x00020006 },
    { "KX", 0x00020019 }, { "NW", 0x00000001 }, { "NR", 0x00000002 }, { "NX", 0x00000004 }
};
static const struct { char c[3]; BYTE t; } g_acetypes[] = {
    { "A", 0 }, { "D", 1 }, { "AU", 2 }, { "AL", 3 }, { "ML", 0x11 }
};
static const struct { char c[3]; BYTE f; } g_aceflags[] = {
    { "OI", 0x01 }, { "CI", 0x02 }, { "NP", 0x04 }, { "IO", 0x08 }, { "ID", 0x10 }, { "SA", 0x40 }, { "FA", 0x80 }
};

typedef struct { BYTE *p; int n, cap; } RX_BUF;
static int put38(RX_BUF *b, const void *d, int n)
{
    if (b->n + n > b->cap) {
        int c = b->cap ? b->cap * 2 : 256; BYTE *q;
        while (c < b->n + n) c *= 2;
        q = (BYTE *)LocalAlloc(LMEM_FIXED, c);
        if (!q) return 0;
        if (b->p) { memcpy(q, b->p, b->n); LocalFree(b->p); }
        b->p = q; b->cap = c;
    }
    if (d) memcpy(b->p + b->n, d, n); else memset(b->p + b->n, 0, n);
    b->n += n;
    return 1;
}
static int is38(const WCHAR *p, const char *c)
{
    int i;
    for (i = 0; c[i]; i++) if ((p[i] & ~32) != (WCHAR)c[i]) return 0;
    return 1;
}
/* "OW", the rights of the owner whoever that is (Windows Vista): an older system never finds this SID in a token.  Who makes the
 * object owns it, so an entry for the user of the process means the same (Python 3.15 makes its temporary folders with "OW"; without
 * it a user who is no administrator could not have used his own folder) */
static void owner38(BYTE *sid)
{
    static const BYTE ow[12] = { 1, 1, 0, 0, 0, 0, 0, 3, 4, 0, 0, 0 }; DWORD v = GetVersion(), n; BYTE b[8 + 68 + 16]; HANDLE t; PSID u;
    if (LOBYTE(LOWORD(v)) >= 6 || (v & 0x80000000UL) || memcmp(sid, ow, 12)) return;
    if (!OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &t) && !OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) return;
    if (GetTokenInformation(t, TokenUser, b, sizeof b, &n) && sidok38((const BYTE *)(u = *(PSID *)b)) && sidlen38((const BYTE *)u) <= 68) memcpy(sid, u, sidlen38((const BYTE *)u));
    CloseHandle(t);
}
/* one ACL ("P"/"AI"/"AR" flags then "(...)" ACEs) into b; *ctl gets the flags.
 * A mandatory label ("ML", Windows Vista) is read and left out: no system
 * that comes here has integrity levels, and an ACL with one is a SACL, for
 * which an object is only made with the security privilege (measured on NT
 * 3.1: Winamp's library gives its mutex "S:(ML;;NW;;;LW)"; CreateMutex failed
 * and the library could not be opened.  Windows XP does not know the text and
 * the program goes on without it).  3: there was nothing else in the ACL */
static int acl38(const WCHAR **pp, RX_BUF *acl, WORD *ctl, int sacl)
{
    const WCHAR *p = *pp; WORD cnt = 0; BYTE hdr[8]; int label = 0;
    for (;;) {
        if (p[0] == 'P' || p[0] == 'p') { *ctl |= sacl ? 0x2000 : 0x1000; p++; continue; }      /* PROTECTED ("PAI" = P + AI) */
        if (is38(p, "AI")) { *ctl |= sacl ? 0x0800 : 0x0400; p += 2; continue; }                  /* AUTO_INHERITED */
        if (is38(p, "AR")) { *ctl |= sacl ? 0x0200 : 0x0100; p += 2; continue; }                  /* AUTO_INHERIT_REQ */
        break;
    }
    if (is38(p, "NO_ACCESS_CONTROL")) { *pp = p + 17; return 2; }                                /* no ACL at all */
    memset(hdr, 0, 8); hdr[0] = 2;
    if (!put38(acl, hdr, 8)) return 0;
    while (*p == '(') {
        BYTE type = 0xFF, flags = 0; DWORD mask = 0; BYTE sid[68]; int i, found;
        p++;
        for (i = 0, found = 0; i < (int)(sizeof g_acetypes / sizeof g_acetypes[0]); i++) {
            int L = lstrlenA(g_acetypes[i].c);
            if (is38(p, g_acetypes[i].c) && p[L] == ';') { type = g_acetypes[i].t; p += L; found = 1; break; }
        }
        if (!found || *p != ';') return 0;
        p++;
        while (*p != ';') {
            for (i = 0, found = 0; i < (int)(sizeof g_aceflags / sizeof g_aceflags[0]); i++)
                if (is38(p, g_aceflags[i].c)) { flags |= g_aceflags[i].f; p += 2; found = 1; break; }
            if (!found) return 0;
        }
        p++;
        if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
            p += 2;
            for (;;) {
                int d = *p >= '0' && *p <= '9' ? *p - '0' : *p >= 'a' && *p <= 'f' ? *p - 'a' + 10 : *p >= 'A' && *p <= 'F' ? *p - 'A' + 10 : -1;
                if (d < 0) break;
                mask = mask * 16 + (DWORD)d; p++;
            }
        } else if (*p >= '0' && *p <= '9') {
            while (*p >= '0' && *p <= '9') mask = mask * 10 + (DWORD)(*p++ - '0');
        } else {
            while (*p != ';') {
                for (i = 0, found = 0; i < (int)(sizeof g_rights / sizeof g_rights[0]); i++)
                    if (is38(p, g_rights[i].c)) {
                        /* NW / NR / NX are the mandatory label's; elsewhere "NW" is not a right */
                        if ((g_rights[i].c[0] == 'N') != (type == 0x11)) continue;
                        mask |= g_rights[i].m; p += 2; found = 1; break;
                    }
                if (!found) return 0;
            }
        }
        if (*p != ';' || p[1] != ';' || p[2] != ';') return 0;   /* object and inherited-object GUIDs: none */
        p += 3;
        {
            int r = sidparse38(&p, sid);
            if (r <= 0) { SetLastError(r < 0 ? ERROR_INVALID_SID : ERROR_INVALID_PARAMETER); return -1; }
        }
        if (*p != ')') return 0;
        p++;
        if (type == 0x11) { label = 1; continue; }
        owner38(sid);
        {
            BYTE ace[8]; WORD sz = (WORD)(8 + sidlen38(sid));
            ace[0] = type; ace[1] = flags; memcpy(ace + 2, &sz, 2); memcpy(ace + 4, &mask, 4);
            if (!put38(acl, ace, 8) || !put38(acl, sid, sidlen38(sid))) return 0;
            cnt++;
        }
    }
    {
        WORD sz = (WORD)acl->n;
        memcpy(acl->p + 2, &sz, 2); memcpy(acl->p + 4, &cnt, 2);
    }
    *pp = p;
    return label && !cnt ? 3 : 1;
}
static int label38(const WCHAR *s)                             /* "(ML;" in it, on a system before Vista */
{
    DWORD e = GetLastError(); int r = 0;
    if (s && LOBYTE(LOWORD(GetVersion())) < 6) for (; *s && !r; s++) r = s[0] == '(' && s[1] == 'M' && s[2] == 'L' && (s[3] == ';' || s[3] == ' ');
    SetLastError(e); return r;
}
REXAPI BOOL WINAPI rex_ConvertStringSecurityDescriptorToSecurityDescriptorW(LPCWSTR s, DWORD rev, PVOID *sd, PULONG n)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, DWORD, PVOID *, PULONG);
    P h = (P)host38("ConvertStringSecurityDescriptorToSecurityDescriptorW");
    const WCHAR *p = s; BYTE owner[68], group[68]; int haveo = 0, haveg = 0;
    RX_BUF dacl, sacl, out; WORD ctl = 0x8000; int hd = 0, hs = 0; DWORD off;
    /* (Windows 2000 and XP know no mandatory labels and refuse a list that has one: it is read here, without the label.
     * Steam makes its pipes with one, and had none on XP) */
    if (h) { if (h(s, rev, sd, n)) return TRUE; if (GetLastError() != ERROR_INVALID_SID && !label38(s)) return FALSE; }       /* (or a name it does not know) */
    if (!s || !sd) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *sd = NULL; if (n) *n = 0;
    if (rev != 1) { SetLastError(ERROR_UNKNOWN_REVISION); return FALSE; }
    memset(&dacl, 0, sizeof dacl); memset(&sacl, 0, sizeof sacl); memset(&out, 0, sizeof out);
    while (*p) {
        int r;
        while (*p == ' ') p++;
        if (!*p) break;
        if (p[1] != ':') goto bad;
        switch (p[0] & ~32) {
        case 'O': p += 2; r = sidparse38(&p, owner); if (r <= 0) { if (r < 0) goto badsid; goto bad; } haveo = 1; break;
        case 'G': p += 2; r = sidparse38(&p, group); if (r <= 0) { if (r < 0) goto badsid; goto bad; } haveg = 1; break;
        case 'D': p += 2; r = acl38(&p, &dacl, &ctl, 0); if (r < 0) goto fail; if (!r) goto bad; ctl |= 0x0004; hd = r == 1; break;
        case 'S': p += 2; r = acl38(&p, &sacl, &ctl, 1); if (r < 0) goto fail; if (!r) goto bad; if (r != 3) { ctl |= 0x0010; hs = r == 1; } break;
        default: goto bad;
        }
    }
    /* SECURITY_DESCRIPTOR_RELATIVE: revision, sbz, control, owner, group, sacl, dacl offsets */
    {
        BYTE hdr[20]; DWORD zero = 0;
        memset(hdr, 0, sizeof hdr);
        if (!put38(&out, hdr, 20)) goto oom;
        off = 20;
        if (haveo) { memcpy(out.p + 4, &off, 4); if (!put38(&out, owner, sidlen38(owner))) goto oom; off += sidlen38(owner); }
        if (haveg) { memcpy(out.p + 8, &off, 4); if (!put38(&out, group, sidlen38(group))) goto oom; off += sidlen38(group); }
        if (hs) { memcpy(out.p + 12, &off, 4); if (!put38(&out, sacl.p, sacl.n)) goto oom; off += sacl.n; }
        if (hd) { memcpy(out.p + 16, &off, 4); if (!put38(&out, dacl.p, dacl.n)) goto oom; off += dacl.n; }
        out.p[0] = 1;
        memcpy(out.p + 2, &ctl, 2);
        (void)zero;
    }
    if (dacl.p) LocalFree(dacl.p);
    if (sacl.p) LocalFree(sacl.p);
    *sd = out.p;
    if (n) *n = (ULONG)out.n;
    return TRUE;
badsid:
    SetLastError(ERROR_INVALID_SID);
    goto fail;
bad:
    SetLastError(ERROR_INVALID_PARAMETER);
    goto fail;
oom:
    SetLastError(ERROR_NOT_ENOUGH_MEMORY);
fail:
    if (dacl.p) LocalFree(dacl.p);
    if (sacl.p) LocalFree(sacl.p);
    if (out.p) LocalFree(out.p);
    return FALSE;
}
REXAPI BOOL WINAPI rex_ConvertStringSecurityDescriptorToSecurityDescriptorA(LPCSTR s, DWORD rev, PVOID *sd, PULONG n)
{
    typedef BOOL (WINAPI *P)(LPCSTR, DWORD, PVOID *, PULONG);
    P h = (P)host38("ConvertStringSecurityDescriptorToSecurityDescriptorA");
    WCHAR *w; BOOL r;
    if (h && h(s, rev, sd, n)) return TRUE;
    if (!s || !sd) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (h && GetLastError() != ERROR_INVALID_SID && !strstr(s, "(ML")) return FALSE;
    w = a2w38(s);
    if (!w) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    r = rex_ConvertStringSecurityDescriptorToSecurityDescriptorW(w, rev, sd, n);
    LocalFree(w);
    return r;
}

/* ---- and back ----------------------------------------------------------------- */
typedef struct { WCHAR *p; int n, cap; } RX_WS;
static int ws38(RX_WS *b, const char *a)
{
    int L = lstrlenA(a), i;
    if (b->n + L + 1 > b->cap) {
        int c = b->cap ? b->cap * 2 : 256; WCHAR *q;
        while (c < b->n + L + 1) c *= 2;
        q = (WCHAR *)LocalAlloc(LMEM_FIXED, c * sizeof(WCHAR));
        if (!q) return 0;
        if (b->p) { memcpy(q, b->p, b->n * sizeof(WCHAR)); LocalFree(b->p); }
        b->p = q; b->cap = c;
    }
    for (i = 0; i < L; i++) b->p[b->n++] = (WCHAR)(BYTE)a[i];
    b->p[b->n] = 0;
    return 1;
}
static int wsid38(RX_WS *b, const BYTE *s)
{
    int i; WCHAR w[200]; char a[200];
    for (i = 0; i < (int)(sizeof g_alias / sizeof g_alias[0]); i++) {
        BYTE t[68];
        mksid38(t, g_alias[i].auth, g_alias[i].n, g_alias[i].sub);
        if (sidlen38(t) == sidlen38(s) && !memcmp(t, s, sidlen38(s))) return ws38(b, g_alias[i].a);
    }
    sidstr38(s, w);
    WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, NULL, NULL);
    return ws38(b, a);
}
static int wacl38(RX_WS *b, const BYTE *acl, WORD ctl, int sacl)
{
    WORD cnt, i; const BYTE *a;
    if (ctl & (sacl ? 0x2000 : 0x1000)) ws38(b, "P");
    if (ctl & (sacl ? 0x0200 : 0x0100)) ws38(b, "AR");
    if (ctl & (sacl ? 0x0800 : 0x0400)) ws38(b, "AI");
    if (!acl) return ws38(b, "NO_ACCESS_CONTROL");
    memcpy(&cnt, acl + 4, 2);
    for (i = 0, a = acl + 8; i < cnt; i++) {
        WORD sz; DWORD mask; int k; char hx[16];
        memcpy(&sz, a + 2, 2); memcpy(&mask, a + 4, 4);
        ws38(b, "(");
        for (k = 0; k < (int)(sizeof g_acetypes / sizeof g_acetypes[0]); k++) if (g_acetypes[k].t == a[0]) { ws38(b, g_acetypes[k].c); break; }
        if (k == (int)(sizeof g_acetypes / sizeof g_acetypes[0])) { wsprintfA(hx, "0x%x", a[0]); ws38(b, hx); }
        ws38(b, ";");
        for (k = 0; k < (int)(sizeof g_aceflags / sizeof g_aceflags[0]); k++) if (a[1] & g_aceflags[k].f) ws38(b, g_aceflags[k].c);
        ws38(b, ";");
        for (k = 0; k < (int)(sizeof g_rights / sizeof g_rights[0]); k++)
            if (g_rights[k].m == mask && (g_rights[k].c[0] == 'N') == (a[0] == 0x11)) { ws38(b, g_rights[k].c); break; }
        if (k == (int)(sizeof g_rights / sizeof g_rights[0])) { wsprintfA(hx, "0x%lx", mask); ws38(b, hx); }
        ws38(b, ";;;");
        if (a[0] <= 3 || a[0] == 0x11) wsid38(b, a + 8);
        ws38(b, ")");
        a += sz;
    }
    return 1;
}
REXAPI BOOL WINAPI rex_ConvertSecurityDescriptorToStringSecurityDescriptorW(PVOID sd, DWORD rev, DWORD info, LPWSTR *out, PULONG len)
{
    typedef BOOL (WINAPI *P)(PVOID, DWORD, DWORD, LPWSTR *, PULONG);
    P h = (P)host38("ConvertSecurityDescriptorToStringSecurityDescriptorW");
    const BYTE *d = (const BYTE *)sd, *own, *grp, *sac, *dac; WORD ctl; RX_WS b;
    if (h) return h(sd, rev, info, out, len);
    if (!sd || !out) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *out = NULL; if (len) *len = 0;
    if (rev != 1) { SetLastError(ERROR_UNKNOWN_REVISION); return FALSE; }
    if (IsBadReadPtr(d, 20) || d[0] != 1) { SetLastError(ERROR_INVALID_SECURITY_DESCR); return FALSE; }
    memcpy(&ctl, d + 2, 2);
    if (ctl & 0x8000) {                                 /* self-relative: offsets */
        DWORD o[4]; memcpy(o, d + 4, 16);
        own = o[0] ? d + o[0] : NULL; grp = o[1] ? d + o[1] : NULL; sac = o[2] ? d + o[2] : NULL; dac = o[3] ? d + o[3] : NULL;
    } else {                                            /* absolute: pointers after the 4-byte header */
        const BYTE * const *pp = (const BYTE * const *)(d + 4);
        own = pp[0]; grp = pp[1]; sac = pp[2]; dac = pp[3];
    }
    memset(&b, 0, sizeof b);
    if (!ws38(&b, "")) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    if ((info & 1) && own && sidok38(own)) { ws38(&b, "O:"); wsid38(&b, own); }
    if ((info & 2) && grp && sidok38(grp)) { ws38(&b, "G:"); wsid38(&b, grp); }
    if ((info & 4) && (ctl & 0x0004)) { ws38(&b, "D:"); wacl38(&b, dac, ctl, 0); }
    if ((info & 0x18) && (ctl & 0x0010)) { ws38(&b, "S:"); wacl38(&b, sac, ctl, 1); }
    *out = b.p;
    if (len) *len = (ULONG)b.n + 1;
    return TRUE;
}
REXAPI BOOL WINAPI rex_ConvertSecurityDescriptorToStringSecurityDescriptorA(PVOID sd, DWORD rev, DWORD info, LPSTR *out, PULONG len)
{
    typedef BOOL (WINAPI *P)(PVOID, DWORD, DWORD, LPSTR *, PULONG);
    P h = (P)host38("ConvertSecurityDescriptorToStringSecurityDescriptorA");
    LPWSTR w;
    if (h) return h(sd, rev, info, out, len);
    if (!out) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *out = NULL;
    if (!rex_ConvertSecurityDescriptorToStringSecurityDescriptorW(sd, rev, info, &w, NULL)) return FALSE;
    *out = w2a38(w);
    LocalFree(w);
    if (!*out) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    if (len) *len = (ULONG)lstrlenA(*out) + 1;
    return TRUE;
}
