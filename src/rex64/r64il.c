/*
 * RetroExtender - REX64.EXE: levels of integrity (Windows Vista) for x64
 * programs on 32-bit Windows before it.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * A process, a token and every object have a level; whoever has a lower one
 * may not write to a higher one, whatever the lists of rights say.
 *
 *   token    kept by its number (TokenId), which every handle of it shows.
 *            A process gets the level of the token it is started with, else
 *            that of the program that starts it (r64_share, r64shr.c).
 *   object   its label is an entry of its own list of rights that gives
 *            nothing: allowed, no rights, to the SID S-1-16-level.  The
 *            system keeps it with the object and shows it to everybody, and
 *            on NTFS it lasts.  No label: medium, as on Windows.
 *   check    where x64 code enters Windows: opening for writing files, keys
 *            and named objects, processes and threads, messages to windows.
 *
 * So the check is this program's, not the kernel's: it holds x64 code, which
 * has no other way into the system.  What the kernel itself refuses is what
 * the restricted token says (r64sbx.c).
 */
#include "r64.h"
#define LE(e) lasterr(e)
HMODULE r64_shim(void);
#define ML 0x11                                                 /* SYSTEM_MANDATORY_LABEL_ACE_TYPE */
#define LABEL 0x10                                              /* LABEL_SECURITY_INFORMATION */
extern volatile u32 r64_il;
static void *adv(const char *n) { static HMODULE h; if (!h) h = LoadLibraryA("ADVAPI32.DLL"); return h ? own_proc(h, n) : 0; }
u32 il_self(void) { return r64_il; }
static ACL *dflt(void);

/* ---- tokens ---- */
static struct { u32 lo, hi, il, gone; } toks[256]; static u32 ntok;
typedef struct { u32 id[2], auth[2], exp[2], type, lev, a, b, c, d, mod[2]; } TSTAT;
static int tid(HANDLE t, u32 *id) { BOOL (WINAPI *f)(HANDLE, u32, void*, DWORD, DWORD*) = adv("GetTokenInformation"); TSTAT s; DWORD k; if (!f || !f(t, 10, &s, sizeof s, &k)) return 0; id[0] = s.id[0]; id[1] = s.id[1]; return 1; }
static int own(const u32 *id) { static u32 me[2]; if (!me[0] && !me[1]) { BOOL (WINAPI *op)(HANDLE, DWORD, HANDLE*) = adv("OpenProcessToken"); HANDLE t; if (!op || !op(GetCurrentProcess(), TOKEN_QUERY, &t)) return 0; tid(t, me); CloseHandle(t); } return id[0] == me[0] && id[1] == me[1]; }
/* a program that was started low: what it makes shall carry that */
static void standard(HANDLE t, u32 il);
void il_start(void) { BOOL (WINAPI *op)(HANDLE, DWORD, HANDLE*) = adv("OpenProcessToken"); HANDLE t; if (r64_il >= IL_MEDIUM) return; trace("level of integrity: %x", r64_il); if (op && op(GetCurrentProcess(), TOKEN_QUERY | TOKEN_ADJUST_DEFAULT, &t)) { standard(t, r64_il); CloseHandle(t); } }
u32 il_token(HANDLE t)
{
    u32 id[2], i, r = IL_MEDIUM; if (!tid(t, id)) return IL_MEDIUM; if (own(id)) return r64_il;
    EnterCriticalSection(&r64_cs); for (i = 0; i < ntok; i++) if (toks[i].lo == id[0] && toks[i].hi == id[1]) r = toks[i].il; LeaveCriticalSection(&r64_cs); return r;
}
static int remember(HANDLE t, u32 il) { u32 id[2], i; if (!tid(t, id)) return 0; if (own(id)) { r64_il = il; return 1; } EnterCriticalSection(&r64_cs); for (i = 0; i < ntok && !(toks[i].lo == id[0] && toks[i].hi == id[1]); i++) ; if (i == 256) { ntok = 255; for (i = 0; i < 255; i++) toks[i] = toks[i + 1]; i = 255; } toks[i].lo = id[0]; toks[i].hi = id[1]; toks[i].il = il; if (i == ntok) { toks[i].gone = 0; ntok++; } LeaveCriticalSection(&r64_cs); return 1; }
/* privileges taken away from a token (r64sbx.c) */
int tok_mine(HANDLE t) { u32 id[2]; return tid(t, id) && own(id); }
int tok_isgone(HANDLE t) { u32 id[2], i, r = 0; if (!tid(t, id)) return 0; EnterCriticalSection(&r64_cs); for (i = 0; i < ntok; i++) if (toks[i].lo == id[0] && toks[i].hi == id[1]) r = toks[i].gone; LeaveCriticalSection(&r64_cs); return r; }
void tok_gone(HANDLE t) { u32 id[2], i; if (!tid(t, id)) return; if (own(id)) { r64_mit[17] |= 8; return; } remember(t, il_token(t)); EnterCriticalSection(&r64_cs); for (i = 0; i < ntok; i++) if (toks[i].lo == id[0] && toks[i].hi == id[1]) toks[i].gone = 1; LeaveCriticalSection(&r64_cs); }
void il_made(HANDLE from, HANDLE t) { u32 l = il_token(from); if (l != IL_MEDIUM) remember(t, l); if (tok_isgone(from)) tok_gone(t); }       /* a token made of another one has its level */
static int rid(const u8 *s, u32 *il) { if (!s || s[0] != 1 || s[1] != 1 || s[2] || s[3] || s[4] || s[5] || s[6] || s[7] != 16) return 0; *il = *(u32*)(s + 8); return 1; }
static ACL *mark(ACL *l, u32 il);
/* what is made without a descriptor gets the token's standard list: from now on with the mark, by the kernel itself */
static void standard(HANDLE t, u32 il) { BOOL (WINAPI *gi)(HANDLE, u32, void*, DWORD, DWORD*) = adv("GetTokenInformation"), (WINAPI *si)(HANDLE, u32, void*, DWORD) = adv("SetTokenInformation"); u32 *b = xalloc(4096), l; DWORD n; if (b && gi && si && gi(t, 6, b, 4096, &n) && b[0] && (l = (u32)mark((ACL*)b[0], il)) != 0) { if (!si(t, 6, &l, 4)) trace("the token's standard list stays without its level (error %d)", GetLastError()); xfree((void*)l); } if (b) xfree(b); }
/* SetTokenInformation(TokenIntegrityLevel): down, never up */
int il_set(HANDLE t, const u8 *sid) { u32 l; if (!rid(sid, &l)) { SetLastError(ERROR_INVALID_SID); return 0; } if (l > il_token(t)) { SetLastError(ERROR_PRIVILEGE_NOT_HELD); return 0; } if (!remember(t, l)) return 0; if (l < IL_MEDIUM) standard(t, l); trace("a token gets the integrity level %x", l); return 1; }

