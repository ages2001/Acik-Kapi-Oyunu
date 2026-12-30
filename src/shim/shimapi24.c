/*
 * shimapi24.c - REXSHIM batch 24: what Windows 9x only stubs - security
 *               descriptors, ACLs and SIDs as data; file range locks
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows 95 / 98 / ME have no security model, and their ADVAPI32 exports the
 * NT security functions as stubs (see shimhost.h; the stub routine, read from
 * the Windows 95 KERNEL32: SetLastError(ERROR_CALL_NOT_IMPLEMENTED), then 0,
 * 1, -1, 50 or 120 by the high nibble of CL).  InitializeSecurityDescriptor
 * "succeeds" there without touching the structure and InitializeAcl fails -
 * Firefox builds a descriptor with an empty DACL for every frozen shared
 * memory block, gets FALSE and stops with
 * MOZ_RELEASE_ASSERT(mMap.initialized()).
 *
 * A security descriptor, an ACL and a SID are plain memory layouts, and the
 * functions that build and read them need no kernel: they are implemented
 * here with the checks and error codes of NT's (RtlCreateAcl, RtlAddAce,
 * RtlValidSid, ...).  What 9x cannot do is *enforce* a descriptor - objects
 * created with one are simply unprotected, as every object is there.
 * Bound to REXSHIM only where the system's function is such a stub.
 *
 * The access-control helpers of NT 4.0 (at the end of this file):
 * SetEntriesInAcl, GetExplicitEntriesFromAcl, Get/SetNamedSecurityInfo and
 * Get/SetSecurityInfo do not exist on NT 3.x (and are stubs on 9x).  They
 * are built here from what NT 3.1 has - Get/SetFileSecurity,
 * RegGet/SetKeySecurity, Get/SetKernelObjectSecurity,
 * Get/SetUserObjectSecurity - and the ACL is edited as data.  On Windows 9x
 * "set" succeeds without effect and "get" describes the object as it is
 * there: owned by Everyone, no DACL (access for all).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

typedef struct { BYTE Revision, Sbz1; WORD Control; DWORD Owner, Group, Sacl, Dacl; } RX_SD;   /* both forms: pointers or offsets */
typedef struct { BYTE AclRevision, Sbz1; WORD AclSize, AceCount, Sbz2; } RX_ACL;
typedef struct { BYTE AceType, AceFlags; WORD AceSize; } RX_ACEH;
typedef struct { BYTE Revision, Count; BYTE Auth[6]; DWORD Sub[1]; } RX_SID;

#define SE_SELFREL 0x8000

static BOOL fail24(DWORD e) { SetLastError(e); return FALSE; }

/* ---- SIDs ---- */
REXAPI BOOL WINAPI rex_IsValidSid(PSID p)
{
    RX_SID *s = (RX_SID *)p;
    return s && !IsBadReadPtr(s, 8) && s->Revision == 1 && s->Count <= 15;
}
REXAPI DWORD WINAPI rex_GetSidLengthRequired(UCHAR n) { return 8 + 4 * (DWORD)n; }
REXAPI DWORD WINAPI rex_GetLengthSid(PSID p) { return 8 + 4 * (DWORD)((RX_SID *)p)->Count; }
REXAPI BOOL WINAPI rex_InitializeSid(PSID p, PSID_IDENTIFIER_AUTHORITY a, BYTE n)
{
    RX_SID *s = (RX_SID *)p;
    if (!s || !a || n > 15) return fail24(ERROR_INVALID_PARAMETER);
    s->Revision = 1; s->Count = n; memcpy(s->Auth, a, 6);
    memset(s->Sub, 0, 4 * (size_t)n);
    return TRUE;
}
REXAPI PSID_IDENTIFIER_AUTHORITY WINAPI rex_GetSidIdentifierAuthority(PSID p) { return (PSID_IDENTIFIER_AUTHORITY)((RX_SID *)p)->Auth; }
REXAPI PDWORD WINAPI rex_GetSidSubAuthority(PSID p, DWORD i) { return &((RX_SID *)p)->Sub[i]; }
REXAPI PUCHAR WINAPI rex_GetSidSubAuthorityCount(PSID p) { return &((RX_SID *)p)->Count; }
REXAPI BOOL WINAPI rex_EqualSid(PSID a, PSID b)
{
    RX_SID *x = (RX_SID *)a, *y = (RX_SID *)b;
    if (!rex_IsValidSid(a) || !rex_IsValidSid(b)) return fail24(ERROR_INVALID_SID);
    SetLastError(ERROR_SUCCESS);
    return x->Count == y->Count && !memcmp(x, y, 8 + 4 * (size_t)x->Count);
}
REXAPI BOOL WINAPI rex_EqualPrefixSid(PSID a, PSID b)
{
    RX_SID *x = (RX_SID *)a, *y = (RX_SID *)b;
    if (!rex_IsValidSid(a) || !rex_IsValidSid(b)) return fail24(ERROR_INVALID_SID);
    SetLastError(ERROR_SUCCESS);
    if (x->Count != y->Count) return FALSE;
    if (!x->Count) return !memcmp(x, y, 8);
    return !memcmp(x, y, 8 + 4 * (size_t)(x->Count - 1));
}
REXAPI BOOL WINAPI rex_CopySid(DWORD n, PSID d, PSID s)
{
    DWORD need;
    if (!rex_IsValidSid(s)) return fail24(ERROR_INVALID_SID);
    need = rex_GetLengthSid(s);
    if (!d || n < need) return fail24(ERROR_INSUFFICIENT_BUFFER);
    memmove(d, s, need);
    return TRUE;
}
REXAPI BOOL WINAPI rex_AllocateAndInitializeSid(PSID_IDENTIFIER_AUTHORITY a, BYTE n, DWORD s0, DWORD s1, DWORD s2, DWORD s3,
                                              DWORD s4, DWORD s5, DWORD s6, DWORD s7, PSID *out)
{
    RX_SID *s; DWORD v[8]; int i;
    if (!a || !out || n > 8) return fail24(ERROR_INVALID_SID);
    s = (RX_SID *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 8 + 4 * 8);
    if (!s) return fail24(ERROR_NOT_ENOUGH_MEMORY);
    v[0] = s0; v[1] = s1; v[2] = s2; v[3] = s3; v[4] = s4; v[5] = s5; v[6] = s6; v[7] = s7;
    s->Revision = 1; s->Count = n; memcpy(s->Auth, a, 6);
    for (i = 0; i < n; i++) s->Sub[i] = v[i];
    *out = (PSID)s;
    return TRUE;
}
REXAPI PVOID WINAPI rex_FreeSid(PSID p)
{
    if (p) HeapFree(GetProcessHeap(), 0, p);
    return NULL;
}

