/*
 * RetroExtender - REX64.EXE: the protections a process can have beyond its
 * rights (Windows 8 to 11: "mitigation policies"), made for x64 programs on
 * 32-bit Windows.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * They are matters of the loader and of the way into the system, and for x64
 * code both are here: it reaches Windows by no other door.  Page tables with
 * pages that cannot run are REX64.SYS's (r64sys.c).  can() names what is
 * enforced; the rest is refused, by name in the trace.  What stands behind
 * each one, and against whom, is in docs/REX64.md, "Sandbox".
 */
#include "r64.h"
#include "../common/rexmitig.h"
#include "../common/rexuilim.h"
#define LE(e) lasterr(e)
#define BLOCKED 1655                                            /* ERROR_DYNAMIC_CODE_BLOCKED */
int inj_can(int what, int start); int inj_system(const WCHAR *path);
extern volatile u32 r64_mit[]; u32 r64_mit_on;      /* the state is in r64_share (r64shr.c): others may ask */
#define NOW ((REXMIT*)r64_mit)

static const REXMIT *can(void)
{
    static REXMIT c; static int t; if (t) return &c;
    c.f[MP_DEP] = r64_nx ? MF_DEP_ON | MF_DEP_NOATL : 0;                                      /* (a processor without NX: no) */
    c.f[MP_ASLR] = MF_ASLR_BOTTOMUP | MF_ASLR_FORCE | MF_ASLR_NOSTRIPPED;                     /* MF_ASLR_HIGH: a 32-bit process has no room for it */
    c.f[MP_CODE] = MF_CODE_NONE | MF_CODE_THREADS; c.f[MP_HANDLE] = MF_HANDLE_RAISE | MF_HANDLE_FOREVER; c.f[MP_SYSCALL] = MF_SYS_NOWIN32K | MF_SYS_NOFSCTL; c.f[MP_FONT] = MF_FONT_SYSTEM;
    c.f[MP_IMAGE] = MF_IMG_NOREMOTE | MF_IMG_NOLOW | MF_IMG_SYS32; c.f[MP_CHILD] = MF_CHILD_NONE; if (!(r64_ver() >> 31)) { c.f[MP_EXTPOINT] = MF_EXT_NONE; c.f[MP_SIGNED] = MF_SIGNED_MS; }
    c.f[MP_START] = MF_START_HEAPEND | MF_START_SEHOP | MF_START_NOKTM; t = 1; return &c;
}
static const char *const kinds[MP_NUM] = { "DEP", "ASLR", "dynamic code", "strict handles", "system calls", "", "extension points", "control flow guard", "signatures", "fonts", "images", "system call filter", "payload restrictions", "child processes", "side channels", "shadow stacks", "redirection" };
static void on(void) { u32 i, a = 0; for (i = 0; i <= MP_NUM; i++) if (NOW->f[i]) a |= 1u << i; r64_mit_on = a | (r64_ui & (UIL_PARAMS | UIL_WINDOWS | UIL_ATOMS) ? 1u << 31 : 0); }
/* Where things lie.  Images that can be moved are moved up by 0 to 255 times 64 KB, all by the same, another one after each start of Windows
 * (REX64.SYS keeps the number; without it, one for a program and those that it starts) - as 32-bit Windows does since Vista.  What a program gets
 * from the lowest free place on (memory, stacks) begins 0 to 255 times 64 KB higher, another number for each process.  The images at the top
 * of the 2 GB lie lower by the first number */
