/*
 * shimapi245.c - RetroExtender shim, batch 245: disks and drives as devices on
 *                the systems based on DOS (Windows 95, 98, ME)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * On Windows NT a disk is a file: "\\.\PhysicalDrive0" is opened, read by
 * sectors, and asked for its geometry, partitions and name with
 * DeviceIoControl; a volume is "\\.\C:".  Windows 95 has neither name, and
 * every disk tool lists no disk at all (BOOTICE 1.3.4, measured).  What it has:
 *
 *   hard disks       the BIOS disk services (Int 13h), which the protected
 *       mode drivers of Windows answer.  VWIN32's documented door to them is
 *       for floppy disks only; the system's DPMI services take a call for any
 *       disk (KERNEL32 function 1 is the system's own way there), with a
 *       buffer in DOS memory
 *   drive letters    Int 25h / 26h, and Int 21h function 7305h for FAT32,
 *       through VWIN32, into the program's memory
 *   writing          only under a volume lock (Int 21h function 440Dh, codes
 *       4Bh / 6Bh for a disk, 4Ah / 6Ah for a drive): taken for each write in
 *       the three steps the system asks for, and given back after it
 *   names            the registry entries of the devices present (shimapi26.c)
 *   USB sticks       of the WINUSB driver (github.com/ages2001/WINUSB) have no
 *       number of the BIOS: the driver's own function for sectors reads and
 *       writes them.  They get the numbers behind the BIOS's
 *   S.M.A.R.T.       SMARTVSD.VXD, where the system has it (Windows 98): the
 *       same control codes as on Windows NT.  Without it: "not supported".
 *
 * A disk's handle is one of VWIN32's, remembered here with the position and
 * the size.  Reads and writes are whole sectors, as on Windows NT.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#define REXSH_NO_DEVPATH
#include "shimhost.h"
#include "shimovl.h"
#include "rexlegacy.h"
#include "rexdevs.h"

LONG g_dk245n;                                             /* disk handles open: 0 for almost every program (shimapi26.c asks first) */
#ifdef _WIN64
int rexsh_dk9_vxd(WORD id, WORD fn, DWORD a0, BYTE *out, DWORD cap, DWORD *got) { (void)id; (void)fn; (void)a0; (void)out; (void)cap; *got = 0; return 0; }
int rexsh_dk9_open(const char *f, DWORD acc, HANDLE *h) { (void)f; (void)acc; (void)h; return 0; }
void rexsh_dk9_volume(HANDLE h, char letter, DWORD acc) { (void)h; (void)letter; (void)acc; }
int rexsh_dk9_rw(HANDLE h, void *b, DWORD n, DWORD *got, OVERLAPPED *ov, int write, BOOL *r) { (void)h; (void)b; (void)n; (void)got; (void)ov; (void)write; (void)r; return 0; }
int rexsh_dk9_seek(HANDLE h, LONGLONG off, DWORD how, LONGLONG *now, BOOL *r) { (void)h; (void)off; (void)how; (void)now; (void)r; return 0; }
int rexsh_dk9_ctl(HANDLE h, DWORD code, const void *in, DWORD ni, BYTE *out, DWORD no, DWORD *ret, BOOL *r) { (void)h; (void)code; (void)in; (void)ni; (void)out; (void)no; (void)ret; (void)r; return 0; }
void rexsh_dk9_close(HANDLE h) { (void)h; }
void rexsh_dk9_exit(void) { }
int rexsh_dk9_first(HANDLE h, BYTE *b) { (void)h; (void)b; return 0; }
#else
BOOL rexsh_vol9_query(HANDLE vw, char letter, const DWORD *in, DWORD inlen, BYTE *out, DWORD outlen, LPDWORD ret);      /* shimapi26.c */

typedef struct { DWORD ebx, edx, ecx, eax, edi, esi, flags; } DIOC245;
#pragma pack(1)
typedef struct { DWORD edi, esi, ebp, res, ebx, edx, ecx, eax; WORD fl, es, ds, fs, gs, ip, cs, sp, ss; } RM245;
typedef struct { BYTE size, res; WORD n, off, seg; DWORD lo, hi; } DAP245;
typedef struct { DWORD s; WORD n; void *p; } PKT245;                      /* Int 25h's packet */
#pragma pack()
typedef struct {
    HANDLE h; int kind;                                                   /* 1 a hard disk (unit 80h ...), 2 a drive (unit 0 = A:) */
    int unit, ext, fat32; DWORD acc, bps, heads, secs, locked; LONGLONG pos, size;     /* size in bytes; ext: Int 13h functions 42h - 48h */
    int raw, haslet, news; DWORD let;                                           /* raw: 1 + the driver's index (WINUSB), 0: a disk of the BIOS; let: the drive letters on it; news: 1 written to */
} DK245;
#define MAX245 32
static DK245 g_dk[MAX245];
static CRITICAL_SECTION g_cs; static LONG g_csi;
#define IN245  { rexl_cs_once(&g_csi, &g_cs); EnterCriticalSection(&g_cs); }
#define OUT245 LeaveCriticalSection(&g_cs);

/* ---- the system's DPMI services --------------------------------------------------------- */
static FARPROC g_vx; static DWORD g_a, g_b, g_c, g_d, g_si, g_di, g_cf, g_spv; static int g_ask;
static WORD g_seg, g_sel; static BYTE *g_lin; static void *g_w16;
static DWORD g_buf245, g_t16, g_targ16; static FARPROC g_qt16; static int g_own16; static WORD g_cs16;      /* g_buf245: the size of the buffer in DOS memory, what a disk's command block needs left out */
#define MOST245 0x4000UL                                                  /* 32 sectors a time */
#define BUF245 g_buf245
static FARPROC k32_245(DWORD n)
{
    BYTE *b = (BYTE *)(GetModuleHandleA)("KERNEL32.DLL"); DWORD *d, a; IMAGE_EXPORT_DIRECTORY *x;
    if (!b) return NULL;
    d = &((IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew))->OptionalHeader.DataDirectory[0].VirtualAddress;
    if (!d[0]) return NULL;
    x = (IMAGE_EXPORT_DIRECTORY *)(b + d[0]);
    if (n < x->Base || n - x->Base >= x->NumberOfFunctions) return NULL;
    a = ((DWORD *)(b + (DWORD)(ULONG_PTR)x->AddressOfFunctions))[n - x->Base];
    return a ? (FARPROC)(b + a) : NULL;
}
/* Int 31h with the registers in g_a ...: VWIN32's service 29h (device 2Ah) */
#if defined(__WATCOMC__)
static void int31(void)
{
    _asm {
        pushad
        push es
        mov g_spv, esp
        mov ebx, g_b
        mov edx, g_d
        mov esi, g_si
        mov edi, g_di
        push g_c
        push g_a
        push 002A0029h
        call dword ptr g_vx
        mov esp, g_spv
        mov g_a, eax
        mov g_b, ebx
        mov g_c, ecx
        mov g_d, edx
        mov g_si, esi
        mov g_di, edi
        mov eax, 0
        adc eax, 0
        mov g_cf, eax
        pop es
        popad
    }
}
#else
static void int31(void) { g_cf = 1; }                                     /* (the compile check with another compiler) */
#endif
/* the lock of the 16-bit half of Windows, as a call into 16-bit code has it */
static void w16_245(int in)
{
    typedef void (WINAPI *GL)(void **); typedef void (WINAPI *SL)(void *); GL gl; SL f;
    if (!g_w16) { gl = (GL)k32_245(93); if (gl) gl(&g_w16); }
    f = g_w16 ? (SL)k32_245(in ? 97 : 98) : NULL;
    if (f) f(g_w16);
}
/* DOS memory.  The system's virtual machine has next to none left: the 16-bit kernel takes it all when Windows starts
 * (DPMI answers "8, not enough", measured on Windows 95 RTM), and gives of it with GlobalDosAlloc - called through
 * QT_Thunk, the system's own way from 32 to 16 bits (it wants 40h free bytes below EBP and pops nothing of ours). */