/* ---- ACLs ---- */
static RX_ACEH *end24(RX_ACL *a)              /* behind the last ACE; NULL: the list is damaged */
{
    BYTE *p = (BYTE *)(a + 1), *lim = (BYTE *)a + a->AclSize; int i;
    for (i = 0; i < a->AceCount; i++) {
        RX_ACEH *h = (RX_ACEH *)p;
        if (p + sizeof *h > lim || h->AceSize < sizeof *h || p + h->AceSize > lim) return NULL;
        p += h->AceSize;
    }
    return (RX_ACEH *)p;
}
REXAPI BOOL WINAPI rex_InitializeAcl(PACL p, DWORD len, DWORD rev)
{
    RX_ACL *a = (RX_ACL *)p;
    if (len < sizeof *a) return fail24(ERROR_INSUFFICIENT_BUFFER);
    if (!a || rev < 2 || rev > 4 || len > 0xFFFF) return fail24(ERROR_INVALID_PARAMETER);
    a->AclRevision = (BYTE)rev; a->Sbz1 = 0; a->AclSize = (WORD)(len & ~3U); a->AceCount = 0; a->Sbz2 = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_IsValidAcl(PACL p)
{
    RX_ACL *a = (RX_ACL *)p;
    if (!a || IsBadReadPtr(a, sizeof *a) || a->AclRevision < 2 || a->AclRevision > 4 || a->AclSize < sizeof *a) return FALSE;
    return end24(a) != NULL;
}
REXAPI BOOL WINAPI rex_GetAclInformation(PACL p, LPVOID out, DWORD len, DWORD cls)
{
    RX_ACL *a = (RX_ACL *)p; RX_ACEH *e;
    if (!a || !out) return fail24(ERROR_INVALID_PARAMETER);
    if (cls == 1) {                               /* AclRevisionInformation */
        if (len < 4) return fail24(ERROR_INSUFFICIENT_BUFFER);
        *(DWORD *)out = a->AclRevision; return TRUE;
    }
    if (cls == 2) {                               /* AclSizeInformation */
        DWORD *o = (DWORD *)out;
        if (len < 12) return fail24(ERROR_INSUFFICIENT_BUFFER);
        e = end24(a); if (!e) return fail24(ERROR_INVALID_ACL);
        o[0] = a->AceCount; o[1] = (DWORD)((BYTE *)e - (BYTE *)a); o[2] = a->AclSize - o[1];
        return TRUE;
    }
    return fail24(ERROR_INVALID_PARAMETER);
}
REXAPI BOOL WINAPI rex_FindFirstFreeAce(PACL p, LPVOID *out)
{
    RX_ACL *a = (RX_ACL *)p; RX_ACEH *e;
    if (!rex_IsValidAcl(p) || !out) return fail24(ERROR_INVALID_ACL);
    e = end24(a);
    *out = ((BYTE *)e < (BYTE *)a + a->AclSize) ? (LPVOID)e : NULL;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetAce(PACL p, DWORD idx, LPVOID *out)
{
    RX_ACL *a = (RX_ACL *)p; BYTE *q; DWORD i;
    if (!rex_IsValidAcl(p) || !out) return fail24(ERROR_INVALID_ACL);
    if (idx >= a->AceCount) return fail24(ERROR_INVALID_PARAMETER);
    q = (BYTE *)(a + 1);
    for (i = 0; i < idx; i++) q += ((RX_ACEH *)q)->AceSize;
    *out = q;
    return TRUE;
}
REXAPI BOOL WINAPI rex_DeleteAce(PACL p, DWORD idx)
{
    RX_ACL *a = (RX_ACL *)p; BYTE *q, *e; DWORD i; WORD sz;
    if (!rex_IsValidAcl(p)) return fail24(ERROR_INVALID_ACL);
    if (idx >= a->AceCount) return fail24(ERROR_INVALID_PARAMETER);
    q = (BYTE *)(a + 1); e = (BYTE *)end24(a);
    for (i = 0; i < idx; i++) q += ((RX_ACEH *)q)->AceSize;
    sz = ((RX_ACEH *)q)->AceSize;
    memmove(q, q + sz, (size_t)(e - (q + sz)));
    memset(e - sz, 0, sz);
    a->AceCount--;
    return TRUE;
}
REXAPI BOOL WINAPI rex_AddAce(PACL p, DWORD rev, DWORD start, LPVOID list, DWORD len)
{
    RX_ACL *a = (RX_ACL *)p; BYTE *q, *e, *l = (BYTE *)list; DWORD i, n = 0, off = 0;
    if (!rex_IsValidAcl(p)) return fail24(ERROR_INVALID_ACL);
    if (!list) return fail24(ERROR_INVALID_PARAMETER);
    while (off < len) {                            /* the list must be whole ACEs */
        RX_ACEH *h = (RX_ACEH *)(l + off);
        if (off + sizeof *h > len || h->AceSize < sizeof *h || off + h->AceSize > len) return fail24(ERROR_INVALID_PARAMETER);
        off += h->AceSize; n++;
    }
    e = (BYTE *)end24(a);
    if (e + len > (BYTE *)a + a->AclSize) return fail24(ERROR_ALLOTTED_SPACE_EXCEEDED);
    if (rev > a->AclRevision) { if (rev > 4) return fail24(ERROR_INVALID_PARAMETER); a->AclRevision = (BYTE)rev; }
    q = (BYTE *)(a + 1);
    for (i = 0; i < start && i < a->AceCount; i++) q += ((RX_ACEH *)q)->AceSize;
    memmove(q + len, q, (size_t)(e - q));
    memcpy(q, list, len);
    a->AceCount = (WORD)(a->AceCount + n);
    return TRUE;
}
/* one ACE of the "mask + SID" kind at the end */
static BOOL ace24(PACL p, DWORD rev, BYTE type, BYTE flags, DWORD mask, PSID sid)
{
    RX_ACL *a = (RX_ACL *)p; RX_ACEH *h; DWORD sl, need;
    if (!rex_IsValidAcl(p)) return fail24(ERROR_INVALID_ACL);
    if (!rex_IsValidSid(sid)) return fail24(ERROR_INVALID_SID);
    if (rev < 2 || rev > 4) return fail24(ERROR_REVISION_MISMATCH);
    sl = rex_GetLengthSid(sid); need = sizeof *h + 4 + sl;
    h = end24(a);
    if ((BYTE *)h + need > (BYTE *)a + a->AclSize) return fail24(ERROR_ALLOTTED_SPACE_EXCEEDED);
    h->AceType = type; h->AceFlags = flags; h->AceSize = (WORD)need;
    *(DWORD *)(h + 1) = mask; memcpy((BYTE *)(h + 1) + 4, sid, sl);
    a->AceCount++;
    if (rev > a->AclRevision) a->AclRevision = (BYTE)rev;
    return TRUE;
}
/* for AddAccessAllowedAceEx / AddAccessDeniedAceEx (shimapi12.c) on a host without the plain functions */
BOOL rexsh_ace(PACL a, DWORD rev, BYTE type, BYTE flags, DWORD mask, PSID sid) { return ace24(a, rev, type, flags, mask, sid); }
REXAPI BOOL WINAPI rex_AddAccessAllowedAce(PACL a, DWORD rev, DWORD mask, PSID sid) { return ace24(a, rev, 0, 0, mask, sid); }
REXAPI BOOL WINAPI rex_AddAccessDeniedAce(PACL a, DWORD rev, DWORD mask, PSID sid) { return ace24(a, rev, 1, 0, mask, sid); }
REXAPI BOOL WINAPI rex_AddAuditAccessAce(PACL a, DWORD rev, DWORD mask, PSID sid, BOOL ok, BOOL bad)
{
    return ace24(a, rev, 2, (BYTE)((ok ? 0x40 : 0) | (bad ? 0x80 : 0)), mask, sid);
}

/* ---- security descriptors ---- */
static void *part24(RX_SD *d, DWORD v)        /* a member as a pointer, in either form */
{
    if (!v) return NULL;
    return (d->Control & SE_SELFREL) ? (void *)((BYTE *)d + v) : (void *)(ULONG_PTR)v;
}
REXAPI BOOL WINAPI rex_InitializeSecurityDescriptor(PSECURITY_DESCRIPTOR p, DWORD rev)
{
    RX_SD *d = (RX_SD *)p;
    if (rev != 1) return fail24(ERROR_UNKNOWN_REVISION);
    if (!d) return fail24(ERROR_INVALID_PARAMETER);
    memset(d, 0, sizeof *d); d->Revision = 1;
    return TRUE;
}
REXAPI BOOL WINAPI rex_IsValidSecurityDescriptor(PSECURITY_DESCRIPTOR p)
{
    RX_SD *d = (RX_SD *)p; void *q;
    if (!d || IsBadReadPtr(d, sizeof *d) || d->Revision != 1) return fail24(ERROR_INVALID_SECURITY_DESCR);
    if ((q = part24(d, d->Owner)) != NULL && !rex_IsValidSid(q)) return fail24(ERROR_INVALID_SECURITY_DESCR);
    if ((q = part24(d, d->Group)) != NULL && !rex_IsValidSid(q)) return fail24(ERROR_INVALID_SECURITY_DESCR);
    if ((d->Control & 0x04) && (q = part24(d, d->Dacl)) != NULL && !rex_IsValidAcl((PACL)q)) return fail24(ERROR_INVALID_SECURITY_DESCR);
    if ((d->Control & 0x10) && (q = part24(d, d->Sacl)) != NULL && !rex_IsValidAcl((PACL)q)) return fail24(ERROR_INVALID_SECURITY_DESCR);
    return TRUE;
}
static DWORD up24(DWORD n) { return (n + 3) & ~3U; }
REXAPI DWORD WINAPI rex_GetSecurityDescriptorLength(PSECURITY_DESCRIPTOR p)
{
    RX_SD *d = (RX_SD *)p; DWORD n = sizeof *d; void *q;
    if ((q = part24(d, d->Owner)) != NULL) n += up24(rex_GetLengthSid(q));
    if ((q = part24(d, d->Group)) != NULL) n += up24(rex_GetLengthSid(q));
    if ((d->Control & 0x04) && (q = part24(d, d->Dacl)) != NULL) n += up24(((RX_ACL *)q)->AclSize);
    if ((d->Control & 0x10) && (q = part24(d, d->Sacl)) != NULL) n += up24(((RX_ACL *)q)->AclSize);
    return n;
}
REXAPI BOOL WINAPI rex_GetSecurityDescriptorControl(PSECURITY_DESCRIPTOR p, PWORD ctl, LPDWORD rev)
{
    RX_SD *d = (RX_SD *)p;
    if (!d || d->Revision != 1) return fail24(ERROR_UNKNOWN_REVISION);
    if (ctl) *ctl = d->Control;
    if (rev) *rev = d->Revision;
    return TRUE;
}
/* Windows 2000: the bits about inheriting (automatic, asked for, protected
 * from it).  Older systems keep them with the descriptor and pass nothing on
 * by themselves, which is what "protected" asks for (measured: HxDs.dll of
 * Office 2007 makes its data folder only when this succeeds). */
REXAPI BOOL WINAPI rex_SetSecurityDescriptorControl(PSECURITY_DESCRIPTOR p, DWORD mask, DWORD bits)
{
    RX_SD *d = (RX_SD *)p; WORD m = (WORD)mask, b = (WORD)bits;
    if (!d || d->Revision != 1) return fail24(ERROR_UNKNOWN_REVISION);
    if ((m & ~0x3F00) || (b & ~m)) return fail24(ERROR_INVALID_PARAMETER);
    d->Control = (WORD)((d->Control & ~m) | b);
    return TRUE;
}
static BOOL setacl24(PSECURITY_DESCRIPTOR p, BOOL present, PACL acl, BOOL deflt, int sacl)
{
    RX_SD *d = (RX_SD *)p; WORD bp = sacl ? 0x10 : 0x04, bd = sacl ? 0x20 : 0x08;
    if (!d || d->Revision != 1) return fail24(ERROR_UNKNOWN_REVISION);
    if (d->Control & SE_SELFREL) return fail24(ERROR_INVALID_SECURITY_DESCR);
    if (!present) { d->Control &= (WORD)~bp; return TRUE; }
    d->Control |= bp;
    if (sacl) d->Sacl = (DWORD)(ULONG_PTR)acl; else d->Dacl = (DWORD)(ULONG_PTR)acl;
    if (deflt) d->Control |= bd; else d->Control &= (WORD)~bd;
    return TRUE;
}
static BOOL getacl24(PSECURITY_DESCRIPTOR p, LPBOOL present, PACL *acl, LPBOOL deflt, int sacl)
{
    RX_SD *d = (RX_SD *)p; WORD bp = sacl ? 0x10 : 0x04, bd = sacl ? 0x20 : 0x08;
    if (!d || d->Revision != 1) return fail24(ERROR_UNKNOWN_REVISION);
    if (present) *present = (d->Control & bp) != 0;
    if (d->Control & bp) {
        if (acl) *acl = (PACL)part24(d, sacl ? d->Sacl : d->Dacl);
        if (deflt) *deflt = (d->Control & bd) != 0;
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetSecurityDescriptorDacl(PSECURITY_DESCRIPTOR p, BOOL pr, PACL a, BOOL df) { return setacl24(p, pr, a, df, 0); }
REXAPI BOOL WINAPI rex_SetSecurityDescriptorSacl(PSECURITY_DESCRIPTOR p, BOOL pr, PACL a, BOOL df) { return setacl24(p, pr, a, df, 1); }
REXAPI BOOL WINAPI rex_GetSecurityDescriptorDacl(PSECURITY_DESCRIPTOR p, LPBOOL pr, PACL *a, LPBOOL df) { return getacl24(p, pr, a, df, 0); }
REXAPI BOOL WINAPI rex_GetSecurityDescriptorSacl(PSECURITY_DESCRIPTOR p, LPBOOL pr, PACL *a, LPBOOL df) { return getacl24(p, pr, a, df, 1); }
static BOOL setsid24(PSECURITY_DESCRIPTOR p, PSID sid, BOOL deflt, int group)
{
    RX_SD *d = (RX_SD *)p; WORD bd = group ? 0x02 : 0x01;
    if (!d || d->Revision != 1) return fail24(ERROR_UNKNOWN_REVISION);
    if (d->Control & SE_SELFREL) return fail24(ERROR_INVALID_SECURITY_DESCR);
    if (group) d->Group = (DWORD)(ULONG_PTR)sid; else d->Owner = (DWORD)(ULONG_PTR)sid;
    if (deflt) d->Control |= bd; else d->Control &= (WORD)~bd;
    return TRUE;
}
static BOOL getsid24(PSECURITY_DESCRIPTOR p, PSID *sid, LPBOOL deflt, int group)
{
    RX_SD *d = (RX_SD *)p;
    if (!d || d->Revision != 1) return fail24(ERROR_UNKNOWN_REVISION);
    if (sid) *sid = (PSID)part24(d, group ? d->Group : d->Owner);
    if (deflt) *deflt = (d->Control & (group ? 0x02 : 0x01)) != 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetSecurityDescriptorOwner(PSECURITY_DESCRIPTOR p, PSID s, BOOL df) { return setsid24(p, s, df, 0); }
REXAPI BOOL WINAPI rex_SetSecurityDescriptorGroup(PSECURITY_DESCRIPTOR p, PSID s, BOOL df) { return setsid24(p, s, df, 1); }
REXAPI BOOL WINAPI rex_GetSecurityDescriptorOwner(PSECURITY_DESCRIPTOR p, PSID *s, LPBOOL df) { return getsid24(p, s, df, 0); }
REXAPI BOOL WINAPI rex_GetSecurityDescriptorGroup(PSECURITY_DESCRIPTOR p, PSID *s, LPBOOL df) { return getsid24(p, s, df, 1); }
REXAPI BOOL WINAPI rex_MakeSelfRelativeSD(PSECURITY_DESCRIPTOR ab, PSECURITY_DESCRIPTOR rel, LPDWORD len)
{
    RX_SD *a = (RX_SD *)ab, *r = (RX_SD *)rel; DWORD need, off; void *q;
    if (!a || !len || a->Revision != 1) return fail24(ERROR_INVALID_SECURITY_DESCR);
    if (a->Control & SE_SELFREL) return fail24(ERROR_BAD_DESCRIPTOR_FORMAT);
    need = rex_GetSecurityDescriptorLength(ab);
    if (*len < need || !r) { *len = need; return fail24(ERROR_INSUFFICIENT_BUFFER); }
    *len = need;
    memset(r, 0, need); r->Revision = 1; r->Control = (WORD)(a->Control | SE_SELFREL); off = sizeof *r;
    if ((q = part24(a, a->Owner)) != NULL) { DWORD n = rex_GetLengthSid(q); memcpy((BYTE *)r + off, q, n); r->Owner = off; off += up24(n); }
    if ((q = part24(a, a->Group)) != NULL) { DWORD n = rex_GetLengthSid(q); memcpy((BYTE *)r + off, q, n); r->Group = off; off += up24(n); }
    if ((a->Control & 0x10) && (q = part24(a, a->Sacl)) != NULL) { DWORD n = ((RX_ACL *)q)->AclSize; memcpy((BYTE *)r + off, q, n); r->Sacl = off; off += up24(n); }
    if ((a->Control & 0x04) && (q = part24(a, a->Dacl)) != NULL) { DWORD n = ((RX_ACL *)q)->AclSize; memcpy((BYTE *)r + off, q, n); r->Dacl = off; off += up24(n); }
    return TRUE;
}

/* ---- file range locks ----
 * LockFileEx / UnlockFileEx are stubs on 9x; LockFile is real but knows only exclusive locks
 * and never waits.  SQLite (which a program that reports itself as NT drives through
 * LockFileEx) needs shared locks: several connections of one process hold one on the same
 * database file.  They are emulated the way SQLite itself does it on Windows 9x: a shared
 * lock on a range is an exclusive lock on one byte of it, chosen at random, so that readers
 * rarely meet while a writer locking the whole range still excludes them all.  A shared
 * lock on a single byte is therefore exclusive.  A waiting lock polls.
 *
 * Where the locks are: on Windows 9x a locked byte cannot be read through a mapped view of
 * the file either - the whole page faults (measured on 95 RTM, src/test/fstest.c: lock
 * bytes 120..127, map the file, read view+0x20: fault; unlock: fine).  NT keeps locks and
 * mappings apart, and SQLite relies on it: the lock bytes of its shared-memory file lie in
 * the first page it maps, so Firefox died with an in-page error inside its database code.
 * The emulated locks are therefore taken 2 GB away from where the program asks (offset
 * XOR 0x80000000, one-to-one, so programs still exclude each other exactly), where a
 * Windows 9x file has no data to map. */
#define FAR24(off) ((off) ^ 0x80000000UL)
typedef BOOL (WINAPI *P_LFX)(HANDLE, DWORD, DWORD, DWORD, DWORD, LPOVERLAPPED);
typedef BOOL (WINAPI *P_UFX)(HANDLE, DWORD, DWORD, DWORD, LPOVERLAPPED);
typedef struct { HANDLE h; DWORD lo, hi, len, byte; } RX_SHL;
static RX_SHL g_shl[64]; static CRITICAL_SECTION g_shlcs; static LONG volatile g_shlinit;
static void shl24(void)
{
    rexl_cs_once(&g_shlinit, &g_shlcs);
}
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c: REX_TRACE=file */
static BOOL lock9x24(HANDLE h, DWORD fl, DWORD lo, DWORD hi, LPOVERLAPPED ov);
REXAPI BOOL WINAPI rex_LockFileEx(HANDLE h, DWORD fl, DWORD res, DWORD lo, DWORD hi, LPOVERLAPPED ov)
{
    P_LFX host = (P_LFX)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "LockFileEx");
    BOOL r;
    if (host) { if (ov && !(GetVersion() & 0x80000000UL) && LOBYTE(LOWORD(GetVersion())) < 4) ov->Internal = 0x103; return host(h, fl, res, lo, hi, ov); }        /* (see BEGIN26 in shimapi26.c) */
    r = lock9x24(h, fl, lo, hi, ov);
    if (!r) rexsh_trace("LockFileEx", (fl & LOCKFILE_EXCLUSIVE_LOCK) ? "exclusive" : "shared", ov ? ov->Offset : 0, lo);
    return r;
}
/* "The whole file" (Rust's File::lock and others: FFFFFFFFh:FFFFFFFFh bytes) is error 87 to Windows 9x, whose files end at
 * 4 GB: Firefox 162's crash reporter gave up on it.  All up to 2 GB is locked then, where every other lock of such a
 * file is taken too (FAR24 turns the two halves round) */
static void whole24(DWORD off, DWORD *lo, DWORD *hi)
{
    DWORD at = off & 0x7FFFFFFFUL;
    if (*hi || *lo > 0x7FFFFFFFUL - at) { *hi = 0; *lo = 0x7FFFFFFFUL - at; if (!*lo) *lo = 1; }
}
static BOOL lock9x24(HANDLE h, DWORD fl, DWORD lo, DWORD hi, LPOVERLAPPED ov)
{
    DWORD olo, ohi; int i, tries;
    if (!ov) return fail24(ERROR_INVALID_PARAMETER);
    olo = ov->Offset; ohi = ov->OffsetHigh; whole24(olo, &lo, &hi);
    if (!(fl & LOCKFILE_EXCLUSIVE_LOCK) && !hi && lo > 1) {
        static DWORD seed;
        shl24();
        for (tries = 0; ; tries++) {
            DWORD b;
            if (!seed) seed = GetTickCount() ^ GetCurrentThreadId();
            seed = seed * 1103515245UL + 12345UL;
            b = FAR24(olo + ((seed >> 8) % lo));
            if (LockFile(h, b, ohi, 1, 0)) {
                EnterCriticalSection(&g_shlcs);
                for (i = 0; i < 64 && g_shl[i].h; i++) ;
                if (i < 64) { g_shl[i].h = h; g_shl[i].lo = olo; g_shl[i].hi = ohi; g_shl[i].len = lo; g_shl[i].byte = b; }
                LeaveCriticalSection(&g_shlcs);
                if (i == 64) { UnlockFile(h, b, ohi, 1, 0); return fail24(ERROR_TOO_MANY_OPEN_FILES); }
                return TRUE;
            }
            if (GetLastError() != ERROR_LOCK_VIOLATION) return FALSE;
            if (fl & LOCKFILE_FAIL_IMMEDIATELY) { if (tries >= 8) return fail24(ERROR_LOCK_VIOLATION); }
            else Sleep(tries < 50 ? 1 : 10);
        }
    }
    for (;;) {
        if (LockFile(h, FAR24(olo), ohi, lo, hi)) return TRUE;
        if ((fl & LOCKFILE_FAIL_IMMEDIATELY) || GetLastError() != ERROR_LOCK_VIOLATION) return FALSE;
        Sleep(10);
    }
}
REXAPI BOOL WINAPI rex_UnlockFileEx(HANDLE h, DWORD res, DWORD lo, DWORD hi, LPOVERLAPPED ov)
{
    P_UFX host = (P_UFX)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "UnlockFileEx");
    int i; DWORD b = 0; BOOL shared = FALSE;
    if (host) return host(h, res, lo, hi, ov);
    if (!ov) return fail24(ERROR_INVALID_PARAMETER);
    whole24(ov->Offset, &lo, &hi); shl24();
    EnterCriticalSection(&g_shlcs);
    for (i = 0; i < 64; i++)
        if (g_shl[i].h == h && g_shl[i].lo == ov->Offset && g_shl[i].hi == ov->OffsetHigh && g_shl[i].len == lo) {
            b = g_shl[i].byte; g_shl[i].h = NULL; shared = TRUE; break;
        }
    LeaveCriticalSection(&g_shlcs);
    {
        BOOL r = shared ? UnlockFile(h, b, ov->OffsetHigh, 1, 0) : UnlockFile(h, FAR24(ov->Offset), ov->OffsetHigh, lo, hi);
        if (!r) {
            /* Windows 9x says ERROR_LOCK_VIOLATION for a range this handle has
             * not locked; NT says ERROR_NOT_LOCKED, the one answer SQLite takes
             * for "nothing to unlock" (winUnlockReadLock: anything else is
             * SQLITE_IOERR_UNLOCK, which Firefox's IndexedDB reported as
             * UnknownErr, ActorsParent.cpp:557) */
            DWORD e = GetLastError();
            rexsh_trace("UnlockFileEx", shared ? "shared" : "exclusive", ov->Offset, lo);
            SetLastError(e == ERROR_LOCK_VIOLATION ? ERROR_NOT_LOCKED : e);
        }
        return r;
    }
}
/* GetCharWidth32A: Windows 95 has only the older name for the same thing */
REXAPI BOOL WINAPI rex_GetCharWidth32A(HDC dc, UINT first, UINT last, LPINT out)
{
    typedef BOOL (WINAPI *P)(HDC, UINT, UINT, LPINT);
    P host = (P)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "GetCharWidth32A");
    return host ? host(dc, first, last, out) : GetCharWidthA(dc, first, last, out);
}

/* ------------------------------------------------------------------------
 * Process and thread times, shutdown order (Windows 9x stubs)
 *
 * The DOS-based kernel keeps no CPU-time accounts, so GetProcessTimes and
 * GetThreadTimes are stubs there.  What can be said truthfully: when a
 * process started - REXSHIM notes the time it is loaded, which is while the
 * process starts, and leaves it in a small named section
 * ("RexProcT.<process id>") for the other processes that run under REX -
 * that nothing has exited, and no CPU time: reported as zero, not invented.
 * So the calling process (by the pseudo handle or a real one) and every
 * other process with REXSHIM in it answer; a process without it fails as
 * before, and so does a thread other than the calling one.  Programs use the
 * creation time for their "time since start" clocks (Firefox:
 * TimeStamp::ProcessCreation) and ask for the times of their own process by
 * a handle from OpenProcess (Firefox's process list - without an answer it
 * shows nothing at all).
 *
 * SetProcessShutdownParameters / GetProcessShutdownParameters: 9x ends
 * processes in no promised order; the level and flags are kept and given
 * back, which is all a program can observe.
 */
static FILETIME g_start24;
static DWORD g_shlevel24 = 0x280, g_shflags24;
DWORD rexsh_real_pid(HANDLE h);                  /* shimapi.c */
DWORD rexsh_9x_object(HANDLE h);                 /* shimapi11.c */

void rexsh_start_init(void)
{   /* (GetSystemTimeAsFileTime is not in NT 3.1) */
    SYSTEMTIME st;
    GetSystemTime(&st); SystemTimeToFileTime(&st, &g_start24);
    if (GetVersion() & 0x80000000UL) {           /* kept open for the life of the process */
        char n[40]; HANDLE m; FILETIME *v;
        wsprintfA(n, "RexProcT.%08lX", GetCurrentProcessId());
        m = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 16, n);
        v = m ? (FILETIME *)MapViewOfFile(m, FILE_MAP_WRITE, 0, 0, 16) : NULL;
        if (v) { *v = g_start24; UnmapViewOfFile(v); }
    }
}

static BOOL times24(const FILETIME *start, LPFILETIME c, LPFILETIME e, LPFILETIME k, LPFILETIME u)
{
    if (c) *c = *start;
    if (e) { e->dwLowDateTime = e->dwHighDateTime = 0; }
    if (k) { k->dwLowDateTime = k->dwHighDateTime = 0; }
    if (u) { u->dwLowDateTime = u->dwHighDateTime = 0; }
    return TRUE;
}

REXAPI BOOL WINAPI rex_GetProcessTimes(HANDLE h, LPFILETIME c, LPFILETIME e, LPFILETIME k, LPFILETIME u)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPFILETIME, LPFILETIME, LPFILETIME, LPFILETIME);
    P host = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetProcessTimes");
    DWORD pid; char n[40]; HANDLE m; FILETIME *v, start;
    if (host) return host(h, c, e, k, u);
    if (h == GetCurrentProcess()) return times24(&g_start24, c, e, k, u);
    pid = rexsh_real_pid(h);
    if (!pid) return fail24(ERROR_INVALID_HANDLE);
    if (pid == GetCurrentProcessId()) return times24(&g_start24, c, e, k, u);
    wsprintfA(n, "RexProcT.%08lX", pid);
    m = OpenFileMappingA(FILE_MAP_READ, FALSE, n);
    v = m ? (FILETIME *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 16) : NULL;
    if (v) { start = *v; UnmapViewOfFile(v); }
    if (m) CloseHandle(m);
    if (!v) return fail24(ERROR_CALL_NOT_IMPLEMENTED);   /* a process the system keeps no times of */
    return times24(&start, c, e, k, u);
}