u32 mit_moved(const u8 *hd)                                     /* by how much this one */
{
    u32 o = W32_(hd + 0x3C) + 24; if ((W16_(hd + o - 2) & 1) || !((W16_(hd + o + 70) & 0x40) || (NOW->f[MP_ASLR] & MF_ASLR_FORCE))) return 0; return (r64_aslr & 0xff) << 16;
}
static void aslr(void)
{
    u32 a, b, k; __asm__ __volatile__("rdtsc" : "=a"(a), "=d"(b)); a ^= GetTickCount() * 2654435761u ^ GetCurrentProcessId() * 0x9E3779B1u ^ b; a ^= a >> 15; a *= 0x2C1B3C6Du; a ^= a >> 12;
    if (!r64_aslr) { b = r64_seed ? r64_seed : a * 0x85EBCA6Bu; b ^= b >> 16; b ^= b >> 8; r64_aslr = 0x10000 | (b & 0xffff); }
    { char v[12]; u32 i, n = GetEnvironmentVariableA("REX64_ASLR", v, 12), x = 0; if (n && n < 9 && r64_trace) { for (i = 0; i < n; i++) x = x * 16 + (v[i] <= '9' ? v[i] - 48 : (v[i] | 32) - 87); r64_aslr = 0x10000 | (x & 0xffff); if (x >> 16) a = (a & 0xffffff) | x >> 16 << 24; } }        /* (to repeat a layout: numbers of a trace) */
    /* USER32 of NT 3.1 maps memory that it shares with the system at a fixed place near the end (7F470000h) with its first call.  What lies there by
     * then takes the whole user interface away from the program (measured: one start of Windows in eight) */
    if (!(r64_ver() >> 31) && (r64_ver() & 0xff) <= 4) { FindWindowA("Progman", 0); SetLastError(0); }
    k = a >> 24; if (k) VirtualAlloc(0, k << 16, MEM_RESERVE, PAGE_NOACCESS); k = r64_aslr >> 8 & 0x7f; if (k) VirtualAlloc(0, k << 16, MEM_RESERVE | MEM_TOP_DOWN, PAGE_NOACCESS); trace("images moved by %x0000, memory by %x0000 (REX64_ASLR=%x)", r64_aslr & 0xff, a >> 24, (a >> 24) << 16 | (r64_aslr & 0xffff));
}
void mit_ui(void) { static u32 done; u32 l; if (r64_ui == done) return; done = r64_ui; l = uil_on(r64_ui & 0xff) & ~(UIL_PARAMS | UIL_WINDOWS | UIL_ATOMS); if (l) die("The limits of this program's job cannot be put in place (%x).", l); on(); trace("limits of the user interface: %x", r64_ui); }
void mit_start(void) { mit_ui(); aslr(); NOW->f[MP_ASLR] |= MF_ASLR_BOTTOMUP; if (r64_nx) NOW->f[MP_DEP] |= MF_DEP_ON | MF_DEP_NOATL; if (NOW->f[MP_CHILD] & MF_CHILD_NONE) sbx_nochild(); if (NOW->f[MP_EXTPOINT] & 1) inj_can(MP_EXTPOINT, 0); if (NOW->f[MP_SIGNED] & 1) inj_can(MP_SIGNED, 0); on(); il_start(); }