/* ---- labels ---- */
static u8 *ace(ACL *l, u32 i) { u8 *p = (u8*)(l + 1); if (!l || i >= l->AceCount) return 0; while (i--) p += *(u16*)(p + 2); return p; }
static int marked(ACL *l, u32 *il) { u32 i; u8 *a; for (i = 0; l && i < l->AceCount; i++) if ((a = ace(l, i)) != 0 && a[0] == 0 && !*(u32*)(a + 4) && rid(a + 8, il)) return 1; return 0; }
static void *part(const u8 *sd, int i) { u32 v = ((u32*)(sd + 4))[i]; return !v ? 0 : *(u16*)(sd + 2) & 0x8000 ? (u8*)sd + v : (void*)v; }      /* (32-bit forms) 0 owner, 1 group, 2 SACL, 3 DACL */
static u32 sd_level(const u8 *sd) { u32 il; return sd && (*(u16*)(sd + 2) & 4) && marked(part(sd, 3), &il) ? il : IL_MEDIUM; }
/* a new list with the mark for this level in front (medium: with none) */
static ACL *mark(ACL *l, u32 il)
{
    static const u8 all[12] = { 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 }; u32 n = l ? l->AclSize : 8 + 20, i, x; ACL *r = xalloc(n + 20 + 8); u8 *p, *a; if (!r) return 0; xset(r, 0, n + 28); r->AclRevision = l ? l->AclRevision : 2; p = (u8*)(r + 1);
    if (il != IL_MEDIUM) { p[2] = 20; p[8] = p[9] = 1; p[15] = 16; *(u32*)(p + 16) = il; p += 20; r->AceCount++; }
    if (!l) { p[2] = 20; *(u32*)(p + 4) = GENERIC_ALL; xcpy(p + 8, all, 12); p += 20; r->AceCount++; }                 /* (no list: everybody everything, and so it stays) */
    else for (i = 0; i < l->AceCount; i++) { a = ace(l, i); if (a[0] == 0 && !*(u32*)(a + 4) && rid(a + 8, &x)) continue; xcpy(p, a, *(u16*)(a + 2)); p += *(u16*)(a + 2); r->AceCount++; }
    r->AclSize = (u16)(p - (u8*)r); return r;
}
/* A descriptor of the program may bring a label in its SACL, for which older systems want the right to audit.  It goes into the list of rights.  And what a
 * program below medium makes has its own level.  (d: 5 words that belong to the caller, an absolute descriptor) */
u32 il_descr(u32 sd, u32 *d)
{
    ACL *s, *l; u32 i, il = 0, have = 0, others = 0; u8 *a; int k; if (!sd) return sd; s = *(u16*)(sd + 2) & 0x10 ? part((u8*)sd, 2) : 0;
    for (i = 0; s && i < s->AceCount; i++) { a = ace(s, i); if (a[0] == ML && rid(a + 8, &il)) have = 1; else others++; }
    if (!have && r64_il < IL_MEDIUM && !marked(*(u16*)(sd + 2) & 4 ? part((u8*)sd, 3) : 0, &il)) { have = 1; il = r64_il; } if (!have) return sd; if (il > r64_il) il = r64_il;
    d[0] = *(u32*)sd & 0x7fffffff; for (k = 0; k < 4; k++) d[1 + k] = (u32)part((u8*)sd, k); if (!others) { d[0] &= ~0x100000u; d[3] = 0; }
    l = mark(d[0] & 0x40000 ? (ACL*)d[4] : dflt(), il); if (!l) return sd; d[4] = (u32)l; d[0] |= 0x40000; return (u32)d;       /* (the list is not given back: a few bytes for each object that is made with one) */
}
/* the standard list of this process, for objects made without a descriptor */
static ACL *dflt(void) { static ACL *a; BOOL (WINAPI *op)(HANDLE, DWORD, HANDLE*) = adv("OpenProcessToken"), (WINAPI *gi)(HANDLE, u32, void*, DWORD, DWORD*) = adv("GetTokenInformation"); HANDLE t; u32 *b; DWORD n; if (a) return a; if (!op || !gi || !op(GetCurrentProcess(), TOKEN_QUERY, &t)) return 0; b = xalloc(4096); if (b && gi(t, 6, b, 4096, &n)) a = (ACL*)b[0]; CloseHandle(t); return a; }