REXAPI BOOL WINAPI rex_GetThreadTimes(HANDLE h, LPFILETIME c, LPFILETIME e, LPFILETIME k, LPFILETIME u)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPFILETIME, LPFILETIME, LPFILETIME, LPFILETIME);
    P host = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetThreadTimes");
    if (host) return host(h, c, e, k, u);
    if (h != GetCurrentThread()) {               /* a real handle to the calling thread is the same thread */
        HANDLE d = NULL; DWORD a = 0, b;
        if (DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &d, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
            a = rexsh_9x_object(d);
            CloseHandle(d);
        }
        b = rexsh_9x_object(h);
        if (!a || a != b) return fail24(ERROR_CALL_NOT_IMPLEMENTED);
    }
    return times24(&g_start24, c, e, k, u);
}

REXAPI BOOL WINAPI rex_SetProcessShutdownParameters(DWORD level, DWORD flags)
{
    typedef BOOL (WINAPI *P)(DWORD, DWORD);
    P host = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "SetProcessShutdownParameters");
    if (host) return host(level, flags);
    if (level < 0x100 || level > 0x3FF) return fail24(ERROR_INVALID_PARAMETER);
    g_shlevel24 = level; g_shflags24 = flags;
    return TRUE;
}

REXAPI BOOL WINAPI rex_GetProcessShutdownParameters(LPDWORD level, LPDWORD flags)
{
    typedef BOOL (WINAPI *P)(LPDWORD, LPDWORD);
    P host = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetProcessShutdownParameters");
    if (host) return host(level, flags);
    if (!level || !flags) return fail24(ERROR_INVALID_PARAMETER);
    *level = g_shlevel24; *flags = g_shflags24;
    return TRUE;
}