#ifdef __WATCOMC__
__declspec(naked) static DWORD __cdecl long16(void)                      /* g_t16(DWORD g_targ16) */
{
    __asm {
        push ebp
        mov ebp, esp
        sub esp, 40h
        push ebx
        push esi
        push edi
        push g_targ16
        mov edx, g_t16
        call dword ptr g_qt16
        and eax, 0FFFFh
        shl edx, 16
        or eax, edx
        lea esp, [ebp-4Ch]
        pop edi
        pop esi
        pop ebx
        mov esp, ebp
        pop ebp
        ret
    }
}
__declspec(naked) static DWORD __cdecl word16(void)                      /* g_t16(WORD g_targ16) */
{
    __asm {
        push ebp
        mov ebp, esp
        sub esp, 40h
        push ebx
        push esi
        push edi
        mov eax, g_targ16
        push ax
        mov edx, g_t16
        call dword ptr g_qt16
        and eax, 0FFFFh
        lea esp, [ebp-4Ch]
        pop edi
        pop esi
        pop ebx
        mov esp, ebp
        pop ebp
        ret
    }
}
#else
static DWORD long16(void) { return 0; }
static DWORD word16(void) { return 0; }
#endif
static DWORD kernel16(const char *fn)                                    /* a function of KRNL386.EXE, 16:16 */
{
    typedef DWORD (WINAPI *LL)(LPCSTR); typedef void (WINAPI *FL)(DWORD); typedef DWORD (WINAPI *GP)(DWORD, LPCSTR);
    LL ll = (LL)k32_245(35); FL fl = (FL)k32_245(36); GP gp = (GP)k32_245(37); DWORD m, r;
    if (!g_qt16) g_qt16 = (GetProcAddress)((GetModuleHandleA)("KERNEL32.DLL"), "QT_Thunk");
    if (!g_qt16 || !ll || !fl || !gp) return 0;
    m = ll("KRNL386.EXE");
    if (m < 32) return 0;
    r = gp(m, fn); fl(m);
    return r;
}
static int ready245(void)
{
    DWORD v = GetVersion(), r;
    if (!(v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 4) return 0;           /* (Windows 3.1 has no such door) */
    if (g_lin) return 1;
    if (!g_ask) { g_ask = 1; g_vx = k32_245(1); }
    if (!g_vx) return 0;
    g_own16 = 0; g_buf245 = MOST245;
    w16_245(1);
    g_a = 0x0100; g_b = MOST245 / 16 + 6; g_c = g_d = g_si = g_di = 0; int31();
    w16_245(0);
    if (g_cf || !(g_a & 0xFFFF)) {
        g_t16 = kernel16("GlobalDosAlloc"); g_targ16 = MOST245 + 96; r = g_t16 ? long16() : 0;
        if (!r) { g_targ16 = 0x800UL + 96; g_buf245 = 0x800UL; r = g_t16 ? long16() : 0; }        /* (four sectors, then) */
        if (!r) { rexsh_trace("disks: no DOS memory", "", g_t16, g_b); return 0; }
        g_a = r >> 16; g_d = r & 0xFFFF; g_own16 = 1;
    }
    g_seg = (WORD)g_a; g_sel = (WORD)g_d; g_lin = (BYTE *)((DWORD)g_seg << 4);
    rexsh_trace("disks: DOS memory", g_own16 ? "of the 16-bit kernel" : "of DPMI", g_seg, g_buf245);
    return 1;
}
static void gone245(void)
{
    if (!g_lin) return;
    if (g_cs16) { g_t16 = kernel16("FreeSelector"); g_targ16 = g_cs16; if (g_t16) word16(); g_cs16 = 0; }
    if (g_own16) { g_t16 = kernel16("GlobalDosFree"); g_targ16 = g_sel; if (g_t16) word16(); g_lin = NULL; g_seg = g_sel = 0; return; }
    w16_245(1); g_a = 0x0101; g_d = g_sel; g_b = g_c = g_si = g_di = 0; int31(); w16_245(0);
    g_lin = NULL; g_seg = g_sel = 0;
}
/* Int 13h: 1 done, 0 refused (the disk's error in AH) */
static int i13(RM245 *r)
{
    r->fl = 0x202; r->ss = r->sp = 0; r->res = 0;
    w16_245(1);
    g_a = 0x0300; g_b = 0x13; g_c = g_d = g_si = 0; g_di = (DWORD)r; int31();
    w16_245(0);
    return !g_cf && !(r->fl & 1);
}
/* A request to a VxD of the WINDRV drivers (github.com/ages2001/WINUSB, src/inc/winapi.h: { fn, status, arg0, arg1,
 * arg2, buflen, retlen, buf }) at its entry for protected-mode programs, as their own USBTREE.EXE does on Windows
 * 95 / 98 / ME: Int 2Fh function 1684h gives it, AX = 3 and CX:DX = the request's real-mode address.  That takes
 * 16-bit code: a few bytes of it stand behind the buffer, called through QT_Thunk.
 * LEN bytes of data are at g_lin + 64, before and after.  1: done, *got bytes; 0: no such driver, or it refused. */
#define WINUSB245 0x3D34
#define CODE245 (BUF245 + 32)
static DWORD g_ent16; static WORD g_entid;
static int req245(WORD id, WORD fn, DWORD a0, DWORD a1, DWORD a2, DWORD len, DWORD *got)
{
    static const BYTE ask[] = { 0x57, 0x06, 0x33, 0xFF, 0x8E, 0xC7, 0xB8, 0x84, 0x16, 0xBB, 0, 0, 0xCD, 0x2F, 0x8C, 0xC2, 0x8B, 0xC7, 0x07, 0x5F, 0xCB };      /* push di, es; es:di = 0; ax = 1684h, bx = id; int 2Fh; dx:ax = es:di; pop es, di; retf */
    static const BYTE go[] = { 0xB8, 0x03, 0x00, 0xB9, 0, 0, 0x33, 0xD2, 0x9A, 0, 0, 0, 0, 0xCB };      /* ax = 3, cx:dx = the request; call far; retf */
    BYTE *q = g_lin, *c = g_lin + CODE245; DWORD r;
    *got = 0;
    if (!g_cs16) { g_t16 = kernel16("AllocDStoCSAlias"); g_targ16 = g_sel; g_cs16 = g_t16 ? (WORD)word16() : 0; if (!g_cs16) return 0; }
    if (!g_ent16 || g_entid != id) {
        memcpy(c, ask, sizeof ask); memcpy(c + 10, &id, 2);
        g_t16 = (DWORD)g_cs16 << 16 | CODE245; g_ent16 = long16(); g_entid = id;
        if (!g_ent16) return 0;                                           /* no such driver */
    }
    memset(q, 0, 64); *(WORD *)q = fn; *(DWORD *)(q + 4) = a0; *(DWORD *)(q + 8) = a1; *(DWORD *)(q + 12) = a2; *(DWORD *)(q + 16) = len; *(DWORD *)(q + 24) = (DWORD)g_seg << 16 | 64;
    memcpy(c, go, sizeof go); memcpy(c + 4, &g_seg, 2); memcpy(c + 9, &g_ent16, 4);
    g_t16 = (DWORD)g_cs16 << 16 | CODE245; g_targ16 = 0; r = word16();
    if (r || *(WORD *)(q + 2)) return 0;
    *got = *(DWORD *)(q + 20); return 1;
}
int rexsh_dk9_vxd(WORD id, WORD fn, DWORD a0, BYTE *out, DWORD cap, DWORD *got)
{
    DWORD n; int ok = 0;
    *got = 0;
    IN245
    if (ready245()) {
        if (req245(id, fn, a0, 0, 0, BUF245 - 64, &n)) { if (n > BUF245 - 64) n = BUF245 - 64; if (n > cap) n = cap; memcpy(out, g_lin + 64, n); *got = n; ok = 1; }
        if (!g_dk245n) gone245();
    }
    OUT245
    return ok;
}
static HANDLE vw245(void) { return (CreateFileA)("\\\\.\\vwin32", 0, 0, NULL, 0, FILE_FLAG_DELETE_ON_CLOSE, NULL); }
static int dioc245(HANDLE h, DWORD code, DIOC245 *r)
{
    DWORD cb = 0; r->flags = 1;
    return (DeviceIoControl)(h, code, r, sizeof *r, r, sizeof *r, &cb, NULL) && !(r->flags & 1);
}

/* ---- sectors --------------------------------------------------------------------------------- */
/* A disk on a controller without a driver of its own (SATA in AHCI mode under Windows 95) is the BIOS's alone, and a BIOS that cannot
 * work under Windows either lets a second or five go by and refuses, or says it has read and has not (both seen, SeaBIOS): the
 * buffer still held another disk's first sector, whose text was taken for a partition table, and a list of disks took minutes.
 * So the buffer is marked before a read; and a disk that took its time to refuse is left alone for half a minute. */
static DWORD g_slow[16];
static int disk_rw(DK245 *d, LONGLONG at, DWORD n, BYTE *b, int write)    /* N sectors, at most BUF245 / 512 */
{
    RM245 r; DWORD s = (DWORD)at, t0 = GetTickCount(), *slow = &g_slow[d->unit & 15], mark; int try_;
    if (*slow && t0 - *slow < 30000UL) return 0;
    *slow = 0;
    if (write) memcpy(g_lin, b, n * 512);
    for (try_ = 0; try_ < 2; try_++) {
        mark = 0x5AC3691EUL ^ GetTickCount() ^ s << 7; if (!write) { *(DWORD *)g_lin = mark; *(DWORD *)(g_lin + 256) = ~mark; *(DWORD *)(g_lin + n * 512 - 4) = mark; }
        memset(&r, 0, sizeof r); r.edx = (DWORD)d->unit;
        if (s + n <= 1024UL * d->heads * d->secs && !(at >> 32)) {         /* what the first BIOS reaches: by cylinder, head and sector */
            DWORD c = s / (d->heads * d->secs), h = s / d->secs % d->heads, k = s % d->secs + 1;
            r.eax = (write ? 0x0300UL : 0x0200UL) | n; r.ecx = (c & 0xFF) << 8 | (c >> 2 & 0xC0) | k; r.edx |= h << 8; r.es = g_seg;
        } else {
            DAP245 *p = (DAP245 *)(g_lin + BUF245);
            if (!d->ext) return 0;
            memset(p, 0, sizeof *p); p->size = sizeof *p; p->n = (WORD)n; p->seg = g_seg; p->lo = s; p->hi = (DWORD)(at >> 32);
            r.eax = write ? 0x4300UL : 0x4200UL; r.ds = g_seg; r.esi = BUF245;
        }
        if (i13(&r)) {
            if (write || *(DWORD *)g_lin != mark || *(DWORD *)(g_lin + 256) != ~mark || *(DWORD *)(g_lin + n * 512 - 4) != mark) { if (!write) memcpy(b, g_lin, n * 512); return 1; }
            rexsh_trace("disk: Int 13h says it has read, and has not", "", s, (DWORD)d->unit);
        } else
        rexsh_trace(write ? "disk: Int 13h does not write" : "disk: Int 13h does not read", "", s, r.eax & 0xFFFF);
        if (GetTickCount() - t0 > 3000UL) break;
        memset(&r, 0, sizeof r); r.edx = (DWORD)d->unit; i13(&r);          /* the disk is reset, once more */
    }
    if (GetTickCount() - t0 > 2000UL) *slow = GetTickCount() | 1;
    return 0;
}
static int raw_rw(DK245 *d, LONGLONG at, DWORD n, BYTE *b, int write)     /* the driver may do fewer at a time than asked for */
{
    DWORD len, got;
    while (n) {
        len = (BUF245 - 64) / d->bps * d->bps; if (len > n * d->bps) len = n * d->bps;
        if (write) memcpy(g_lin + 64, b, len);
        if (!req245(WINUSB245, 0x24 /* WINF_RAWIO */, (DWORD)(d->raw - 1) | (write ? 0x80000000UL : 0), (DWORD)at, (DWORD)(at >> 32), len, &got) || !got || got > len || got % d->bps) {
            rexsh_trace(write ? "disk: WINUSB does not write" : "disk: WINUSB does not read", "", (DWORD)at, *(WORD *)(g_lin + 2)); return 0;
        }
        if (!write) memcpy(b, g_lin + 64, got);
        at += got / d->bps; n -= got / d->bps; b += got;
    }
    return 1;
}
static int drive_rw(DK245 *d, LONGLONG at, DWORD n, BYTE *b, int write)
{
    PKT245 p; DIOC245 r;
    p.s = (DWORD)at; p.n = (WORD)n; p.p = b; memset(&r, 0, sizeof r); r.ebx = (DWORD)&p;
    if (d->fat32) { r.eax = 0x7305; r.ecx = 0xFFFF; r.edx = (DWORD)d->unit + 1; r.esi = write ? 1 : 0; if (dioc245(d->h, 6, &r)) return 1; memset(&r, 0, sizeof r); r.ebx = (DWORD)&p; }
    r.eax = (DWORD)d->unit; r.ecx = 0xFFFF;
    if (dioc245(d->h, write ? 3 : 2, &r)) return 1;
    if (!d->fat32) { memset(&r, 0, sizeof r); r.ebx = (DWORD)&p; r.eax = 0x7305; r.ecx = 0xFFFF; r.edx = (DWORD)d->unit + 1; r.esi = write ? 1 : 0; if (dioc245(d->h, 6, &r)) { d->fat32 = 1; return 1; } }
    rexsh_trace(write ? "drive: Int 26h does not write" : "drive: Int 25h does not read", "", (DWORD)at, r.eax & 0xFFFF);
    return 0;
}
/* The volume lock: levels 1, 2 and 3 for a write (level 0, for the program's own
 * FSCTL_LOCK_VOLUME, fails while a file is open, as on Windows NT). */
static int lock245(DK245 *d, int level, int on)
{
    DIOC245 r; int fat32;
    for (fat32 = 1; fat32 >= 0; fat32--) {                                 /* 48h: the systems that know FAT32 */
        memset(&r, 0, sizeof r); r.eax = 0x440D; r.ecx = (fat32 ? 0x4800UL : 0x0800UL) | (d->kind == 1 ? 0x4BUL : 0x4AUL) | (on ? 0 : 0x20UL);
        r.ebx = (DWORD)level << 8 | (d->kind == 1 ? (DWORD)d->unit : (DWORD)d->unit + 1); r.edx = on && level == 1 ? 1 : 0;
        if (dioc245(d->h, 1, &r)) return 1;
    }
    if (on) rexsh_trace("disk: the volume lock was refused", "", (DWORD)level, r.eax & 0xFFFF);
    return 0;
}
/* Int 21h function 710Dh: what Windows has in its caches of a drive is written and forgotten */
static void forget245(int unit)
{
    RM245 r; memset(&r, 0, sizeof r); r.eax = 0x710D; r.ecx = 1; r.edx = (DWORD)unit + 1; r.fl = 0x203;
    w16_245(1); g_a = 0x0300; g_b = 0x21; g_c = g_d = g_si = 0; g_di = (DWORD)&r; int31(); w16_245(0);
    if (g_cf || (r.fl & 1)) rexsh_trace("drive: its cache was not emptied", "", (DWORD)unit, r.eax & 0xFFFF);
}
static DWORD letters245(int unit);
static DWORD let245(DK245 *d) { if (!d->haslet) { d->let = letters245(d->unit); d->haslet = 1; } return d->let; }
/* the program has locked the disk, or a drive on it, itself (through this handle or another one) */
static int own245(DK245 *d)
{
    DK245 *g; int i;
    for (i = 0; i < MAX245; i++) if ((g = &g_dk[i])->h && g->locked) {
        if (g->kind == d->kind && g->unit == d->unit) return 1;
        if (g->kind == 2 && d->kind == 1 && ((let245(d) >> g->unit) & 1)) return 1;
        if (g->kind == 1 && d->kind == 2 && ((let245(g) >> d->unit) & 1)) return 1;
    }
    return 0;
}
/* The system mounts a drive once and keeps where its tables are.  When somebody has written another file system
 * there, it goes on with the old places (measured on 95: a stick an image was written to showed rubbish, and
 * writing would have spoilt it).  It looks again after the lock FORMAT takes: level 0, and level 0 once more
 * with "for formatting" (DX = 4).  Refused while files are open there: nothing is done then. */
static void remount245(HANDLE vw, int unit)
{
    DIOC245 r; DK245 v; int fat32, n = 0, k;
    memset(&v, 0, sizeof v); v.h = vw; v.kind = 2; v.unit = unit;
    if (lock245(&v, 0, 1)) for (n = 1, fat32 = 1; fat32 >= 0 && n < 2; fat32--) {
        memset(&r, 0, sizeof r); r.eax = 0x440D; r.ecx = fat32 ? 0x484AUL : 0x084AUL; r.ebx = (DWORD)unit + 1; r.edx = 4;
        if (dioc245(vw, 1, &r)) n = 2;
    }
    forget245(unit);
    for (k = 0; k < n; k++) lock245(&v, 0, 0);
    rexsh_trace(n == 2 ? "drive: mounted again" : "drive: not mounted again (files are open there?)", "", (DWORD)unit, (DWORD)n);
}
static void news245(DK245 *d)                                             /* what was written is there: the drives it is on are looked at again */
{
    DWORD m; int L;
    if (!d->news || !ready245()) return;
    d->news = 0; m = d->kind == 2 ? 1UL << d->unit : let245(d);
    for (L = 2; L < 26; L++) if ((m >> L) & 1) {
        int i, held = 0;
        for (i = 0; i < MAX245; i++) if (g_dk[i].h && g_dk[i].locked && ((g_dk[i].kind == 2 && g_dk[i].unit == L) || (g_dk[i].kind == 1 && ((let245(&g_dk[i]) >> L) & 1)))) { held = 1; g_dk[i].news = 1; }      /* (when that lock is given back) */
        if (!held) remount245(d->h, L);
    }
}
/* FSCTL_LOCK_VOLUME: level 0, nobody else reads or writes; refused while a file is open there.  On a disk of the
 * BIOS's the lock of the disk, on one of the driver's that of each drive on it. */
static int hold245(DK245 *d, int on)
{
    DK245 v; int L; DWORD m;
    if (!d->raw) return lock245(d, 0, on);
    memset(&v, 0, sizeof v); v.h = d->h; v.kind = 2; m = let245(d);
    for (L = 2; L < 26; L++) if ((m >> L) & 1) {
        v.unit = L; if (lock245(&v, 0, on) || !on) continue;
        while (--L >= 2) if ((m >> L) & 1) { v.unit = L; lock245(&v, 0, 0); }
        return 0;
    }
    return 1;
}
/* a disk of the driver's is written below Windows: its drives are locked, one by one, and their caches emptied */
static int rawlock245(DK245 *d, int on)
{
    DK245 v; int L, i, lv, mine;
    let245(d);
    for (L = on ? 0 : 25; L >= 0 && L < 26; L += on ? 1 : -1) if ((d->let >> L) & 1) {
        for (mine = i = 0; i < MAX245; i++) if (g_dk[i].h && g_dk[i].locked && (g_dk[i].kind == 2 ? g_dk[i].unit == L : g_dk[i].unit == d->unit)) mine = 1;       /* the program has locked it itself */
        if (!on) forget245(L);
        if (mine) continue;
        memset(&v, 0, sizeof v); v.h = d->h; v.kind = 2; v.unit = L;
        if (!on) { for (lv = 3; lv > 0; lv--) lock245(&v, lv, 0); continue; }
        for (lv = 1; lv <= 3; lv++) if (!lock245(&v, lv, 1)) {
            while (--lv > 0) lock245(&v, lv, 0);
            { DWORD all = d->let; d->let &= (1UL << L) - 1; rawlock245(d, 0); d->let = all; }
            return 0;
        }
    }
    return 1;
}
static int sectors245(DK245 *d, LONGLONG at, DWORD n, BYTE *b, int write)
{
    DWORD k, most = BUF245 / d->bps; int lv = 0, ok = 1;
    if (write && (d->kind == 1 ? at + n > 1 : !at)) d->news = 1;           /* (a disk's first sector alone changes no drive) */
    if (d->raw) {
        if (write && !rawlock245(d, 1)) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
        ok = raw_rw(d, at, n, b, write);
        if (write) rawlock245(d, 0);
        if (!ok) SetLastError(write ? ERROR_WRITE_FAULT : ERROR_READ_FAULT);
        return ok;
    }
    if (write && own245(d)) lv = -1;                                       /* its own lock lets it write */
    else if (write) for (lv = 1; lv <= 3; lv++) if (!lock245(d, lv, 1)) { while (--lv > 0) lock245(d, lv, 0); SetLastError(ERROR_ACCESS_DENIED); return 0; }
    while (ok && n) {
        k = n > most ? most : n;
        ok = d->kind == 1 ? disk_rw(d, at, k, b, write) : drive_rw(d, at, k, b, write);
        at += k; b += k * d->bps; n -= k;
    }
    if (write && d->kind == 1) { DWORD m = let245(d); int L; for (L = 2; L < 26; L++) if ((m >> L) & 1) forget245(L); }
    if (write && lv > 0) for (lv = 3; lv > 0; lv--) lock245(d, lv, 0);
    if (!ok) SetLastError(write ? ERROR_WRITE_FAULT : ERROR_READ_FAULT);
    return ok;
}

/* ---- what is there -------------------------------------------------------------------------------- */
static int disks245(void)                                                  /* hard disks, 0 none */
{
    RM245 r; memset(&r, 0, sizeof r); r.eax = 0x0800; r.edx = 0x80;
    return i13(&r) ? (int)(r.edx & 0xFF) : 0;
}
static int facts245(DK245 *d)                                              /* geometry and size of a disk */
{
    RM245 r; BYTE *p = g_lin; LONGLONG n = 0;
    memset(&r, 0, sizeof r); r.eax = 0x0800; r.edx = (DWORD)d->unit;
    if (!i13(&r) || (r.edx & 0xFF) <= (DWORD)(d->unit - 0x80)) return 0;
    d->bps = 512; d->heads = (r.edx >> 8 & 0xFF) + 1; d->secs = r.ecx & 0x3F; if (!d->secs) return 0;
    n = ((LONGLONG)((r.ecx >> 8 & 0xFF) | (r.ecx & 0xC0) << 2) + 1) * d->heads * d->secs;
    memset(&r, 0, sizeof r); r.eax = 0x4100; r.ebx = 0x55AA; r.edx = (DWORD)d->unit;
    d->ext = i13(&r) && (r.ebx & 0xFFFF) == 0xAA55 && (r.ecx & 1);
    if (d->ext) {
        memset(p, 0, 66); *(WORD *)p = 26; memset(&r, 0, sizeof r); r.eax = 0x4800; r.edx = (DWORD)d->unit; r.ds = g_seg;
        if (i13(&r) && *(LONGLONG *)(p + 16) > 0) { d->size = *(LONGLONG *)(p + 16) * 512; return 1; }
    }
    memset(&r, 0, sizeof r); r.eax = 0x1500; r.edx = (DWORD)d->unit;       /* the number of sectors, the older question */
    if (i13(&r) && (r.eax >> 8 & 0xFF) == 3) { LONGLONG m = (LONGLONG)(r.ecx & 0xFFFF) << 16 | (r.edx & 0xFFFF); if (m > n) n = m; }
    d->size = n * 512;
    return 1;
}
/* Which disk has which number: the BIOS's have their own, the driver's those that are left.  A disk both have is the BIOS's. */
typedef struct { int raw; DWORD bps; LONGLONG n; } MAP245;                /* raw 0 none, -1 of the BIOS, else 1 + the driver's index */
static MAP245 g_map[16]; static DWORD g_mapt; static int g_mapok;
#define WD245 106                                                         /* struct windiskinfo, packed */
static void map245(void)
{
    int i, k, c, n; DWORD got = 0; BYTE *b, *q; DK245 t, u; BYTE x[4096], y[512];
    if (g_mapok && GetTickCount() - g_mapt < 1500) return;
    memset(g_map, 0, sizeof g_map); c = disks245();
    for (i = 0; i < c && i < 16; i++) { memset(&t, 0, sizeof t); t.kind = 1; t.unit = 0x80 + i; if (facts245(&t)) { g_map[i].raw = -1; g_map[i].bps = 512; g_map[i].n = t.ext ? t.size / 512 : 0; } }
    b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, WD245 * 16);
    if (b && req245(WINUSB245, 0x20 /* WINF_DISKS */, 0, 0, 0, WD245 * 16 < BUF245 - 64 ? WD245 * 16 : BUF245 - 64, &got) && got <= WD245 * 16 && got % WD245 == 0) {
        memcpy(b, g_lin + 64, got); n = (int)(got / WD245);
        for (k = 0; k < n; k++) {
            q = b + WD245 * k; if (q[1] != 3 || !q[2]) continue;           /* on USB, and there */
            memset(&t, 0, sizeof t); t.kind = 1; t.raw = q[0] + 1; t.bps = *(DWORD *)(q + 12); t.size = ((LONGLONG)*(DWORD *)(q + 8) << 32 | *(DWORD *)(q + 4));
            if (t.bps < 512 || t.bps > 4096 || (t.bps & (t.bps - 1)) || t.size <= 0) continue;
            for (i = 0; i < c && i < 16; i++) if (g_map[i].raw == -1 && t.bps == 512 && (!g_map[i].n || g_map[i].n == t.size)) {
                memset(&u, 0, sizeof u); u.kind = 1; u.unit = 0x80 + i; u.bps = 512; if (!facts245(&u)) continue;
                if (raw_rw(&t, 0, 1, x, 0) && disk_rw(&u, 0, 1, y, 0) && !memcmp(x, y, 512)) break;
            }
            if (i < c && i < 16) continue;
            for (i = 0; i < 16; i++) if (!g_map[i].raw) { g_map[i].raw = t.raw; g_map[i].bps = t.bps; g_map[i].n = t.size; break; }
        }
    }
    if (b) HeapFree(GetProcessHeap(), 0, b);
    g_mapt = GetTickCount(); g_mapok = 1;
}
static int disk245(int n, DK245 *t)                                       /* T->unit becomes the disk's, with its geometry and size */
{
    t->kind = 1; t->unit = 0x80 + n; t->raw = 0; map245();
    if (n >= 16) return n < disks245() && facts245(t);
    if (!g_map[n].raw) return 0;
    if (g_map[n].raw < 0) return facts245(t);
    t->raw = g_map[n].raw; t->bps = g_map[n].bps; t->heads = 255; t->secs = 63; t->size = g_map[n].n * t->bps;       /* (the geometry Windows NT gives every disk on USB) */
    return 1;
}
static int number245(const char *f)                                       /* "\\.\PhysicalDriveN": N, else -1 */
{
    static const char P[] = "\\\\.\\PhysicalDrive"; int n = 0, i = (int)sizeof P - 1;
    if (!f || rexl_strnicmp(f, P, (size_t)i) || !f[i]) return -1;
    for (; f[i] >= '0' && f[i] <= '9'; i++) n = n * 10 + f[i] - '0';
    return f[i] || n > 99 ? -1 : n;
}
static DK245 *find245(HANDLE h) { int i; if (h && g_dk245n) for (i = 0; i < MAX245; i++) if (g_dk[i].h == h) return &g_dk[i]; return NULL; }
static DK245 *new245(void) { int i; for (i = 0; i < MAX245; i++) if (!g_dk[i].h) { memset(&g_dk[i], 0, sizeof g_dk[i]); return &g_dk[i]; } return NULL; }
/* 1: the name is a disk's; *h the handle, or INVALID_HANDLE_VALUE with the error set */
int rexsh_dk9_open(const char *f, DWORD acc, HANDLE *h)
{
    int n = number245(f); DK245 *d, t; DWORD e = ERROR_FILE_NOT_FOUND;
    if (n < 0) return 0;
    *h = INVALID_HANDLE_VALUE;
    IN245
    if (ready245()) {
        memset(&t, 0, sizeof t); t.acc = acc;
        if (disk245(n, &t)) {
            d = new245(); e = ERROR_TOO_MANY_OPEN_FILES;
            if (d) { t.h = vw245(); if (t.h != INVALID_HANDLE_VALUE) { *d = t; *h = t.h; InterlockedIncrement(&g_dk245n); e = 0; } else e = GetLastError(); }
        }
        if (!g_dk245n) gone245();
    }
    OUT245
    rexsh_trace(e ? "disk: not opened" : "disk opened", f, e ? 0 : (DWORD)(ULONG_PTR)*h, e ? e : t.secs);
    SetLastError(e);
    return 1;
}
/* "\\.\X:", which shimapi26.c has opened */
void rexsh_dk9_volume(HANDLE h, char letter, DWORD acc)
{
    DK245 *d; BYTE b[4096]; char root[4]; DWORD sc = 0, bs = 0, fr = 0, all = 0;
    root[0] = letter; root[1] = ':'; root[2] = '\\'; root[3] = 0;
    IN245
    d = new245();
    if (d) {
        d->h = h; d->kind = 2; d->unit = (letter | 32) - 'a'; d->acc = acc; d->bps = 512; InterlockedIncrement(&g_dk245n);
        if (GetDriveTypeA(root) == DRIVE_CDROM) { d->bps = 2048; if (GetDiskFreeSpaceA(root, &sc, &bs, &fr, &all)) d->size = (LONGLONG)all * sc * bs; d->secs = 32; d->heads = 64; }
        else if (drive_rw(d, 0, 1, b, 0) && (b[0] == 0xEB || b[0] == 0xE9)) {      /* the boot sector says how large it is */
            DWORD n = *(WORD *)(b + 19); if (!n) n = *(DWORD *)(b + 32);
            if (*(WORD *)(b + 11) >= 128 && *(WORD *)(b + 11) <= 4096) d->bps = *(WORD *)(b + 11);
            d->secs = *(WORD *)(b + 24); d->heads = *(WORD *)(b + 26); d->size = (LONGLONG)n * d->bps; if (!*(WORD *)(b + 22)) d->fat32 = 1;
        }
        if (!d->secs) d->secs = 63;
        if (!d->heads) d->heads = 255;
    }
    OUT245
}
void rexsh_dk9_close(HANDLE h)
{
    DK245 *d; DWORD e = GetLastError();
    if (!g_dk245n) return;
    IN245
    d = find245(h);
    if (d) { if (d->locked == 1) hold245(d, 0); d->locked = 0; news245(d); d->h = NULL; if (!InterlockedDecrement(&g_dk245n)) gone245(); }
    OUT245
    SetLastError(e);
}
void rexsh_dk9_exit(void) { if (g_lin) gone245(); }                        /* the process ends */