static int brings(const REXMIT *m) { return ((m->f[MP_EXTPOINT] & 1) && !inj_can(MP_EXTPOINT, 1)) || ((m->f[MP_SIGNED] & 1) && !inj_can(MP_SIGNED, 1)); }       /* (r64inj.c) */
/* UpdateProcThreadAttribute (KERNEL32, 64-bit code) asks before it takes the words; r64sbx.c hands them over */
SYS(RexMitigation) { REXMIT m; int r; xset(&m, 0, sizeof m); r = rexmit_attr(PA(u64, 0), (int)ARG(c, 1), can(), &m); if (!r && brings(&m)) r = 101; if (r) trace("a new process shall have a protection that is not enforced here: word %d, bit %d: refused", r / 100, r % 100 - 1); RET(r); }
int mit_words(const u64 *w, int n, u32 *out) { int r = rexmit_attr(w, n, can(), (REXMIT*)out); return r ? r : brings((REXMIT*)out); }
SYS(SetProcessMitigationPolicy)
{
    u32 k = (u32)ARG(c, 0), n = (u32)ARG(c, 2); u8 *p = PA(u8, 1); int e; if (!p || k >= MP_NUM || n != (k == MP_DEP ? 8u : 4u)) { LE(ERROR_INVALID_PARAMETER); RET(0); return; }
    if ((k == MP_EXTPOINT || k == MP_SIGNED) && (*(u32*)p & 1) && !inj_can(k, 0)) e = ERROR_NOT_SUPPORTED; else e = rexmit_set(NOW, can(), k, *(u32*)p); if (e) { trace("SetProcessMitigationPolicy(%s, %x): %s", kinds[k], *(u32*)p, e == 5 ? "would take something back" : "not enforced here, refused"); LE(e); RET(0); return; }
    if (k == MP_CHILD && (NOW->f[k] & MF_CHILD_NONE)) sbx_nochild(); on(); RET(1);
}
SYS(GetProcessMitigationPolicy)
{
    u32 k = (u32)ARG(c, 1), n = (u32)ARG(c, 3); u8 *p = PA(u8, 2); REXMIT o; if (!p) { LE(ERROR_INVALID_PARAMETER); RET(0); return; }
    if (k == MP_MASK) { u64 w[2]; if (n != 8 && n != 16) { LE(ERROR_INVALID_PARAMETER); RET(0); return; } rexmit_mask(can(), w); xcpy(p, w, n); RET(1); return; }
    if (k >= MP_NUM || n != (k == MP_DEP ? 8u : 4u)) { LE(ERROR_INVALID_PARAMETER); RET(0); return; }
    if (A32(0) == 0xffffffffu || GetCurrentProcess() == (HANDLE)A32(0)) o = *NOW; else if (!shr_mit_of((HANDLE)A32(0), o.f)) { LE(ERROR_NOT_SUPPORTED); RET(0); return; }      /* (a 32-bit program: nobody here knows) */
    xset(p, 0, n); *(u32*)p = o.f[k]; if (k == MP_DEP) p[4] = 1; RET(1);
}
/* a thread that may make code all the same (ThreadDynamicCodePolicy) */
SYS(SetThreadInformation)
{
    u32 k = (u32)ARG(c, 1), n = (u32)ARG(c, 3); u32 *p = PA(u32, 2); THR *t = thr_cur(); u32 id = A32(0);
    if (k != 2) { trace("SetThreadInformation: class %d refused", k); LE(ERROR_NOT_SUPPORTED); RET(0); return; } if (!p || n != 4 || (id != 0xfffffffeu && (HANDLE)id != GetCurrentThread())) { LE(ERROR_INVALID_PARAMETER); RET(0); return; }
    if (*p && (NOW->f[MP_CODE] & 3) != 3) { LE(ERROR_ACCESS_DENIED); RET(0); return; } t->codeout = *p != 0; RET(1);
}
SYS(HeapSetInformation) { u32 k = (u32)ARG(c, 1); if (k == 1 && !ARG(c, 0)) { NOW->f[MP_START] |= MF_START_HEAPEND; on(); } RET(1); }      /* 0, a hint: low fragmentation */