/* ======================================================================== */
/*  The access-control helpers (ACLAPI) of Windows NT 4.0                    */
/* ======================================================================== */
/* EXPLICIT_ACCESS with its TRUSTEE (the A and W forms differ only in the name's characters) */
typedef struct { DWORD perms, mode, inherit; PVOID multi; int multiop, form, type; PVOID name; } RX_EA;
typedef struct { RX_ACEH h; DWORD mask; } RX_ACE;                /* then the SID */
#define ACE_SID(a)  ((RX_SID *)((BYTE *)(a) + 8))
#define SIDLEN(s)   (8 + 4 * (DWORD)((RX_SID *)(s))->Count)
static int is9x24(void) { return (GetVersion() & 0x80000000UL) != 0; }
static int sid_eq(const RX_SID *a, const RX_SID *b)
{ return a->Count == b->Count && !memcmp(a, b, SIDLEN(a)); }
/* the SID a trustee stands for: given, or looked up by account name (NT) - HeapFree *tofree when set */
static RX_SID *trustee_sid(const RX_EA *e, int wide, void **tofree, DWORD *err)
{
    typedef BOOL (WINAPI *LAW)(LPCWSTR, LPCWSTR, PSID, LPDWORD, LPWSTR, LPDWORD, PSID_NAME_USE);
    typedef BOOL (WINAPI *LAA)(LPCSTR, LPCSTR, PSID, LPDWORD, LPSTR, LPDWORD, PSID_NAME_USE);
    HMODULE adv; BYTE *sid; DWORD cb = 128, cd = 256; SID_NAME_USE use; BOOL ok = FALSE;
    *tofree = NULL;
    if (e->form == 0) {                                   /* TRUSTEE_IS_SID */
        if (!rex_IsValidSid((PSID)e->name)) { *err = ERROR_INVALID_SID; return NULL; }
        return (RX_SID *)e->name;
    }
    if (e->form != 1 || !e->name || is9x24()) { *err = e->form == 1 ? ERROR_NONE_MAPPED : ERROR_INVALID_PARAMETER; return NULL; }
    adv = GetModuleHandleA("ADVAPI32.DLL");
    sid = (BYTE *)HeapAlloc(GetProcessHeap(), 0, cb);
    if (!sid) { *err = ERROR_NOT_ENOUGH_MEMORY; return NULL; }
    if (wide ? !lstrcmpiW((LPCWSTR)e->name, L"CURRENT_USER") : !lstrcmpiA((LPCSTR)e->name, "CURRENT_USER")) {     /* no account: the user this thread works for */
        HANDLE h; BYTE b[256]; DWORD n = 0;
        if (!OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &h) && !OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &h)) *err = GetLastError();
        else {
            ok = GetTokenInformation(h, TokenUser, b, sizeof b, &n) && SIDLEN(*(PSID *)b) <= cb;
            if (ok) memcpy(sid, *(PSID *)b, SIDLEN(*(PSID *)b)); else *err = GetLastError();
            CloseHandle(h);
        }
        if (!ok) { HeapFree(GetProcessHeap(), 0, sid); return NULL; }
        *tofree = sid;
        return (RX_SID *)sid;
    }
    if (wide) { WCHAR dom[256]; LAW f = adv ? (LAW)GetProcAddress(adv, "LookupAccountNameW") : NULL;
                ok = f && f(NULL, (LPCWSTR)e->name, sid, &cb, dom, &cd, &use); }
    else      { char dom[256]; LAA f = adv ? (LAA)GetProcAddress(adv, "LookupAccountNameA") : NULL;
                ok = f && f(NULL, (LPCSTR)e->name, sid, &cb, dom, &cd, &use); }
    if (!ok) { HeapFree(GetProcessHeap(), 0, sid); *err = ERROR_NONE_MAPPED; return NULL; }
    *tofree = sid;
    return (RX_SID *)sid;
}
/* SetEntriesInAcl: the old ACL's entries with the changes applied.  New
 * denying entries come first; new allowing ones stand in front of the old
 * allowing ones; SET_ACCESS and REVOKE_ACCESS take the trustee's old allowing
 * and denying entries out.  The result is LocalAlloc'ed (NULL for "nothing
 * in, nothing asked"). */