/* ---- reading, writing, the position ------------------------------------------------------------------ */
int rexsh_dk9_rw(HANDLE h, void *b, DWORD n, DWORD *got, OVERLAPPED *ov, int write, BOOL *r)
{
    DK245 *d; LONGLONG at; DWORD e = 0;
    if (!g_dk245n) return 0;
    IN245
    d = find245(h);
    if (!d) { OUT245 return 0; }
    at = ov ? (LONGLONG)ov->OffsetHigh << 32 | ov->Offset : d->pos; if (got) *got = 0;
    if (!(d->acc & (write ? GENERIC_WRITE : GENERIC_READ)) && !(d->acc & GENERIC_ALL)) e = ERROR_ACCESS_DENIED;
    else if (n % d->bps || at % d->bps || at < 0) e = ERROR_INVALID_PARAMETER;
    else if (d->size && at >= d->size && n) e = write ? ERROR_SECTOR_NOT_FOUND : ERROR_SECTOR_NOT_FOUND;
    else {
        if (d->size && at + n > d->size) n = (DWORD)(d->size - at);
        if (n && !sectors245(d, at / d->bps, n / d->bps, (BYTE *)b, write)) e = GetLastError();
        else { if (got) *got = n; d->pos = at + n; }
    }
    OUT245
    if (ov) { ov->Internal = e ? 0xC0000001UL : 0; ov->InternalHigh = e ? 0 : n; if (ov->hEvent) SetEvent(rexovl_event(h, ov->hEvent)); }
    SetLastError(e); *r = !e;
    return 1;
}
int rexsh_dk9_seek(HANDLE h, LONGLONG off, DWORD how, LONGLONG *now, BOOL *r)
{
    DK245 *d; LONGLONG p; DWORD e = 0;
    if (!g_dk245n) return 0;
    IN245
    d = find245(h);
    if (!d) { OUT245 return 0; }
    p = how == FILE_BEGIN ? off : d->pos + off;
    if (how == FILE_END) e = ERROR_INVALID_FUNCTION;                        /* a device has no end (as on Windows NT) */
    else if (how > FILE_END) e = ERROR_INVALID_PARAMETER;
    else if (p < 0) e = ERROR_NEGATIVE_SEEK;
    else if (p % d->bps) e = ERROR_INVALID_PARAMETER;
    else d->pos = p;
    if (now) *now = d->pos;
    OUT245
    SetLastError(e); *r = !e;
    return 1;
}