/* the label of ... */
static u32 of_handle(HANDLE h, int user) { static BOOL (WINAPI *k)(HANDLE, DWORD, void*, DWORD, DWORD*), (WINAPI *u)(HANDLE, DWORD*, void*, DWORD, DWORD*); u8 b[2048]; DWORD n, si = 4; if (!k) { u = own_proc(LoadLibraryA("USER32.DLL"), "GetUserObjectSecurity"); k = adv("GetKernelObjectSecurity"); } if (user ? !u || !u(h, &si, b, sizeof b, &n) : !k || !k(h, 4, b, sizeof b, &n)) return IL_MEDIUM; return sd_level(b); }
u32 il_file(const WCHAR *p) { static BOOL (WINAPI *f)(const WCHAR*, DWORD, void*, DWORD, DWORD*); u8 b[4096]; DWORD n; if (!f && !(f = adv("GetFileSecurityW"))) return IL_MEDIUM; return f(p, 4, b, sizeof b, &n) ? sd_level(b) : IL_MEDIUM; }
static u32 il_folder(const WCHAR *p) { WCHAR f[MAX_PATH], *q; u32 n; if (!GetFullPathNameW(p, MAX_PATH, f, &q)) return IL_MEDIUM; n = wlen(f); while (n && f[n - 1] != '\\') n--; if (n > 3) n--; f[n] = 0; return il_file(f); }

/* ---- the check ---- */
#define WR_FILE (GENERIC_WRITE | GENERIC_ALL | MAXIMUM_ALLOWED | DELETE | WRITE_DAC | WRITE_OWNER | 0x156)     /* write, append, attributes, delete below */
#define WR_KEY (GENERIC_WRITE | GENERIC_ALL | MAXIMUM_ALLOWED | DELETE | WRITE_DAC | WRITE_OWNER | 0x26)       /* set, new key, link */
static int no(const char *w, const WCHAR *n) { if (n) trace("integrity %x: writing to %s %S refused", r64_il, w, n); else trace("integrity %x: writing to %s refused", r64_il, w); SetLastError(ERROR_ACCESS_DENIED); return 1; }
int il_low(void) { return r64_il < IL_MEDIUM; }
/* a file or folder is to be opened, made or changed.  1: refused.  Devices and pipes have no path: by the handle, il_opened */
static int device(const WCHAR *p) { return p[0] == '\\' && p[1] == '\\' && (p[2] == '.' || (p[2] == '?' && !(p[4] && p[5] == ':'))); }
int il_path(const WCHAR *p, u32 access)
{
    u32 l; if (!il_low() || !p || !(access & WR_FILE) || device(p)) return 0; l = GetFileAttributesW(p) == 0xffffffff ? il_folder(p) : il_file(p); return l > r64_il ? no("the file", p) : 0;
}
int il_opened(HANDLE h, u32 access, u32 bits, const char *what) { if (!il_low() || !(access & bits) || !h || h == INVALID_HANDLE_VALUE || of_handle(h, 0) <= r64_il) return 0; return no(what, 0); }
int il_newfile(const WCHAR *p)                                  /* it has made this file: its level goes with it */
{
    static BOOL (WINAPI *g)(const WCHAR*, DWORD, void*, DWORD, DWORD*), (WINAPI *s)(const WCHAR*, DWORD, void*); u8 b[4096]; u32 d[5]; DWORD n; ACL *l; if (!il_low() || !p || device(p)) return 0; if (!g) { s = adv("SetFileSecurityW"); g = adv("GetFileSecurityW"); }
    if (!g || !s || !g(p, 4, b, sizeof b, &n) || sd_level(b) == r64_il || !(l = mark(part(b, 3), r64_il))) return 0; xset(d, 0, sizeof d); d[0] = 0x40001; d[4] = (u32)l; n = s(p, 4, d); xfree(l); return n;
}
int il_key(HKEY k, u32 access) { u8 b[4096]; DWORD n = sizeof b; LONG (WINAPI *f)(HKEY, DWORD, void*, DWORD*) = adv("RegGetKeySecurity"); if (!il_low() || !(access & WR_KEY)) return 0; if (f && !f(k, 4, b, &n) && sd_level(b) <= r64_il) return 0; return no("the registry", 0); }
u32 il_process(u32 pid) { u32 r = IL_MEDIUM; HANDLE h; if (pid == GetCurrentProcessId()) return r64_il; h = OpenProcess(PROCESS_VM_READ, 0, pid); if (h) { r = shr_il_of(h); CloseHandle(h); } return r; }
/* rights for a process or thread of a higher level: to ask and to wait */
u32 il_procaccess(u32 pid, u32 a, int thread) { u32 ok = thread ? SYNCHRONIZE | THREAD_QUERY_INFORMATION | THREAD_GET_CONTEXT | READ_CONTROL | 0x800 : SYNCHRONIZE | PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | READ_CONTROL | 0x1000; if (!il_low() || il_process(pid) <= r64_il) return a; return a & ~ok ? 0 : a; }
/* a message to a window of a higher level: only those that ask (User Interface Privilege Isolation), and what the window has let in */
/* NT 3.x does not show the properties of a window to other programs (measured on 3.1): there an atom says it */
static int byatom(void) { u32 v = r64_ver(); return !(v >> 31) && (v & 0xff) < 4; }
static char *let(char *b, HWND w, u32 m) { fmt(b, 40, "REX64.let.%x.%x", w, m); return b; }
int il_message(HWND w, u32 m)
{
    static const u16 may[] = { 0, 3, 5, 0x0D, 0x0E, 0x33, 0x7F, 0x305, 0x308, 0x30D, 0x31A }; u32 i; DWORD p = 0; char k[24], k2[40]; if (!il_low() || !w || w == HWND_BROADCAST) return 0; GetWindowThreadProcessId(w, &p); if (!p || p == GetCurrentProcessId() || il_process(p) <= r64_il) return 0;
    for (i = 0; i < sizeof may / sizeof *may; i++) if (may[i] == m) return 0; fmt(k, sizeof k, "REX64.let.%x", m); if (GetPropA(w, k) || (byatom() && GlobalFindAtomA(let(k2, w, m)))) return 0; return no("a window", 0);
}
SYS(ChangeWindowMessageFilterEx) { char k[24]; HWND w = (HWND)A32(0); u32 a = (u32)ARG(c, 2), *s = PA(u32, 3); fmt(k, sizeof k, "REX64.let.%x", (u32)ARG(c, 1)); if (!IsWindow(w) || a > 2) { LE(a > 2 ? ERROR_INVALID_PARAMETER : ERROR_INVALID_WINDOW_HANDLE); RET(0); return; } if (a == 1) SetPropA(w, k, (HANDLE)1); else RemovePropA(w, k); if (byatom()) { char k2[40]; ATOM t = GlobalFindAtomA(let(k2, w, (u32)ARG(c, 1))); if (a == 1 && !t) GlobalAddAtomA(k2); else if (a != 1 && t) GlobalDeleteAtom(t); } if (s && s[0] >= 8) s[1] = 0; RET(1); }