static DWORD set_entries(ULONG n, const RX_EA *ea, const RX_ACL *old, PACL *out, int wide)
{
    const BYTE *oa = NULL; WORD oc = 0, i; ULONG k; DWORD size = sizeof(RX_ACL), err = 0, pass;
    BYTE *keep = NULL; RX_SID **sids = NULL; void **frees = NULL; RX_ACL *acl = NULL; BYTE *w;
    if (!out) return ERROR_INVALID_PARAMETER;
    *out = NULL;
    if (old) {
        if (IsBadReadPtr(old, sizeof *old) || old->AclRevision < 2 || old->AclRevision > 4) return ERROR_INVALID_ACL;
        oa = (const BYTE *)(old + 1); oc = old->AceCount;
    }
    if (!n && !old) return ERROR_SUCCESS;
    if (n && !ea) return ERROR_INVALID_PARAMETER;
    keep = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (DWORD)oc + 1);
    sids = (RX_SID **)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (n + 1) * sizeof *sids);
    frees = (void **)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (n + 1) * sizeof *frees);
    if (!keep || !sids || !frees) { err = ERROR_NOT_ENOUGH_MEMORY; goto done; }
    for (i = 0; i < oc; i++) keep[i] = 1;
    for (k = 0; k < n; k++) {
        const BYTE *a = oa;
        if (ea[k].mode == 0) continue;                    /* NOT_USED_ACCESS */
        if (ea[k].mode > 6) { err = ERROR_INVALID_PARAMETER; goto done; }
        sids[k] = trustee_sid(&ea[k], wide, &frees[k], &err);
        if (!sids[k]) goto done;
        for (i = 0; i < oc; i++) {                        /* what this entry removes from the old list */
            const RX_ACE *x = (const RX_ACE *)a; int t = x->h.AceType;
            if (keep[i] && t <= 2 && sid_eq(ACE_SID(x), sids[k])) {
                if ((ea[k].mode == 2 || ea[k].mode == 4) && t <= 1) keep[i] = 0;             /* SET, REVOKE: allowed and denied */
                if (ea[k].mode == 4 && t == 2) keep[i] = 0;                                  /* REVOKE: audit too */
            }
            a += x->h.AceSize;
        }
        if (ea[k].mode != 4) size += 8 + SIDLEN(sids[k]);
    }
    { const BYTE *a = oa; for (i = 0; i < oc; i++) { if (keep[i]) size += ((const RX_ACEH *)a)->AceSize; a += ((const RX_ACEH *)a)->AceSize; } }
    if (size > 0xFFFF) { err = ERROR_INSUFFICIENT_BUFFER; goto done; }
    acl = (RX_ACL *)LocalAlloc(LPTR, size);
    if (!acl) { err = ERROR_NOT_ENOUGH_MEMORY; goto done; }
    acl->AclRevision = 2; acl->AclSize = (WORD)size;
    w = (BYTE *)(acl + 1);
    /* pass 0: new denying; 1: old entries before the first allowing one; 2: new allowing and audit; 3: the rest of the old */
    for (pass = 0; pass < 4; pass++) {
        if (pass == 0 || pass == 2) {
            for (k = 0; k < n; k++) {
                RX_ACE *x = (RX_ACE *)w; int m = (int)ea[k].mode; DWORD sl;
                if (!sids[k] || m == 4 || (pass == 0) != (m == 3)) continue;
                sl = SIDLEN(sids[k]);
                x->h.AceType = (BYTE)(m == 3 ? 1 : (m >= 5 ? 2 : 0));
                x->h.AceFlags = (BYTE)((ea[k].inherit & 0x1F) | (m == 5 ? 0x40 : m == 6 ? 0x80 : 0));
                x->h.AceSize = (WORD)(8 + sl); x->mask = ea[k].perms;
                memcpy(ACE_SID(x), sids[k], sl);
                w += x->h.AceSize; acl->AceCount++;
            }
        } else {
            const BYTE *a = oa; int seen_allow = 0;
            for (i = 0; i < oc; i++) {
                const RX_ACEH *h = (const RX_ACEH *)a;
                if (h->AceType == 0) seen_allow = 1;
                if (keep[i] && (pass == 1) == !seen_allow) { memcpy(w, a, h->AceSize); w += h->AceSize; acl->AceCount++; }
                a += h->AceSize;
            }
        }
    }
    *out = (PACL)acl; acl = NULL;