/* ---- partitions -------------------------------------------------------------------------------------------- */
typedef struct { LONGLONG start, len; DWORD hidden, num; BYTE type, boot, rec, rewrite; DWORD pad; } PI245;      /* PARTITION_INFORMATION */
static int extended245(int t) { return t == 5 || t == 0x0F || t == 0x85; }
/* the primary table, then four entries for each link of the chain in the extended partition; numbers as Windows NT gives them */
static int layout245(DK245 *d, PI245 *p, int max, DWORD *sig)
{
    BYTE b[4096]; int n = 0, i, k, num = 1, deep = 0; LONGLONG ebr = 0, base = 0, next;
    *sig = 0; memset(p, 0, sizeof *p * (size_t)max);
    for (;;) {
        if (n + 4 > max || !sectors245(d, ebr, 1, b, 0)) break;
        if (b[510] != 0x55 || b[511] != 0xAA || (b[0x1BE] | b[0x1CE] | b[0x1DE] | b[0x1EE]) & 0x7F) break;      /* (a file system's first sector ends in 55AAh too, with text where the table is) */
        if (!ebr) *sig = *(DWORD *)(b + 0x1B8);
        next = 0;
        for (i = 0; i < 4; i++) {
            const BYTE *e = b + 0x1BE + i * 16; DWORD s = *(const DWORD *)(e + 8), l = *(const DWORD *)(e + 12); int x = extended245(e[4]);
            if (!e[4] || !l) continue;
            if (ebr && x) { p[n + i].start = (base + s) * 512; next = base + s; }
            else { p[n + i].start = (ebr + s) * 512; if (x) { base = s; next = s; } }
            p[n + i].len = (LONGLONG)l * 512; p[n + i].hidden = s; p[n + i].type = e[4]; p[n + i].boot = (BYTE)(e[0] == 0x80);
            p[n + i].rec = (BYTE)(!x && (e[4] == 1 || e[4] == 4 || e[4] == 6 || e[4] == 7 || e[4] == 0x0B || e[4] == 0x0C || e[4] == 0x0E));
        }
        n += 4; ebr = next;
        if (!next || ++deep > 64 || (d->size && next >= d->size / 512)) break;
    }
    for (k = 0; k < n; k++) if (p[k].type && !extended245(p[k].type)) p[k].num = (DWORD)num++;
    return n;
}
/* the disk and the partition a drive letter is on: their first sectors are the same */
static int where245(DK245 *v, DWORD *disk, PI245 *part)
{
    BYTE a[4096], b[4096]; int i, k, n, c; DWORD sig; DK245 t; PI245 *p; int ok = 0;
    if (v->kind != 2 || v->unit < 2 || v->bps != 512 || !drive_rw(v, 0, 1, a, 0) || !ready245()) return 0;
    p = (PI245 *)HeapAlloc(GetProcessHeap(), 0, sizeof *p * 132); if (!p) return 0;
    c = disks245(); if (c < 16) c = 16;
    for (i = 0; i < c && !ok; i++) {
        memset(&t, 0, sizeof t); if (!disk245(i, &t) || t.bps != 512) continue;
        if (sectors245(&t, 0, 1, b, 0) && !memcmp(a, b, 512)) { memset(part, 0, sizeof *part); part->len = t.size; *disk = (DWORD)i; ok = 1; break; }       /* no partitions: the drive is the whole disk */
        n = layout245(&t, p, 132, &sig);
        for (k = 0; k < n && !ok; k++) if (p[k].num && sectors245(&t, p[k].start / 512, 1, b, 0) && !memcmp(a, b, 512)) { ok = 1; *disk = (DWORD)i; *part = p[k]; }
    }
    HeapFree(GetProcessHeap(), 0, p);
    return ok;
}
static DWORD letters245(int unit)                                             /* the drives on a disk, bit 2 = C: */
{
    int L; char root[4]; DWORD disk, m = 0; PI245 p; DK245 v; BYTE b[4096];
    root[1] = ':'; root[2] = '\\'; root[3] = 0;
    for (L = 2; L < 26; L++) {
        root[0] = (char)('A' + L); if (GetDriveTypeA(root) != DRIVE_FIXED && GetDriveTypeA(root) != DRIVE_REMOVABLE) continue;
        memset(&v, 0, sizeof v); v.kind = 2; v.unit = L; v.bps = 512; v.h = vw245(); if (v.h == INVALID_HANDLE_VALUE) continue;
        if (drive_rw(&v, 0, 1, b, 0) && where245(&v, &disk, &p) && (int)disk == unit - 0x80) m |= 1UL << L;
        (CloseHandle)(v.h);
    }
    return m;
}
static char letter245(int unit)                                               /* a drive letter on the disk: the registry knows its device by that */
{
    char c, root[4]; DWORD disk; PI245 p; char f = 0; DK245 v; BYTE b[4096];
    root[1] = ':'; root[2] = '\\'; root[3] = 0;
    for (c = 'C'; c <= 'Z' && !f; c++) {
        root[0] = c; if (GetDriveTypeA(root) != DRIVE_FIXED && GetDriveTypeA(root) != DRIVE_REMOVABLE) continue;
        memset(&v, 0, sizeof v); v.kind = 2; v.unit = c - 'A'; v.bps = 512; v.h = vw245(); if (v.h == INVALID_HANDLE_VALUE) continue;
        if (drive_rw(&v, 0, 1, b, 0) && where245(&v, &disk, &p) && (int)disk == unit - 0x80) f = c;
        (CloseHandle)(v.h);
    }
    return f;
}