/* ---- in force ---- */
static int code(void) { return (r64_mit_on >> MP_CODE & 1) && !thr_cur()->codeout; }
int mit_newcode(u32 prot) { if (!(prot & 0xF0) || !code()) return 0; trace("no code at run time in this process: refused"); return BLOCKED; }     /* new memory that can run */
int mit_tocode(u32 at, u32 n, u32 prot)                         /* its protection changes: to run, or code that becomes writable */
{
    MEMORY_BASIC_INFORMATION m; u32 e = at + n; if (!(r64_mit_on >> MP_CODE & 1) || !code()) return 0; at &= ~0xfffu;
    for (; at < e && VirtualQuery((void*)at, &m, sizeof m); at = (u32)m.BaseAddress + m.RegionSize) { int was = (m.Protect & 0xF0) != 0; if ((prot & 0xF0) && (!was || (prot & 0xC0))) { trace("no code at run time in this process: refused at %x", at); return BLOCKED; } }
    return 0;
}
int mit_font(const WCHAR *w)                                    /* a font from this file?  0: yes */
{
    WCHAR full[MAX_PATH], dir[MAX_PATH], *fp; char a[MAX_PATH], b[MAX_PATH]; u32 n; if (!(NOW->f[MP_FONT] & 1)) return 0; if (!w) return 1;
    n = GetWindowsDirectoryW(dir, MAX_PATH - 8); if (!n) return 1; wcat(dir, L"\\Fonts\\"); n += 7; if (!GetFullPathNameW(w, MAX_PATH, full, &fp)) return 1; for (fp = full; *fp; fp++) if (*fp == '|') *fp = 0;
    { u32 i; for (i = 0; w[i] && w[i] != '\\'; i++) ; if (!w[i]) return 0; }                   /* (a name alone: Windows looks in its own folder) */
    w2a(a, full, n + 1); w2a(b, dir, n + 1); if (!xicmp(a, b)) return 0;
    dir[n - 1] = 0; if (GetFileAttributesW(dir) == 0xffffffffu) { static const WCHAR *const old[2] = { L"SYSTEM\\", L"SYSTEM32\\" }; int i; for (i = 0; i < 2; i++) { u32 k; dir[n - 6] = 0; wcat(dir, old[i]); k = wlen(dir); w2a(a, full, k + 1); w2a(b, dir, k + 1); if (!xicmp(a, b)) return 0; } }        /* (before Windows 95 and NT 4.0 that folder is not there) */
    trace("only fonts of Windows in this process: %S refused", w); return 1;
}
static int remote(const WCHAR *p) { WCHAR r[4]; if (p[0] == '\\' && p[1] == '\\') return !(p[2] == '?' && p[3] == '\\' && p[4] && p[5] == ':') && p[2] != '.'; if (!p[0] || p[1] != ':') return 0; r[0] = p[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0; return GetDriveTypeW(r) == DRIVE_REMOTE; }
int mit_image(const WCHAR *path, const u8 *hd)                  /* may it be loaded?  0: yes, else the error */
{
    u32 pe = W32_(hd + 0x3C); u32 f = NOW->f[MP_IMAGE];
    if ((f & MF_IMG_NOREMOTE) && remote(path)) { trace("no images of other computers in this process: %S refused", path); return ERROR_ACCESS_DENIED; }
    if ((f & MF_IMG_NOLOW) && il_file(path) < IL_MEDIUM) { trace("no images that a program of low integrity may have written: %S refused", path); return ERROR_ACCESS_DENIED; }
    if ((NOW->f[MP_ASLR] & MF_ASLR_NOSTRIPPED) && (W16_(hd + pe + 22) & 1)) { trace("no images that cannot be moved: %S refused", path); return ERROR_INVALID_IMAGE_HASH_; }
    if ((NOW->f[MP_SIGNED] & MF_SIGNED_MS) && (W16_(hd + pe + 22) & 0x2000) && !inj_system(path)) { trace("only DLLs of the system in this process: %S refused", path); return ERROR_INVALID_IMAGE_HASH_; }
    return 0;
}
int mit_sys32(void) { return (NOW->f[MP_IMAGE] & MF_IMG_SYS32) != 0; }
int mit_ktm(void) { return (NOW->f[MP_START] & MF_START_NOKTM) != 0; }
int mit_fsctl(u32 code) { if (!(NOW->f[MP_SYSCALL] & MF_SYS_NOFSCTL) || (code >> 16) != 9) return 0; trace("no FSCTL in this process: %x refused", code); return 1; }
void mit_heap(const void *p) { if (!(NOW->f[MP_START] & MF_START_HEAPEND) || !p) return; trace("a damaged heap, or %x given back twice: the program ends", p); TerminateProcess(GetCurrentProcess(), 0xC0000374u); }
/* its first argument is a number, not a window (on NT 3.1 a window can have a number like 58h) */
static int number(const char *n) { static const char *const k[] = { "GetSystemMetrics", "GetSysColor", "GetKeyState", "GetAsyncKeyState", "MapVirtualKey", "SystemParametersInfo", "VkKeyScan", "keybd_event", "mouse_event", "ToAscii", "ToUnicode", "GetQueueStatus", "PostQuitMessage", "ExitWindows", "MsgWaitForMultiple", "GetDlgCtrl", "GetKeyNameText", "OemKeyScan", "MessageBeep", "SetDoubleClickTime", "SetCaretBlinkTime", "SetCaretPos", "SetCursorPos", "ShowCursor", "GetSystemMetricsForDpi", "PostThreadMessage", "AttachThreadInput", "EnumThreadWindows", "GetClassLong", "CreateWindowEx", "AdjustWindowRect", "GetClipboardData", "SetClipboardData", "IsClipboardFormat", "EnumClipboardFormats", "GetGuiResources", "WaitForInputIdle", "Char", "IsChar", "Load", "Create", "SwapMouseButton", "GetMessageTime", "SetRect", "OffsetRect", "InflateRect", "RegisterHotKey" }; u32 i; for (i = 0; i < sizeof k / sizeof *k; i++) if (!xcmp(n, k[i], xlen(k[i]))) return xicmp(n, "CreateCaret"); return 0; }
/* before a call: a DLL of the user interface in a process that has none.  1: refused */
int mit_call(CPU *c, API *a)
{
    const char *d = r64_dlls[a->dll];
    if ((*r64_alone || (NOW->f[MP_CHILD] & MF_CHILD_NONE)) && (!xcmp(a->name, "ShellExecute", 12) || !xicmp(a->name, "WinExec") || !xicmp(a->name, "LoadModule"))) {      /* the other ways to start a program (CreateProcess: r64sbx.c) */
        int ex = !xcmp(a->name, "ShellExecuteEx", 14); u8 *s = ex ? PA(u8, 0) : 0; trace("%s: this program may start no other", a->name); if (s) *(u64*)(s + 56) = 5 /* SE_ERR_ACCESSDENIED */; LE(ERROR_ACCESS_DENIED); RET(ex ? 0 : 5); return 1; }
    if ((r64_ui & UIL_WINDOWS) && !xicmp(d, "USER32.DLL")) {    /* windows of others: there are none (as the kernel of 2000 says it) */
        int k, two = !xicmp(a->name, "SetParent") || !xicmp(a->name, "MapWindowPoints") || !xicmp(a->name, "FindWindowExW") || !xicmp(a->name, "FindWindowExA"); for (k = 0; k <= two; k++) { u32 w = h32(ARG(c, k)); DWORD p = 0; if ((w == 0xffff || w == 0xffffffffu) && (!xcmp(a->name, "Send", 4) || !xcmp(a->name, "Post", 4))) p = 1; else if (w > 15 && (w >= 0x10000 || !number(a->name)) && IsWindow((HWND)w)) GetWindowThreadProcessId((HWND)w, &p); if (!p || p == GetCurrentProcessId()) continue; if (r64_trace > 1) trace("%s: a window outside of this job", a->name); LE(ERROR_INVALID_WINDOW_HANDLE); RET(0); return 1; } }
    if ((r64_ui & UIL_ATOMS) && !xicmp(d, "KERNEL32.DLL") && !xcmp(a->name, "Global", 6) && a->name[xlen(a->name) - 1] != 'x') {        /* atoms of its own */
        const char *n = a->name; int w = n[xlen(n) - 1] == 'W'; SetLastError(0);
        if (!xcmp(n, "GlobalAddAtomA", 15) || !xcmp(n, "GlobalAddAtomW", 15)) RET(w ? AddAtomW(PA(WCHAR, 0)) : AddAtomA(PA(char, 0))); else if (!xcmp(n, "GlobalFindAtom", 14)) RET(w ? FindAtomW(PA(WCHAR, 0)) : FindAtomA(PA(char, 0))); else if (!xcmp(n, "GlobalDeleteAtom", 17)) RET(DeleteAtom((ATOM)ARG(c, 0))); else if (!xcmp(n, "GlobalGetAtomName", 17)) RET(w ? GetAtomNameW((ATOM)ARG(c, 0), PA(WCHAR, 1), (int)ARG(c, 2)) : GetAtomNameA((ATOM)ARG(c, 0), PA(char, 1), (int)ARG(c, 2))); else goto others; LE(GetLastError()); return 1; }
others:
    if ((r64_ui & UIL_PARAMS) && !xicmp(d, "USER32.DLL") && ((!xcmp(a->name, "SystemParametersInfo", 20) && uil_sets((u32)ARG(c, 0))) || !xicmp(a->name, "SetSysColors") || !xicmp(a->name, "SetDoubleClickTime") || !xicmp(a->name, "SwapMouseButton") || !xicmp(a->name, "SetCaretBlinkTime"))) { trace("%s: not in this job", a->name); LE(ERROR_ACCESS_DENIED); RET(0); return 1; }
    if (a->name[0] == 'A' && (NOW->f[MP_FONT] & 1) && !xcmp(a->name, "AddFont", 7)) {
        WCHAR w[MAX_PATH]; const char *n = a->name; int ex = !xcmp(n, "AddFontMem", 10); w[0] = 0; if (!ex && n[xlen(n) - 1] == 'A') MultiByteToWideChar(CP_ACP, 0, PA(char, 0), -1, w, MAX_PATH);
        if (ex || mit_font(n[xlen(n) - 1] == 'A' ? w : PA(WCHAR, 0))) { LE(ERROR_ACCESS_DENIED); RET(0); return 1; } }
    if (mit_ktm() && !xicmp(d, "KTMW32.DLL")) { trace("%s: no transactions in this process", a->name); LE(ERROR_NOT_SUPPORTED); RET(!xcmp(a->name, "Create", 6) || !xcmp(a->name, "Open", 4) ? ~0ull : 0); return 1; }
    if (!(NOW->f[MP_SYSCALL] & MF_SYS_NOWIN32K)) return 0;
    if (xicmp(d, "USER32.DLL") && xicmp(d, "GDI32.DLL") && xicmp(d, "IMM32.DLL") && xicmp(d, "MSIMG32.DLL")) return 0;
    if (r64_trace > 1) trace("%s: no user interface in this process", a->name); LE(ERROR_ACCESS_DENIED); RET(0); return 1;
}
/* after it: a handle that is none.  Only of DLLs whose handles are the kernel's */
void mit_after(CPU *c, API *a, u64 h)
{
    const char *d; u32 e; if (!(NOW->f[MP_HANDLE] & MF_HANDLE_RAISE)) return; d = r64_dlls[a->dll]; e = TEB64(thr_cur(), 0x68, u32);
    if (!xicmp(d, "NTDLL.DLL") ? (u32)c->r[RAX] != 0xC0000008u : (xicmp(d, "KERNEL32.DLL") && xicmp(d, "ADVAPI32.DLL")) || e != ERROR_INVALID_HANDLE || ((u32)c->r[RAX] && (u32)c->r[RAX] != 0xffffffffu)) return;
    if (!xicmp(a->name, "GetLastError") || !xicmp(a->name, "SetLastError") || !xcmp(a->name, "Rex", 3)) return;
    if ((u32)h + 16 < 17) return;                               /* 0 and -1 to -16: "none", this process ... */
    trace("%s(%x): a handle that is none, in a process that checks them", a->name, (u32)h); raise64(c, 0xC0000008u, 0, 0, 0, 0);
}