done:
    if (frees) { for (k = 0; k < n; k++) if (frees[k]) HeapFree(GetProcessHeap(), 0, frees[k]); HeapFree(GetProcessHeap(), 0, frees); }
    if (sids) HeapFree(GetProcessHeap(), 0, sids);
    if (keep) HeapFree(GetProcessHeap(), 0, keep);
    if (acl) LocalFree(acl);
    return err;
}
REXAPI DWORD WINAPI rex_SetEntriesInAclW(ULONG n, PVOID e, PACL old, PACL *out) { return set_entries(n, (const RX_EA *)e, (const RX_ACL *)old, out, 1); }
REXAPI DWORD WINAPI rex_SetEntriesInAclA(ULONG n, PVOID e, PACL old, PACL *out) { return set_entries(n, (const RX_EA *)e, (const RX_ACL *)old, out, 0); }
/* GetExplicitEntriesFromAcl: one entry per allowing, denying or audit ACE, the trustee as a SID (in the same LocalAlloc'ed block) */
static DWORD get_entries(const RX_ACL *acl, PULONG count, PVOID *list)
{
    const BYTE *a; WORD i; DWORD n = 0, extra = 0; RX_EA *ea; BYTE *sp;
    if (!count || !list) return ERROR_INVALID_PARAMETER;
    *count = 0; *list = NULL;
    if (!acl) return ERROR_SUCCESS;
    if (IsBadReadPtr(acl, sizeof *acl)) return ERROR_INVALID_ACL;
    for (a = (const BYTE *)(acl + 1), i = 0; i < acl->AceCount; i++) {
        const RX_ACE *x = (const RX_ACE *)a;
        if (x->h.AceType <= 2) { n++; extra += SIDLEN(ACE_SID(x)); }
        a += x->h.AceSize;
    }
    if (!n) return ERROR_SUCCESS;
    ea = (RX_EA *)LocalAlloc(LPTR, n * sizeof *ea + extra);
    if (!ea) return ERROR_NOT_ENOUGH_MEMORY;
    sp = (BYTE *)(ea + n); n = 0;
    for (a = (const BYTE *)(acl + 1), i = 0; i < acl->AceCount; i++) {
        const RX_ACE *x = (const RX_ACE *)a;
        if (x->h.AceType <= 2) {
            DWORD sl = SIDLEN(ACE_SID(x));
            ea[n].perms = x->mask;
            ea[n].mode = x->h.AceType == 0 ? 1 : x->h.AceType == 1 ? 3 : ((x->h.AceFlags & 0x80) ? 6 : 5);    /* GRANT, DENY, SET_AUDIT_* */
            ea[n].inherit = x->h.AceFlags & 0x1F;
            ea[n].form = 0; ea[n].type = 0; ea[n].name = sp;                                                   /* TRUSTEE_IS_SID, type unknown */
            memcpy(sp, ACE_SID(x), sl); sp += sl; n++;
        }
        a += x->h.AceSize;
    }
    *count = n; *list = ea;
    return ERROR_SUCCESS;
}
REXAPI DWORD WINAPI rex_GetExplicitEntriesFromAclW(PACL acl, PULONG count, PVOID *list) { return get_entries((const RX_ACL *)acl, count, list); }
REXAPI DWORD WINAPI rex_GetExplicitEntriesFromAclA(PACL acl, PULONG count, PVOID *list) { return get_entries((const RX_ACL *)acl, count, list); }

/* ---- Get / Set (Named) SecurityInfo ---------------------------------------- */
#define SE_FILE     1
#define SE_SERVICE  2
#define SE_REGKEY   4
#define SE_KERNEL   6
#define SE_WINDOW   7
static FARPROC adv24(const char *n) { HMODULE m = GetModuleHandleA("ADVAPI32.DLL"); return m ? GetProcAddress(m, n) : NULL; }
static FARPROC usr24(const char *n) { HMODULE m = GetModuleHandleA("USER32.DLL"); return m ? GetProcAddress(m, n) : NULL; }
/* "MACHINE\Software\x", "CURRENT_USER\x", "USERS\x", "CLASSES_ROOT\x" -> an open key */
static LONG open_named_key(const WCHAR *name, REGSAM sam, HKEY *out)
{
    static const struct { const char *pfx; HKEY root; } roots[] = {
        { "MACHINE", HKEY_LOCAL_MACHINE }, { "CURRENT_USER", HKEY_CURRENT_USER }, { "USERS", HKEY_USERS }, { "CLASSES_ROOT", HKEY_CLASSES_ROOT } };
    int i, k;
    for (i = 0; i < 4; i++) {
        for (k = 0; roots[i].pfx[k]; k++) { WCHAR c = name[k]; if (c >= 'a' && c <= 'z') c -= 32; if (c != (WCHAR)roots[i].pfx[k]) break; }
        if (!roots[i].pfx[k] && (name[k] == '\\' || !name[k]))
            return RegOpenKeyExW(roots[i].root, name[k] ? name + k + 1 : NULL, 0, sam, out);
    }
    return ERROR_INVALID_PARAMETER;
}
/* A service ("name", "\\\\machine\\name") or a kernel object with a name (event,
 * mutex, semaphore, file mapping): opened for the access its security needs
 * (measured: Windows Installer packages with a "SecureObjects" action set the
 * rights of the service they install - Office 2007's "ose" - by its name) */