/* ---- DeviceIoControl ------------------------------------------------------------------------------------------ */
#define NEED245(n) if (!out || no < (DWORD)(n)) { e = ERROR_INSUFFICIENT_BUFFER; break; } len = (DWORD)(n); memset(out, 0, len);
static void partex245(BYTE *o, const PI245 *p)                                  /* PARTITION_INFORMATION_EX, 144 bytes */
{
    memset(o, 0, 144); memcpy(o + 8, &p->start, 8); memcpy(o + 16, &p->len, 8);
    *(DWORD *)(o + 24) = p->num; o[28] = p->rewrite; o[32] = p->type; o[33] = p->boot; o[34] = p->rec; *(DWORD *)(o + 36) = p->hidden;
}
static int smart245(DK245 *d, DWORD code, const void *in, DWORD ni, BYTE *out, DWORD no, DWORD *len)
{
    BYTE b[600]; HANDLE h; BOOL ok; DWORD got = 0;
    if (d->raw) { SetLastError(ERROR_NOT_SUPPORTED); return 0; }              /* (the driver has no door for the stick's own commands) */
    h = (CreateFileA)("\\\\.\\SMARTVSD", 0, 0, NULL, CREATE_NEW, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { rexsh_trace("disk: this Windows has no S.M.A.R.T. driver (SMARTVSD.VXD)", "", GetLastError(), 0); SetLastError(ERROR_NOT_SUPPORTED); return 0; }
    memset(b, 0, sizeof b); if (in && ni <= sizeof b) memcpy(b, in, ni);
    if (code != 0x00074080UL && ni >= 32) b[12] = (BYTE)(d->unit - 0x80);     /* SENDCMDINPARAMS.bDriveNumber */
    ok = (DeviceIoControl)(h, code, in ? b : NULL, ni, out, no, &got, NULL);
    { DWORD e = GetLastError(); (CloseHandle)(h); *len = got; SetLastError(ok ? 0 : e ? e : ERROR_NOT_SUPPORTED); }
    return ok;
}
/* sector 0 of the disk behind a handle (b NULL: is it one?); 0: none (shimapi325.c) */
int rexsh_dk9_first(HANDLE h, BYTE *b)
{
    DK245 *d; int r;
    if (!g_dk245n) return 0;
    IN245
    d = find245(h); r = d && d->kind == 1 && d->bps == 512 && (!b || sectors245(d, 0, 1, b, 0));
    OUT245
    return r;
}
static const char *pad245(char *o, const char *s, int n) { int i; if (!s[0]) { o[0] = 0; return o; } for (i = 0; i < n; i++) o[i] = *s ? *s++ : ' '; o[n] = 0; return o; }
int rexsh_dk9_ctl(HANDLE h, DWORD code, const void *in, DWORD ni, BYTE *out, DWORD no, DWORD *ret, BOOL *r)
{
    DK245 *d; DWORD e = 0, len = 0, sig = 0, disk = 0; PI245 *p = NULL, one; int n = 0, i, cd, bus = 0; char l; DVFACT f; int known = 0;
    if (!g_dk245n) return 0;
    /* What a USB driver has told of the disk, asked for before this file's lock is taken: the list of devices opens
     * disks while it holds its own (two threads stood still on Windows 98, each with the lock the other wanted). */
    if (code == 0x002D1400UL || code == 0x002D0C14UL) {
        int dn = -1;
        IN245
        d = find245(h); if (d) dn = d->kind == 1 ? d->unit - 0x80 : d->bps != 2048 && where245(d, &disk, &one) ? (int)disk : -1;
        OUT245
        known = dn >= 0 && dv9x_fact(dn, &f); if (dn >= 0 && code == 0x002D1400UL) bus = known ? f.bus : dv9x_bus(dn);
    }
    IN245
    d = find245(h);
    if (!d) { OUT245 return 0; }
    cd = d->bps == 2048;
    memset(&one, 0, sizeof one);
    if (code == 0x0007400CUL || code == 0x00070050UL) { p = (PI245 *)HeapAlloc(GetProcessHeap(), 0, sizeof *p * 132); if (!p) e = ERROR_NOT_ENOUGH_MEMORY; }
    if (!e) switch (code) {
    case 0x00070000UL: case 0x0002404CUL:                                        /* IOCTL_DISK_GET_DRIVE_GEOMETRY, _CDROM_ */
    case 0x000700A0UL:                                                            /* ..._EX */
        NEED245(code == 0x000700A0UL ? 32 : 24)
        *(LONGLONG *)out = d->size / ((LONGLONG)d->heads * d->secs * d->bps); *(DWORD *)(out + 8) = d->kind == 1 || (d->unit > 1 && !cd) ? 12 /* FixedMedia */ : 11 /* RemovableMedia */;
        *(DWORD *)(out + 12) = d->heads; *(DWORD *)(out + 16) = d->secs; *(DWORD *)(out + 20) = d->bps;
        if (code == 0x000700A0UL) memcpy(out + 24, &d->size, 8);
        break;
    case 0x0007405CUL: NEED245(8) memcpy(out, &d->size, 8); break;                /* IOCTL_DISK_GET_LENGTH_INFO */
    case 0x00074004UL: case 0x00070048UL:                                         /* IOCTL_DISK_GET_PARTITION_INFO, _EX */
        if (d->kind == 1) one.len = d->size;
        else if (!where245(d, &disk, &one)) { if (d->unit > 1) { e = ERROR_INVALID_FUNCTION; break; } one.len = d->size; }
        if (code == 0x00074004UL) { NEED245(32) memcpy(out, &one, 32); } else { NEED245(144) partex245(out, &one); }
        break;
    case 0x0007400CUL: case 0x00070050UL:                                         /* IOCTL_DISK_GET_DRIVE_LAYOUT, _EX */
        if (d->kind != 1) { e = ERROR_INVALID_FUNCTION; break; }
        n = layout245(d, p, 132, &sig);
        if (code == 0x0007400CUL) { NEED245(8 + 32 * (n ? n : 4)) ((DWORD *)out)[0] = (DWORD)n; ((DWORD *)out)[1] = sig; for (i = 0; i < n; i++) memcpy(out + 8 + 32 * i, &p[i], 32); }
        else { NEED245(48 + 144 * (n ? n : 4)) ((DWORD *)out)[1] = (DWORD)n; ((DWORD *)out)[2] = sig; for (i = 0; i < n; i++) partex245(out + 48 + 144 * i, &p[i]); }
        break;
    case 0x002D1080UL:                                                            /* IOCTL_STORAGE_GET_DEVICE_NUMBER */
        if (d->kind == 2 && !cd && !where245(d, &disk, &one)) { e = ERROR_INVALID_FUNCTION; break; }
        NEED245(12) ((DWORD *)out)[0] = cd ? 2 : 7; ((DWORD *)out)[1] = d->kind == 1 ? (DWORD)(d->unit - 0x80) : cd ? 0 : disk; ((DWORD *)out)[2] = d->kind == 1 ? 0 : cd ? 0xFFFFFFFFUL : one.num;
        break;
    case 0x00560000UL:                                                            /* IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS */
        if (d->kind != 2 || !where245(d, &disk, &one)) { e = ERROR_INVALID_FUNCTION; break; }
        NEED245(32) *(DWORD *)out = 1; *(DWORD *)(out + 8) = disk; memcpy(out + 16, &one.start, 8); memcpy(out + 24, &one.len, 8);
        break;
    case 0x002D1400UL:                                                            /* IOCTL_STORAGE_QUERY_PROPERTY */
        if (bus && in && ni >= 8 && ((const DWORD *)in)[0] == 1 && ((const DWORD *)in)[1] <= 1) {      /* STORAGE_ADAPTER_DESCRIPTOR: what is known of it, its bus (balenaEtcher leaves out a disk without: Windows 98's own disk was not marked as the system's) */
            BYTE t[32];
            if (((const DWORD *)in)[1]) break;
            memset(t, 0, sizeof t); *(DWORD *)t = *(DWORD *)(t + 4) = 32; *(DWORD *)(t + 8) = 0x10000UL; *(DWORD *)(t + 12) = 17; t[24] = (BYTE)bus; *(WORD *)(t + 26) = 1;
            NEED245(8) len = no < 32 ? no : 32; memcpy(out, t, len);
            break;
        }
        {   /* a disk on USB: the driver has told what it is */
            if (known && in && ni >= 8 && !((const DWORD *)in)[0] && ((const DWORD *)in)[1] <= 1) {
                if (((const DWORD *)in)[1] == 0) {
                    BYTE t[40 + 140]; char pv[9], pp[17], pr[5]; const char *w[4]; DWORD at = 40, k, L; w[3] = f.serial;
                    /* (filled up with blanks to 8, 16 and 4 as the disk itself answers and Windows gives it: BOOTICE puts them together) */
                    w[0] = pad245(pv, f.vendor, 8); w[1] = pad245(pp, f.product, 16); w[2] = pad245(pr, f.rev, 4);
                    memset(t, 0, sizeof t); *(DWORD *)t = 40; t[8] = (BYTE)f.type; t[10] = (BYTE)f.removable; *(DWORD *)(t + 28) = (DWORD)f.bus;       /* STORAGE_DEVICE_DESCRIPTOR */
                    for (k = 0; k < 4; k++) if (w[k][0]) { L = (DWORD)lstrlenA(w[k]) + 1; memcpy(t + at, w[k], L); *(DWORD *)(t + 12 + 4 * k) = at; at += L; }
                    *(DWORD *)(t + 4) = at; NEED245(8) len = no < at ? no : at; memcpy(out, t, len);
                }
                break;
            }
        }
        l = d->kind == 2 ? (char)('A' + d->unit) : letter245(d->unit);
        if (l) { if (!rexsh_vol9_query(d->h, l, (const DWORD *)in, ni, out, no, &len)) e = GetLastError(); }
        else if (!in || ni < 8 || ((const DWORD *)in)[0] || ((const DWORD *)in)[1] > 1) e = ERROR_INVALID_FUNCTION;
        else if (((const DWORD *)in)[1] == 0) { NEED245(40) *(DWORD *)out = 40; *(DWORD *)(out + 4) = 40; *(DWORD *)(out + 28) = (DWORD)bus; }      /* no letter on the disk: no name */
        break;
    case 0x002D0C14UL:
        if (known) { NEED245(8) out[0] = 8; out[4] = (BYTE)f.removable; out[6] = 1; break; }      /* (a disk on USB can be pulled out) */
        NEED245(8) out[0] = 8; out[4] = (BYTE)(d->kind == 2 && (d->unit < 2 || cd)); break;    /* IOCTL_STORAGE_GET_HOTPLUG_INFO */
    case 0x00090018UL:                                                            /* FSCTL_LOCK_VOLUME */
        for (i = 0; i < MAX245; i++) if (g_dk[i].h && g_dk[i].locked && g_dk[i].kind == d->kind && g_dk[i].unit == d->unit) e = ERROR_ACCESS_DENIED;
        if (!e) { if (own245(d)) d->locked = 2; else if (hold245(d, 1)) d->locked = 1; else e = ERROR_ACCESS_DENIED; }      /* 2: the program holds the disk (or the drive on it) already; a disk can be locked as on Windows NT, which has a file system for it, "raw" */
        break;
    case 0x0009001CUL: if (!d->locked) e = ERROR_NOT_LOCKED; else { if (d->locked == 1) hold245(d, 0); d->locked = 0; news245(d); } break;   /* FSCTL_UNLOCK_VOLUME */
    case 0x00090020UL: case 0x00070140UL:                                         /* FSCTL_DISMOUNT_VOLUME, IOCTL_DISK_UPDATE_PROPERTIES: nothing of it stays in the caches */
        if (d->kind == 2 && d->unit > 1 && !cd && ready245()) forget245(d->unit); else if (d->kind == 1) { news245(d); d->haslet = 0; }
        break;
    case 0x00090028UL: case 0x00070024UL:                                         /* FSCTL_IS_VOLUME_MOUNTED, IOCTL_DISK_IS_WRITABLE */
    case 0x002D4800UL: case 0x002D0800UL: case 0x00074800UL: break;                  /* IOCTL_STORAGE_CHECK_VERIFY, 2, IOCTL_DISK_CHECK_VERIFY */
    case 0x00074080UL: case 0x0007C084UL: case 0x0007C088UL:                         /* SMART_GET_VERSION, _SEND_DRIVE_COMMAND, _RCV_DRIVE_DATA */
        if (d->kind != 1) e = ERROR_INVALID_FUNCTION; else if (!smart245(d, code, in, ni, out, no, &len)) e = GetLastError();
        break;
    default: rexsh_trace("disk: a control code REX has no answer for here", "", code, (DWORD)d->kind); e = ERROR_INVALID_FUNCTION;
    }
    OUT245
    if (p) HeapFree(GetProcessHeap(), 0, p);
    if (ret) *ret = e ? 0 : len;
    SetLastError(e); *r = !e;
    return 1;
}
#endif