/* ---- asking and setting a label ----  (GetSecurityInfo, SetKernelObjectSecurity ... with LABEL_SECURITY_INFORMATION) */
u32 il_label_of(HANDLE h, u32 type) { return of_handle(h, type == 7); }
int il_label(HANDLE h, u32 type, const u8 *sacl)                /* type 6: of the kernel, 7: of a window station */
{
    static BOOL (WINAPI *uw)(HANDLE, DWORD*, void*); BOOL (WINAPI *gk)(HANDLE, DWORD, void*, DWORD, DWORD*) = adv("GetKernelObjectSecurity"), (WINAPI *sk)(HANDLE, DWORD, void*) = adv("SetKernelObjectSecurity"), (WINAPI *gu)(HANDLE, DWORD*, void*, DWORD, DWORD*) = own_proc(LoadLibraryA("USER32.DLL"), "GetUserObjectSecurity");
    u8 b[2048]; u32 d[5], i, il = IL_MEDIUM; DWORD n, si = 4; ACL *l; BOOL r; if (!uw) uw = own_proc(LoadLibraryA("USER32.DLL"), "SetUserObjectSecurity");
    for (i = 0; sacl && i < ((ACL*)sacl)->AceCount; i++) { u8 *a = ace((ACL*)sacl, i); if (a[0] == ML) rid(a + 8, &il); } if (il > r64_il) { SetLastError(ERROR_PRIVILEGE_NOT_HELD); return 0; }
    if (type == 7 ? !gu || !gu(h, &si, b, sizeof b, &n) : !gk || !gk(h, 4, b, sizeof b, &n)) return 0; if (of_handle(h, type == 7) > r64_il) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
    if (!(l = mark(part(b, 3), il))) return 0; xset(d, 0, sizeof d); d[0] = 0x40001; d[4] = (u32)l; r = type == 7 ? uw && uw(h, &si, d) : sk && sk(h, 4, d); n = GetLastError(); xfree(l); SetLastError(n); trace("label %x for %x: %d", il, h, r); return r;
}
SYS(SetKernelObjectSecurity)
{
    BOOL (WINAPI *f)(HANDLE, DWORD, void*) = adv("SetKernelObjectSecurity"); u32 si = (u32)ARG(c, 1), sd = sd32(ARG(c, 2)); BOOL r = 1; if (!f) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; }
    if ((si & LABEL) && sd) r = il_label((HANDLE)A32(0), 6, *(u16*)(sd + 2) & 0x10 ? part((u8*)sd, 2) : 0); if (r && (si & ~LABEL)) r = f((HANDLE)A32(0), si & ~LABEL, (void*)sd); if (!r) LE(GetLastError()); RET(r);
}
SYS(SetSecurityInfo)
{
    DWORD (WINAPI *f)(HANDLE, u32, u32, void*, void*, void*, void*) = adv("SetSecurityInfo"); u32 si = (u32)ARG(c, 2), ty = (u32)ARG(c, 1), r = 0; if (!f) { RET(ERROR_CALL_NOT_IMPLEMENTED); return; }
    if (si & LABEL) { if (ty != 6 && ty != 7 && ty != 1) { RET(ERROR_NOT_SUPPORTED); return; } if (!il_label((HANDLE)A32(0), ty == 7 ? 7 : 6, PA(u8, 6))) { RET(GetLastError()); return; } si &= ~LABEL; } if (si) r = f((HANDLE)A32(0), ty, si, PA(void, 3), PA(void, 4), PA(void, 5), PA(void, 6)); RET(r);
}
/* a descriptor in one piece whose SACL is the label */
static u32 labelled(u8 *o, u32 il) { static const u32 h[5] = { 0x80100001, 0, 0, 20, 0 }; xcpy(o, h, 20); xset(o + 20, 0, 28); o[20] = 2; *(u16*)(o + 22) = 28; *(u16*)(o + 24) = 1; o[28] = ML; *(u16*)(o + 30) = 20; *(u32*)(o + 32) = 1; o[36] = o[37] = 1; o[43] = 16; *(u32*)(o + 44) = il; return 48; }
SYS(GetKernelObjectSecurity)
{
    BOOL (WINAPI *f)(HANDLE, DWORD, void*, DWORD, DWORD*) = adv("GetKernelObjectSecurity"), r; u32 si = (u32)ARG(c, 1), n = (u32)ARG(c, 3); if (!f) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; }
    if (si == LABEL) { if (ARG(c, 4)) *PA(u32, 4) = 48; if (n < 48 || !PA(u8, 2)) { LE(ERROR_INSUFFICIENT_BUFFER); RET(0); return; } labelled(PA(u8, 2), of_handle((HANDLE)A32(0), 0)); RET(1); return; }
    r = f((HANDLE)A32(0), si & ~LABEL, PA(void, 2), n, PA(DWORD, 4)); if (!r) LE(GetLastError()); RET(r);
}
SYS(GetSecurityInfo)
{
    DWORD (WINAPI *f)(HANDLE, u32, u32, void**, void**, void**, void**, void**) = adv("GetSecurityInfo"); u32 si = (u32)ARG(c, 2), ty = (u32)ARG(c, 1), r, i; void *v[5] = { 0, 0, 0, 0, 0 };
    if (si == LABEL) { u8 *o; if (!ARG(c, 7)) { RET(ERROR_INVALID_PARAMETER); return; } o = (u8*)LocalAlloc(0, 48); if (!o) { RET(ERROR_NOT_ENOUGH_MEMORY); return; } labelled(o, of_handle((HANDLE)A32(0), ty == 7)); if (ARG(c, 6)) *PA(u64, 6) = (u32)o + 20; *PA(u64, 7) = (u32)o; RET(0); return; }
    if (!f) { RET(ERROR_CALL_NOT_IMPLEMENTED); return; }
    r = f((HANDLE)A32(0), ty, si & ~LABEL, &v[0], &v[1], &v[2], &v[3], &v[4]); for (i = 0; i < 5; i++) if (ARG(c, 3 + i)) *PA(u64, 3 + i) = (u32)v[i]; RET(r);
}