typedef struct { HANDLE h, scm; int svc; } NOBJ24;
static DWORD open_nobj(const WCHAR *name, int type, DWORD acc, NOBJ24 *o)
{
    typedef HANDLE (WINAPI *OSM)(LPCWSTR, LPCWSTR, DWORD); typedef HANDLE (WINAPI *OSV)(HANDLE, LPCWSTR, DWORD);
    o->h = o->scm = NULL; o->svc = type == SE_SERVICE;
    if (o->svc) {
        OSM om = (OSM)adv24("OpenSCManagerW"); OSV os = (OSV)adv24("OpenServiceW"); WCHAR m[80]; const WCHAR *n = name; int i = 0;
        if (!om || !os) return ERROR_CALL_NOT_IMPLEMENTED;
        if (n[0] == '\\' && n[1] == '\\') {
            m[0] = m[1] = '\\';
            for (i = 2; n[i] && n[i] != '\\' && i < 79; i++) m[i] = n[i];
            m[i] = 0; if (n[i] != '\\') return ERROR_INVALID_NAME;
            n += i + 1;
        }
        o->scm = om(i ? m : NULL, NULL, SC_MANAGER_CONNECT);
        if (!o->scm) return GetLastError();
        o->h = os(o->scm, n, acc);
    } else {
        o->h = OpenEventW(acc, FALSE, name);
        if (!o->h && GetLastError() == ERROR_INVALID_HANDLE) o->h = OpenMutexW(acc, FALSE, name);
        if (!o->h && GetLastError() == ERROR_INVALID_HANDLE) o->h = OpenSemaphoreW(acc, FALSE, name);
        if (!o->h && GetLastError() == ERROR_INVALID_HANDLE) o->h = OpenFileMappingW(acc, FALSE, name);
    }
    return o->h ? ERROR_SUCCESS : GetLastError();
}
static void close_nobj(NOBJ24 *o)
{
    DWORD e = GetLastError(); BOOL (WINAPI *cs)(HANDLE) = (BOOL (WINAPI *)(HANDLE))adv24("CloseServiceHandle");
    if (o->svc) { if (cs) { if (o->h) cs(o->h); if (o->scm) cs(o->scm); } }
    else if (o->h) CloseHandle(o->h);
    SetLastError(e);
}
#define NOBJ_TYPE(t) ((t) == SE_SERVICE || (t) == SE_KERNEL)
/* the descriptor of an object, LocalAlloc'ed (self-relative) */
static DWORD sd_get(HANDLE h, const WCHAR *name, int type, DWORD si, PVOID *sdout)
{
    typedef BOOL (WINAPI *GFS)(LPCWSTR, SECURITY_INFORMATION, PSECURITY_DESCRIPTOR, DWORD, LPDWORD);
    typedef BOOL (WINAPI *GKS)(HANDLE, SECURITY_INFORMATION, PSECURITY_DESCRIPTOR, DWORD, LPDWORD);
    typedef BOOL (WINAPI *GUS)(HANDLE, PSECURITY_INFORMATION, PSECURITY_DESCRIPTOR, DWORD, LPDWORD);
    typedef LONG (WINAPI *RGS)(HKEY, SECURITY_INFORMATION, PSECURITY_DESCRIPTOR, LPDWORD);
    DWORD need = 256, tries; BYTE *sd; WCHAR pb[MAX_PATH * 2]; HKEY key = NULL; DWORD err = ERROR_SUCCESS; REGSAM sam = READ_CONTROL | ((si & 8) ? ACCESS_SYSTEM_SECURITY : 0);
    if (type == SE_FILE && name) name = rexsh_devpath(name, pb, MAX_PATH * 2);      /* "\\?\C:\x", long names on NT 3.1 */
    si &= 0xF;
    if (type == SE_REGKEY && name) { err = (DWORD)open_named_key(name, sam, &key); if (err) return err; h = (HANDLE)key; }
    if (NOBJ_TYPE(type) && name) {
        NOBJ24 o;
        err = open_nobj(name, type, (DWORD)sam, &o);
        if (!err) err = sd_get(o.h, NULL, type, si, sdout);
        close_nobj(&o);
        return err;
    }
    for (tries = 0; tries < 3; tries++) {
        BOOL ok = FALSE;
        sd = (BYTE *)LocalAlloc(LPTR, need);
        if (!sd) { err = ERROR_NOT_ENOUGH_MEMORY; break; }
        err = ERROR_SUCCESS;
        if (type == SE_FILE && name)        { GFS f = (GFS)adv24("GetFileSecurityW"); ok = f && f(name, si, sd, need, &need); }
        else if (type == SE_REGKEY)         { RGS f = (RGS)adv24("RegGetKeySecurity"); LONG r = f ? f((HKEY)h, si, sd, &need) : ERROR_CALL_NOT_IMPLEMENTED; ok = r == 0; if (!ok) SetLastError((DWORD)r); }
        else if (type == SE_WINDOW && !name){ GUS f = (GUS)usr24("GetUserObjectSecurity"); ok = f && f(h, &si, sd, need, &need); }
        else if ((type == SE_KERNEL || type == SE_FILE) && !name) { GKS f = (GKS)adv24("GetKernelObjectSecurity"); ok = f && f(h, si, sd, need, &need); }
        else if (type == SE_SERVICE && !name){ GKS f = (GKS)adv24("QueryServiceObjectSecurity"); ok = f && f(h, si, sd, need, &need); }
        else { SetLastError(ERROR_NOT_SUPPORTED); }
        if (ok) { *sdout = sd; sd = NULL; break; }
        err = GetLastError(); if (!err) err = ERROR_ACCESS_DENIED;
        LocalFree(sd); sd = NULL;
        if (err != ERROR_INSUFFICIENT_BUFFER && err != ERROR_MORE_DATA) break;
    }
    if (key) RegCloseKey(key);
    return *sdout ? ERROR_SUCCESS : err;
}
static DWORD sec_get(HANDLE h, const WCHAR *name, int type, DWORD si, PSID *o, PSID *g, PACL *d, PACL *s, PVOID *psd)
{
    PVOID sd = NULL; DWORD err; BOOL def, present;
    if (o) *o = NULL; if (g) *g = NULL; if (d) *d = NULL; if (s) *s = NULL; if (psd) *psd = NULL;
    if (!psd && (o || g || d || s)) return ERROR_INVALID_PARAMETER;           /* the pointers point into the descriptor */
    if (is9x24()) {
        /* no security on Windows 9x: owner and group Everyone (S-1-1-0), no DACL */
        static const BYTE world[12] = { 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 };
        BYTE *b = (BYTE *)LocalAlloc(LPTR, sizeof(RX_SD) + 24); RX_SD *r = (RX_SD *)b;
        if (!b) return ERROR_NOT_ENOUGH_MEMORY;
        r->Revision = 1; r->Control = SE_SELFREL | 0x0004;                     /* self-relative, DACL present (and NULL) */
        r->Owner = sizeof(RX_SD); r->Group = sizeof(RX_SD) + 12;
        memcpy(b + r->Owner, world, 12); memcpy(b + r->Group, world, 12);
        if (o) *o = (PSID)(b + r->Owner); if (g) *g = (PSID)(b + r->Group);
        if (psd) *psd = b; else LocalFree(b);
        return ERROR_SUCCESS;
    }
    err = sd_get(h, name, type, si, &sd);
    if (err) return err;
    if (o && (si & 1)) GetSecurityDescriptorOwner(sd, o, &def);
    if (g && (si & 2)) GetSecurityDescriptorGroup(sd, g, &def);
    if (d && (si & 4)) GetSecurityDescriptorDacl(sd, &present, d, &def);
    if (s && (si & 8)) GetSecurityDescriptorSacl(sd, &present, s, &def);
    if (psd) *psd = sd; else LocalFree(sd);
    return ERROR_SUCCESS;
}
/* "Give this object what its parent hands down": SetNamedSecurityInfo with
 * UNPROTECTED_DACL_SECURITY_INFORMATION (Windows 2000).  Before that nothing is handed down
 * after an object is made, and an empty list means that nobody has access.  The list of the
 * caller is put before the one the system itself works out for a new object in that parent
 * (CreatePrivateObjectSecurity, there since NT 3.1).  A caller's list of zeros is taken as an
 * empty one, as the later systems do: Burn (WiX) gives such a list for its per-user cache
 * (measured with Python 3.15.3's set-up on NT 3.51: ERROR_INVALID_ACL).
 * -> a LocalAlloc'ed list; *null: the parent has none (no security there). */
#define SI_UNPROTECTED 0x20000000UL
static DWORD inherited24(const WCHAR *name, int type, const RX_ACL *mine, RX_ACL **out, int *null)
{
    typedef BOOL (WINAPI *CPO)(PSECURITY_DESCRIPTOR, PSECURITY_DESCRIPTOR, PSECURITY_DESCRIPTOR *, BOOL, HANDLE, PGENERIC_MAPPING);
    typedef BOOL (WINAPI *DPO)(PSECURITY_DESCRIPTOR *); typedef BOOL (WINAPI *OPT)(HANDLE, DWORD, PHANDLE);
    CPO cp = (CPO)adv24("CreatePrivateObjectSecurity"); DPO dp = (DPO)adv24("DestroyPrivateObjectSecurity"); OPT ot = (OPT)adv24("OpenProcessToken");
    static const GENERIC_MAPPING gfile = { 0x120089, 0x120116, 0x1200A0, 0x1F01FF }, gkey = { 0x20019, 0x20006, 0x20019, 0xF003F };
    WCHAR up[MAX_PATH * 2]; int i, cut = -1; PVOID psd = NULL; PSECURITY_DESCRIPTOR nsd = NULL; PACL pd = NULL, nd = NULL; BOOL pr = FALSE, df, dir = TRUE;
    HANDLE tok = NULL; DWORD err, a = 0, b = 0; BYTE *e; GENERIC_MAPPING gm;
    *out = NULL; *null = 0;
    if (!cp || !dp || !ot) return ERROR_CALL_NOT_IMPLEMENTED;
    for (i = 0; name[i] && i < MAX_PATH * 2 - 1; i++) { up[i] = name[i]; if ((name[i] == '\\' || name[i] == '/') && name[i + 1]) cut = i; }
    if (name[i] || cut < 0) return ERROR_INVALID_NAME;
    up[type == SE_FILE && cut == 2 && up[1] == ':' ? 3 : cut] = 0;
    if (type == SE_FILE) { DWORD at = GetFileAttributesW(name); if (at == 0xFFFFFFFFUL) return GetLastError(); dir = (at & FILE_ATTRIBUTE_DIRECTORY) != 0; }
    err = sd_get(NULL, up, type, 7, &psd);
    if (err) return err;
    if (!GetSecurityDescriptorDacl(psd, &pr, &pd, &df)) err = GetLastError();
    else if (!pr || !pd) *null = 1;
    else if (!ot(GetCurrentProcess(), TOKEN_QUERY, &tok)) err = GetLastError();
    else {
        gm = type == SE_REGKEY ? gkey : gfile;
        if (!cp(psd, NULL, &nsd, dir, tok, &gm)) { err = GetLastError(); nsd = NULL; }
        else if (!GetSecurityDescriptorDacl(nsd, &pr, &nd, &df)) err = GetLastError();
        else if (!pr || !nd) *null = 1;
        else {
            RX_ACL *n;
            if (mine && mine->AceCount) { e = (BYTE *)end24((RX_ACL *)mine); if (e) a = (DWORD)(e - (const BYTE *)(mine + 1)); else err = ERROR_INVALID_ACL; }
            e = (BYTE *)end24((RX_ACL *)nd); if (e) b = (DWORD)(e - (BYTE *)((RX_ACL *)nd + 1)); else err = ERROR_INVALID_ACL;
            if (!err && sizeof(RX_ACL) + a + b > 0xFFFC) err = ERROR_ALLOTTED_SPACE_EXCEEDED;
            n = err ? NULL : (RX_ACL *)LocalAlloc(LPTR, sizeof(RX_ACL) + a + b);
            if (!err && !n) err = ERROR_NOT_ENOUGH_MEMORY;
            if (n) {
                n->AclRevision = 2; n->AclSize = (WORD)(sizeof(RX_ACL) + a + b);
                n->AceCount = (WORD)((a ? mine->AceCount : 0) + ((RX_ACL *)nd)->AceCount);
                if (a) memcpy(n + 1, mine + 1, a);
                memcpy((BYTE *)(n + 1) + a, (RX_ACL *)nd + 1, b);
                *out = n;
            }
        }
    }
    if (nsd) dp(&nsd);
    if (tok) CloseHandle(tok);
    LocalFree(psd);
    return err;
}
static DWORD sec_set(HANDLE h, const WCHAR *name, int type, DWORD si, PSID o, PSID g, PACL d, PACL s)
{
    typedef BOOL (WINAPI *SFS)(LPCWSTR, SECURITY_INFORMATION, PSECURITY_DESCRIPTOR);
    typedef BOOL (WINAPI *SKS)(HANDLE, SECURITY_INFORMATION, PSECURITY_DESCRIPTOR);
    typedef BOOL (WINAPI *SUS)(HANDLE, PSECURITY_INFORMATION, PSECURITY_DESCRIPTOR);
    typedef LONG (WINAPI *RSS)(HKEY, SECURITY_INFORMATION, PSECURITY_DESCRIPTOR);
    SECURITY_DESCRIPTOR sd; HKEY key = NULL; BOOL ok = FALSE; DWORD err = ERROR_SUCCESS; WCHAR pb[MAX_PATH * 2];
    if (is9x24()) return ERROR_SUCCESS;                   /* nothing is protected there, before or after */
    if (type == SE_FILE && name) name = rexsh_devpath(name, pb, MAX_PATH * 2);
    if ((si & 4) && (si & SI_UNPROTECTED) && name && (type == SE_FILE || type == SE_REGKEY)) {
        RX_ACL *full; int null; const RX_ACL *m = (const RX_ACL *)d;
        if (m && !m->AclRevision && !m->AclSize && !m->AceCount) m = NULL;
        if (m || d) {                                     /* (no list at all: everybody, nothing to hand down) */
            err = inherited24(name, type, m, &full, &null);
            if (err) return err;
            err = sec_set(h, name, type, si & 0xF, o, g, null ? NULL : (PACL)full, s);
            if (full) LocalFree(full);
            return err;
        }
    }
    si &= 0xF;                                            /* (the protected / unprotected bits came with Windows 2000) */
    if (!InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION)) return GetLastError();
    if ((si & 1) && !SetSecurityDescriptorOwner(&sd, o, FALSE)) return GetLastError();
    if ((si & 2) && !SetSecurityDescriptorGroup(&sd, g, FALSE)) return GetLastError();
    if ((si & 4) && !SetSecurityDescriptorDacl(&sd, TRUE, d, FALSE)) return GetLastError();
    if ((si & 8) && !SetSecurityDescriptorSacl(&sd, TRUE, s, FALSE)) return GetLastError();
    if (type == SE_REGKEY && name) {
        REGSAM sam = ((si & 4) ? WRITE_DAC : 0) | ((si & 3) ? WRITE_OWNER : 0) | ((si & 8) ? ACCESS_SYSTEM_SECURITY : 0);
        err = (DWORD)open_named_key(name, sam, &key);
        if (err) return err;
        h = (HANDLE)key;
    }
    if (NOBJ_TYPE(type) && name) {
        NOBJ24 ob;
        err = open_nobj(name, type, ((si & 4) ? WRITE_DAC : 0) | ((si & 3) ? WRITE_OWNER : 0) | ((si & 8) ? ACCESS_SYSTEM_SECURITY : 0), &ob);
        if (!err) err = sec_set(ob.h, NULL, type, si, o, g, d, s);
        close_nobj(&ob);
        return err;
    }
    SetLastError(0);
    if (type == SE_FILE && name)         { SFS f = (SFS)adv24("SetFileSecurityW"); ok = f && f(name, si, &sd); }
    else if (type == SE_REGKEY)          {
        RSS f = (RSS)adv24("RegSetKeySecurity"); LONG r = f ? f((HKEY)h, si, &sd) : ERROR_CALL_NOT_IMPLEMENTED; HKEY k2 = NULL;
        /* A handle without the right to change rights: SetSecurityInfo opens the key anew.  Chrome's updater makes its key with
         * KEY_WRITE and changes its list through that handle on every Windows of today; RegSetKeySecurity says "access denied"
         * (NT 3.51: its service ended, "Startup error: 0x124fb"). */
        if (r == ERROR_ACCESS_DENIED && !name) {
            r = RegOpenKeyExW((HKEY)h, L"", 0, ((si & 4) ? WRITE_DAC : 0) | ((si & 3) ? WRITE_OWNER : 0) | ((si & 8) ? ACCESS_SYSTEM_SECURITY : 0), &k2);
            if (r == ERROR_SUCCESS) { if (k2 == (HKEY)h) r = ERROR_ACCESS_DENIED; else { r = f(k2, si, &sd); RegCloseKey(k2); } }
            else r = ERROR_ACCESS_DENIED;
            rexsh_trace("SetSecurityInfo: the key opened anew", NULL, (DWORD)r, si);
        }
        ok = r == 0; if (!ok) SetLastError((DWORD)r);
    }
    else if (type == SE_WINDOW && !name) { SUS f = (SUS)usr24("SetUserObjectSecurity"); ok = f && f(h, &si, &sd); }
    else if ((type == SE_KERNEL || type == SE_FILE) && !name) { SKS f = (SKS)adv24("SetKernelObjectSecurity"); ok = f && f(h, si, &sd); }
    else if (type == SE_SERVICE && !name){ SKS f = (SKS)adv24("SetServiceObjectSecurity"); ok = f && f(h, si, &sd); }
    else SetLastError(ERROR_NOT_SUPPORTED);
    if (!ok) { err = GetLastError(); if (!err) err = ERROR_ACCESS_DENIED; }
    if (key) RegCloseKey(key);
    return err;
}
static WCHAR *name_w24(LPCSTR a, WCHAR *buf, int cap)
{ if (!a) return NULL; MultiByteToWideChar(CP_ACP, 0, a, -1, buf, cap); buf[cap - 1] = 0; return buf; }
REXAPI DWORD WINAPI rex_GetSecurityInfo(HANDLE h, int t, DWORD si, PSID *o, PSID *g, PACL *d, PACL *s, PVOID *sd)
{ return sec_get(h, NULL, t, si, o, g, d, s, sd); }
int rexsh_label463(HANDLE h, LPWSTR name, int type, DWORD si, PSID o, PSID g, PACL d, PACL s, DWORD *err);      /* shimapi463.c */
REXAPI DWORD WINAPI rex_SetSecurityInfo(HANDLE h, int t, DWORD si, PSID o, PSID g, PACL d, PACL s)
{
    typedef DWORD (WINAPI *SSI)(HANDLE, int, DWORD, PSID, PSID, PACL, PACL); SSI f; DWORD e, v = GetVersion();
    if (rexsh_label463(h, NULL, t, si, o, g, d, s, &e)) return e;
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) >= 5 && (f = (SSI)adv24("SetSecurityInfo")) != NULL) return f(h, t, si, o, g, d, s);
    return sec_set(h, NULL, t, si, o, g, d, s);
}
REXAPI DWORD WINAPI rex_GetNamedSecurityInfoW(LPCWSTR n, int t, DWORD si, PSID *o, PSID *g, PACL *d, PACL *s, PVOID *sd)
{ if (!n) return ERROR_INVALID_PARAMETER; return sec_get(NULL, n, t, si, o, g, d, s, sd); }
REXAPI DWORD WINAPI rex_SetNamedSecurityInfoW(LPWSTR n, int t, DWORD si, PSID o, PSID g, PACL d, PACL s)
{
    /* Windows NT 4.0 has its own, which knows more kinds of objects but not UNPROTECTED_* */
    typedef DWORD (WINAPI *SNS)(LPWSTR, int, DWORD, PSID, PSID, PACL, PACL);
    SNS f = (si & SI_UNPROTECTED) ? NULL : (SNS)adv24("SetNamedSecurityInfoW");
    { DWORD e; if (n && rexsh_label463(NULL, n, t, si, o, g, d, s, &e)) return e; }
    if (!n) return ERROR_INVALID_PARAMETER;
    if (!f && LOBYTE(LOWORD(GetVersion())) >= 5 && !(GetVersion() & 0x80000000UL)) f = (SNS)adv24("SetNamedSecurityInfoW");      /* (Windows 2000 knows the bit) */
    return f ? f(n, t, si, o, g, d, s) : sec_set(NULL, n, t, si, o, g, d, s);
}
REXAPI DWORD WINAPI rex_GetNamedSecurityInfoA(LPCSTR n, int t, DWORD si, PSID *o, PSID *g, PACL *d, PACL *s, PVOID *sd)
{ WCHAR w[MAX_PATH * 2]; if (!n) return ERROR_INVALID_PARAMETER; return sec_get(NULL, name_w24(n, w, MAX_PATH * 2), t, si, o, g, d, s, sd); }
REXAPI DWORD WINAPI rex_SetNamedSecurityInfoA(LPSTR n, int t, DWORD si, PSID o, PSID g, PACL d, PACL s)
{ WCHAR w[MAX_PATH * 2]; if (!n) return ERROR_INVALID_PARAMETER; return rex_SetNamedSecurityInfoW(name_w24(n, w, MAX_PATH * 2), t, si, o, g, d, s); }