/* ---- which calls write, and to what ----  p: the place of the path; q: of a second one, or of the rights that are asked for */
enum { K_NONE = 1, K_PATH, K_PATHA, K_OPEN, K_OPENA, K_KEYW, K_KEYOPEN, K_MADE, K_OPENOBJ, K_PROC, K_THR, K_WND, K_MSG, K_HOOK, K_INPUT };
static const struct { const char *n; u8 k, p, q; } wr[] = {
    { "CreateFileW", K_OPEN, 0, 1 }, { "CreateFileA", K_OPENA, 0, 1 }, { "DeleteFileW", K_PATH, 0, 9 }, { "DeleteFileA", K_PATHA, 0, 9 }, { "MoveFileW", K_PATH, 0, 1 }, { "MoveFileA", K_PATHA, 0, 1 }, { "MoveFileExW", K_PATH, 0, 1 }, { "MoveFileExA", K_PATHA, 0, 1 }, { "MoveFileWithProgressW", K_PATH, 0, 1 },
    { "CopyFileW", K_PATH, 1, 9 }, { "CopyFileA", K_PATHA, 1, 9 }, { "CopyFileExW", K_PATH, 1, 9 }, { "CopyFileExA", K_PATHA, 1, 9 }, { "CreateDirectoryW", K_PATH, 0, 9 }, { "CreateDirectoryA", K_PATHA, 0, 9 }, { "CreateDirectoryExW", K_PATH, 1, 9 }, { "CreateDirectoryExA", K_PATHA, 1, 9 }, { "RemoveDirectoryW", K_PATH, 0, 9 }, { "RemoveDirectoryA", K_PATHA, 0, 9 },
    { "SetFileAttributesW", K_PATH, 0, 9 }, { "SetFileAttributesA", K_PATHA, 0, 9 }, { "SetFileSecurityW", K_PATH, 0, 9 }, { "SetFileSecurityA", K_PATHA, 0, 9 }, { "ReplaceFileW", K_PATH, 0, 1 }, { "ReplaceFileA", K_PATHA, 0, 1 }, { "CreateHardLinkW", K_PATH, 0, 1 }, { "CreateHardLinkA", K_PATHA, 0, 1 },
    { "WritePrivateProfileStringW", K_PATH, 3, 9 }, { "WritePrivateProfileStringA", K_PATHA, 3, 9 }, { "WritePrivateProfileSectionW", K_PATH, 2, 9 }, { "WritePrivateProfileSectionA", K_PATHA, 2, 9 }, { "WritePrivateProfileStructW", K_PATH, 4, 9 }, { "WritePrivateProfileStructA", K_PATHA, 4, 9 },
    { "RegOpenKeyExW", K_KEYOPEN, 4, 3 }, { "RegOpenKeyExA", K_KEYOPEN, 4, 3 }, { "RegCreateKeyExW", K_KEYW, 0, 0 }, { "RegCreateKeyExA", K_KEYW, 0, 0 }, { "RegCreateKeyW", K_KEYW, 0, 0 }, { "RegCreateKeyA", K_KEYW, 0, 0 }, { "RegSetValueExW", K_KEYW, 0, 0 }, { "RegSetValueExA", K_KEYW, 0, 0 }, { "RegSetValueW", K_KEYW, 0, 0 }, { "RegSetValueA", K_KEYW, 0, 0 },
    { "RegSetKeyValueW", K_KEYW, 0, 0 }, { "RegSetKeyValueA", K_KEYW, 0, 0 }, { "RegDeleteValueW", K_KEYW, 0, 0 }, { "RegDeleteValueA", K_KEYW, 0, 0 }, { "RegDeleteKeyW", K_KEYW, 0, 0 }, { "RegDeleteKeyA", K_KEYW, 0, 0 }, { "RegDeleteKeyExW", K_KEYW, 0, 0 }, { "RegDeleteKeyExA", K_KEYW, 0, 0 }, { "RegDeleteTreeW", K_KEYW, 0, 0 }, { "RegDeleteTreeA", K_KEYW, 0, 0 },
    { "RegSetKeySecurity", K_KEYW, 0, 0 }, { "NtSetValueKey", K_KEYW, 0, 0 }, { "NtDeleteKey", K_KEYW, 0, 0 }, { "NtDeleteValueKey", K_KEYW, 0, 0 },
    { "CreateEventW", K_MADE, 3, 0 }, { "CreateEventA", K_MADE, 3, 0 }, { "CreateMutexW", K_MADE, 2, 0 }, { "CreateMutexA", K_MADE, 2, 0 }, { "CreateSemaphoreW", K_MADE, 3, 0 }, { "CreateSemaphoreA", K_MADE, 3, 0 }, { "CreateFileMappingW", K_MADE, 5, 0 }, { "CreateFileMappingA", K_MADE, 5, 0 }, { "CreateWaitableTimerW", K_MADE, 2, 0 }, { "CreateWaitableTimerA", K_MADE, 2, 0 }, { "CreateJobObjectW", K_MADE, 1, 0 }, { "CreateJobObjectA", K_MADE, 1, 0 },
    { "CreateEventExW", K_MADE, 1, 0 }, { "CreateEventExA", K_MADE, 1, 0 }, { "CreateMutexExW", K_MADE, 1, 0 }, { "CreateMutexExA", K_MADE, 1, 0 }, { "OpenEventW", K_OPENOBJ, 0, 0 }, { "OpenEventA", K_OPENOBJ, 0, 0 }, { "OpenMutexW", K_OPENOBJ, 0, 0 }, { "OpenMutexA", K_OPENOBJ, 0, 0 }, { "OpenSemaphoreW", K_OPENOBJ, 0, 0 }, { "OpenSemaphoreA", K_OPENOBJ, 0, 0 },
    { "OpenFileMappingW", K_OPENOBJ, 0, 0 }, { "OpenFileMappingA", K_OPENOBJ, 0, 0 }, { "OpenWaitableTimerW", K_OPENOBJ, 0, 0 }, { "OpenWaitableTimerA", K_OPENOBJ, 0, 0 }, { "OpenProcess", K_PROC, 0, 0 }, { "OpenThread", K_THR, 0, 0 },
    { "SendMessageW", K_MSG, 0, 1 }, { "SendMessageA", K_MSG, 0, 1 }, { "PostMessageW", K_MSG, 0, 1 }, { "PostMessageA", K_MSG, 0, 1 }, { "SendMessageTimeoutW", K_MSG, 0, 1 }, { "SendMessageTimeoutA", K_MSG, 0, 1 }, { "SendNotifyMessageW", K_MSG, 0, 1 }, { "SendNotifyMessageA", K_MSG, 0, 1 }, { "SendMessageCallbackW", K_MSG, 0, 1 }, { "SendMessageCallbackA", K_MSG, 0, 1 },
    { "SetWindowPos", K_WND, 0, 0 }, { "MoveWindow", K_WND, 0, 0 }, { "ShowWindow", K_WND, 0, 0 }, { "ShowWindowAsync", K_WND, 0, 0 }, { "SetWindowTextW", K_WND, 0, 0 }, { "SetWindowTextA", K_WND, 0, 0 }, { "SetWindowLongW", K_WND, 0, 0 }, { "SetWindowLongA", K_WND, 0, 0 }, { "SetWindowLongPtrW", K_WND, 0, 0 }, { "SetWindowLongPtrA", K_WND, 0, 0 }, { "EnableWindow", K_WND, 0, 0 }, { "SetPropW", K_WND, 0, 0 }, { "SetPropA", K_WND, 0, 0 }, { "SetParent", K_WND, 0, 0 },
    { "SetWindowsHookExW", K_HOOK, 3, 0 }, { "SetWindowsHookExA", K_HOOK, 3, 0 }, { "AttachThreadInput", K_HOOK, 1, 0 }, { "PostThreadMessageW", K_HOOK, 0, 0 }, { "PostThreadMessageA", K_HOOK, 0, 0 }, { "SendInput", K_INPUT, 0, 0 }, { "keybd_event", K_INPUT, 0, 0 }, { "mouse_event", K_INPUT, 0, 0 },
};
static int xcmpw(const WCHAR *w, const char *a) { for (; *a && (*w == *a || (*w ^ 32) == *a); w++, a++) ; return *w || *a; }
static WCHAR *wide(CPU *c, int i, WCHAR *t) { char *a = PA(char, i); if (!a || IsBadStringPtrA(a, MAX_PATH)) return 0; t[0] = 0; MultiByteToWideChar(CP_ACP, 0, a, -1, t, MAX_PATH); return t; }
u32 thread_pid(u32 id) { HANDLE (WINAPI *op)(DWORD, BOOL, DWORD) = k32("OpenThread"); LONG (WINAPI *q)(HANDLE, u32, void*, u32, u32*) = (void*)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryInformationThread"); u32 b[7], p = 0; HANDLE h = op ? op(0x40, 0, id) : 0; if (h && q && q(h, 0, b, 28, 0) >= 0) p = b[2]; if (h) CloseHandle(h); return p; }
/* before the call.  1: refused, and the answer is set.  was: for il_after */
int il_before(CPU *c, API *a, u32 *was)
{
    WCHAR t[2][MAX_PATH], *w; u32 i, k, p, q, bad = 0; *was = 0; if (!il_low() || a->chk == K_NONE) return 0;
    if (!a->chk) { for (i = 0; i < sizeof wr / sizeof *wr && xicmp(wr[i].n, a->name); i++) ; if (i == sizeof wr / sizeof *wr) { a->chk = K_NONE; return 0; } a->chk = (u8)(2 + i); }
    i = a->chk - 2; k = wr[i].k; p = wr[i].p; q = wr[i].q;
    switch (k) {
    case K_PATH: case K_PATHA: w = k == K_PATH ? PA(WCHAR, p) : wide(c, p, t[0]); bad = il_path(w, GENERIC_WRITE); if (!bad && q != 9) { w = k == K_PATH ? PA(WCHAR, q) : wide(c, q, t[1]); bad = il_path(w, GENERIC_WRITE); } break;
    case K_OPEN: case K_OPENA: w = k == K_OPEN ? PA(WCHAR, p) : wide(c, p, t[0]); if (!w) return 0; if (!xcmpw(w, "NUL") || !xcmpw(w, "CONIN$") || !xcmpw(w, "CONOUT$") || !xcmpw(w, "CON")) return 0; bad = il_path(w, (u32)ARG(c, q)); if (!bad && !device(w) && GetFileAttributesW(w) == 0xffffffff) *was = 1; else if (!bad && device(w)) *was = 2; break;
    case K_KEYW: bad = il_key((HKEY)A32(0), GENERIC_WRITE); if (bad) { if (a->name[0] == 'N') RETS(0xC0000022u); else RET(ERROR_ACCESS_DENIED); return 1; } break;
    case K_PROC: if (!il_procaccess((u32)ARG(c, 2), (u32)ARG(c, 0), 0) && (u32)ARG(c, 0)) bad = no("a process", 0); break;
    case K_THR: if (!il_procaccess(thread_pid((u32)ARG(c, 2)), (u32)ARG(c, 0), 1) && (u32)ARG(c, 0)) bad = no("a thread", 0); break;
    case K_WND: bad = il_message((HWND)A32(0), 0xffff); break;
    case K_MSG: bad = il_message((HWND)A32(0), (u32)ARG(c, 1)); break;
    case K_HOOK: { u32 id = (u32)ARG(c, p); if (!id) bad = no("every program (a hook)", 0); else if (id != GetCurrentThreadId() && (i = thread_pid(id)) != GetCurrentProcessId() && il_process(i) > r64_il) bad = no("a thread's messages", 0); break; }
    case K_INPUT: bad = il_message(GetForegroundWindow(), 0xffff); break;
    }
    if (!bad) { if (k == K_MADE || k == K_OPENOBJ || k == K_KEYOPEN) *was = 3; return 0; }
    LE(ERROR_ACCESS_DENIED); if (k == K_OPEN || k == K_OPENA) RET(~0ull); else RET(0); return 1;
}
/* The handle that the program gets often has no right to be asked for its list.  So the object is opened once more, only for that.  1: its level is not above ours */
static int label_seen(API *a, u32 name) { HANDLE (WINAPI *f)(DWORD, BOOL, const void*) = a->proc, h; int r = 0; if (a->sys || !a->proc || a->proc == (void*)1 || !name) return 0; h = f(READ_CONTROL, 0, (void*)name); if (h) { r = of_handle(h, 0) <= r64_il; CloseHandle(h); } return r; }
/* after it: what was opened is looked at, what was made has this process's level */
void il_after(CPU *c, API *a, u32 was)
{
    u32 i = a->chk - 2, k = wr[i].k; HANDLE h = (HANDLE)(u32)c->r[RAX]; WCHAR t[MAX_PATH], *w;
    if (was == 1 && h != INVALID_HANDLE_VALUE) { w = k == K_OPEN ? PA(WCHAR, wr[i].p) : wide(c, wr[i].p, t); if (w) il_newfile(w); }
    else if (was == 2 && h != INVALID_HANDLE_VALUE && il_opened(h, (u32)ARG(c, wr[i].q), WR_FILE, "a device or pipe")) { CloseHandle(h); LE(ERROR_ACCESS_DENIED); RET(~0ull); }
    else if (was == 3 && k == K_MADE && h && ARG(c, wr[i].p) && TEB64(thr_cur(), 0x68, u32) == ERROR_ALREADY_EXISTS && il_opened(h, ~0u, ~0u, a->name)) { CloseHandle(h); LE(ERROR_ACCESS_DENIED); RET(0); }
    else if (was == 3 && k == K_OPENOBJ && h && ((u32)ARG(c, 0) & 0x500F0003u) && !label_seen(a, A32(2)) && il_opened(h, ~0u, ~0u, a->name)) { CloseHandle(h); LE(ERROR_ACCESS_DENIED); RET(0); }
    else if (was == 3 && k == K_KEYOPEN && !(u32)c->r[RAX] && ARG(c, wr[i].p)) { u64 *o = PA(u64, wr[i].p); if (il_key((HKEY)(u32)*o, (u32)ARG(c, wr[i].q))) { LONG (WINAPI *cl)(HKEY) = adv("RegCloseKey"); if (cl) cl((HKEY)(u32)*o); *o = 0; RET(ERROR_ACCESS_DENIED); } }
}

/* "S:(ML;;NW;;;LW)": older systems, and RetroExtender's function for them, read the text without its label.  Here it is put into the descriptor, and what makes an object of it finds it */
static void from_text(CPU *c, int w)
{
    BOOL (WINAPI *f)(const void*, u32, u8**, u32*) = (void*)GetProcAddress(LoadLibraryA("ADVAPI32.DLL"), w ? "ConvertStringSecurityDescriptorToSecurityDescriptorW" : "ConvertStringSecurityDescriptorToSecurityDescriptorA"); u8 *sd = 0, *n; u32 z = 0, i, il = 0; const WCHAR *s = PA(WCHAR, 0); const char *a = PA(char, 0);
    if (!f) { f = (void*)GetProcAddress(r64_shim(), w ? "ConvertStringSecurityDescriptorToSecurityDescriptorW" : "ConvertStringSecurityDescriptorToSecurityDescriptorA"); if (!f) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; } } if (!s || !ARG(c, 2)) { LE(ERROR_INVALID_PARAMETER); RET(0); return; }
    if (!f(s, (u32)ARG(c, 1), &sd, &z)) { LE(GetLastError()); RET(0); return; }
#define CH(i) (w ? s[i] : (u8)a[i])
    for (i = 0; CH(i); i++) if (CH(i) == '(' && CH(i + 1) == 'M' && CH(i + 2) == 'L' && CH(i + 3) == ';') { u32 k = i, q = 0; while (CH(k) && q < 5) if (CH(k++) == ';') q++; q = CH(k) << 8 | (CH(k) ? CH(k + 1) : 0); il = q == ('L' << 8 | 'W') ? 0x1000 : q == ('M' << 8 | 'E') ? 0x2000 : q == ('M' << 8 | 'P') ? 0x2100 : q == ('H' << 8 | 'I') ? 0x3000 : q == ('S' << 8 | 'I') ? 0x4000 : 0;
        if (q == ('S' << 8 | '-')) { static const char p[] = "S-1-16-"; u32 j; for (j = 0; p[j] && CH(k + j) == p[j]; j++) ; if (!p[j]) for (; CH(k + j) >= '0' && CH(k + j) <= '9'; j++) il = il * 10 + CH(k + j) - '0'; } il |= 0x80000000u; break; }
    if (il && *(u16*)(sd + 2) & 0x8000 && !((u32*)sd)[3] && (n = (u8*)LocalAlloc(0, z + 28)) != 0) { u8 t[48]; labelled(t, il & 0x7fffffff); xcpy(n, sd, z); xcpy(n + z, t + 20, 28); ((u32*)n)[3] = z; *(u16*)(n + 2) |= 0x10; LocalFree(sd); sd = n; z += 28; }
    *PA(u64, 2) = (u32)sd; if (ARG(c, 3)) *PA(u32, 3) = z; RET(1);
}
SYS(ConvertStringSecurityDescriptorToSecurityDescriptorW) { from_text(c, 1); }
SYS(ConvertStringSecurityDescriptorToSecurityDescriptorA) { from_text(c, 0); }
