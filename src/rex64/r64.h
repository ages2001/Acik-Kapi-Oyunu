/*
 * RetroExtender - REX64.EXE: runs x64 programs on 32-bit Windows.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#ifndef R64_H
#define R64_H
#include "r64cpu.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

typedef struct API { const char *name, *sig; void (*sys)(CPU *c); void *proc; int dll; char ret, num; u8 chk; } API;
extern API r64_api[]; extern const int r64_napi; extern const char *const r64_dlls[]; extern const u32 r64_build;

/* one thread of the program */
typedef struct THR {
    CPU *c; struct THR *next; u32 tid; HANDLE event;            /* event: WaitOnAddress */
    u32 teb;                                                    /* the 64-bit thread block (below 4 GB) */
    u32 stk, stklim, stktop, stk0;                                   /* reserved from, committed from, end */
    u32 depth;                                                  /* calls from Windows back into the program */
    struct FRAME *frame;
    u64 start, param; u32 tlsn; int foreign; u32 calls;
    u32 codeout;                                                /* it may make code where the process may not (r64mit.c) */
    u32 ctx;                                                    /* RUNCTX of the driver */
    struct HF *hooks; u32 ncw;                                   /* ncw: the window whose frame the program paints now (WM_NCPAINT ... in its procedure) */
    const API *api;                                             /* the call being done (trace, faults) */
} THR;
typedef struct FRAME { struct FRAME *up; u64 rsp; void *jb[5]; } FRAME;

/* one module */
typedef struct MOD {
    struct MOD *next; WCHAR path[MAX_PATH]; char name[64];      /* name: upper case, with .DLL */
    u64 base; u32 host, size; u64 entry; int refs, own, inited, tlsidx, nothread, shared; u32 res32, tlsdir; u32 ldr; int data;      /* data: opened for its resources only */
} MOD;
extern MOD *r64_mods, *r64_main;
extern THR *r64_thrs; extern CRITICAL_SECTION r64_cs;
extern int r64_trace; extern char r64_dir[]; extern u32 r64_peb; extern u32 r64_retstub;

/* a range above 4 GB that was only reserved, larger than this process can have: every MB of it becomes a window when something in it is committed */
typedef struct BIG { struct BIG *next; u64 lo, hi; } BIG;
extern BIG *r64_bigs; BIG *big_of(u64 v);

THR *thr_cur(void);
u64  guest_call(u64 fn, int n, const u64 *a);                   /* the program's function, from Windows' side */
u64  gcall(u64 fn, u64 a, u64 b, u64 c, u64 d);
u64  call32(void *fn, const u32 *a, u32 n);
void generic(CPU *c, API *a);
u32  h32(u64 v);                                                /* program's pointer or number -> 32 bits */
u64  g64(u32 p);                                                /* our pointer -> what the program knows it as */
void raise64(CPU *c, u32 code, u32 flags, u32 n, u64 i0, u64 i1);
void trace(const char *f, ...);
void die(const char *f, ...); int no_memory(const char *what); void trace_after(void);
int  add_window(u64 lo, u32 size, u32 host);

MOD *mod_load(const WCHAR *name, const WCHAR *from, int *err); extern char ldr_why[];
MOD *mod_find(const char *name);
MOD *mod_byaddr(u64 a);
u64  mod_proc(MOD *m, const char *name, u32 ord, int depth);
void mod_thread(int reason);
void mod_tls(THR *t, MOD *m);
u32  mod_h32(u64 h);                                            /* module handle the 32-bit functions understand */
u64  mod_h64(u32 h);
void peb_modules(void);

void *xalloc(u32 n); void xfree(void *p);
void xcpy(void *d, const void *s, u32 n); void xset(void *d, int v, u32 n); int xcmp(const void *a, const void *b, u32 n);
u32 xlen(const char *s); int xicmp(const char *a, const char *b); u32 wlen(const WCHAR *s); void wcat(WCHAR *d, const WCHAR *s); void w2a(char *d, const WCHAR *s, u32 n);
int xfmt(char *d, u32 n, const char *f, __builtin_va_list v); int fmt(char *d, u32 n, const char *f, ...);

u64 g64s(u32 v); u32 cb_make(u64 fn, int n); u64 cb_orig(u32 p); u32 wnd_call(u64 fn, u32 *a); int api_there(API *a); u32 hook_call(u64 fn, int id, u32 *a); u32 proc32(u64 fn); u64 proc64(u32 p);
void str_size(const char *f, u32 *s64_, u32 *s32_); void str_to32(const char *f, const u8 *s, u8 *d); void str_to64(const char *f, const u8 *s, u8 *d);
u32 sd32(u64 a);
/* r64mit.c: protections of the process; r64il.c: levels of integrity */
#define IL_LOW 0x1000u
#define IL_MEDIUM 0x2000u
#define W16_(p) (*(const u16*)(p))
#define W32_(p) (*(const u32*)(p))
#define ERROR_INVALID_IMAGE_HASH_ 577
extern u32 r64_mit_on; extern volatile u32 *const r64_alone; extern int r64_nx; int shr_runs(u32 a); extern volatile u32 r64_ui; void mit_ui(void); int shr_ui(HANDLE child, u32 f); extern u32 r64_seed; extern volatile u32 r64_aslr; u32 mit_moved(const u8 *hd); void mit_start(void); int mit_words(const u64 *w, int n, u32 *out); int mit_newcode(u32 prot); int mit_tocode(u32 at, u32 n, u32 prot); int mit_font(const WCHAR *w); int mit_image(const WCHAR *path, const u8 *hd); int mit_sys32(void); int mit_ktm(void); int mit_fsctl(u32 code); void mit_heap(const void *p); int mit_call(CPU *c, API *a); void mit_after(CPU *c, API *a, u64 h);
extern volatile u32 r64_il, r64_mit[]; int tok_mine(HANDLE t); int tok_isgone(HANDLE t); void tok_gone(HANDLE t); u32 il_self(void); void il_start(void); u32 il_token(HANDLE t); void il_made(HANDLE from, HANDLE t); int il_set(HANDLE t, const u8 *sid); u32 il_descr(u32 sd, u32 *d); u32 il_file(const WCHAR *p); int il_low(void); int il_path(const WCHAR *p, u32 access); int il_opened(HANDLE h, u32 access, u32 bits, const char *what); int il_newfile(const WCHAR *p); int il_before(CPU *c, API *a, u32 *was); void il_after(CPU *c, API *a, u32 was);
int shr_mit_of(HANDLE h, u32 *out); u32 shr_il_of(HANDLE h); void shr_rules(HANDLE child, u32 il, const u32 *mit);
/* r64shr.c: images in common */
u32 shr_find(const WCHAR *path, HANDLE f, const u8 *hd, u32 size); u32 shr_new(void **at, u32 size); int shr_done(u32 sec, u32 base, u32 size, const WCHAR *path, HANDLE f, const u8 *hd); void shr_drop(u32 sec, u32 base);
BOOL shr_protect(void *at, u32 n, u32 pr, DWORD *was); int shr_writable(void *at, u32 n); void shr_give(HANDLE child); void shr_take(void); void shr_start(u32 peb); int shr_until(HANDLE process, HANDLE thread, HANDLE tok); void shr_with(HANDLE process); int shr_alone(void); int shr_nochild(HANDLE process); void sbx_nochild(void); void sys_VirtualAlloc(CPU *c); void sys_VirtualFree(CPU *c); u64 shr_peb(HANDLE process); BOOL shr_protect_in(HANDLE h, void *at, u32 n, u32 pr, DWORD *was); BOOL shr_write(HANDLE h, u32 at, const void *s, u32 n, u32 *done);
u32 pkey(u64 k); void job_closing(HANDLE h); int job_kills(HANDLE h); void drv_forget(u32 host, u32 n);
u32 r64_ver(void); void mod_gone9(void); void *r64_high(u32 size, u32 type, u32 prot); void *r64_io(const char *n, void *own); void r64_fresh(const char *f); extern int r64_direct; int drv_start(void); int drv_service(int what); int long_mode(void); extern char r64_rex[]; HMODULE r64_lib(const char *name), r64_rexlib(const char *name); int drv_run(CPU *c); void drv_stats(void); void drv_gone(u32 a); int drv_marked(u32 a);
int r64_lacks(const char *dll, const char *fn); void lasterr(u32 e); void *k32(const char *n); WCHAR *env_block(void); void wa_start(void); void big_start(void); void ov_sweep(void); OVERLAPPED *ov_begin(u64 at, u32 h); void ov_end(OVERLAPPED *p, BOOL ok); u64 ov_orig(OVERLAPPED *p);

HMODULE r64_shim(void); void *own_proc(HMODULE h, const char *n); extern int r64_host; int priv_fast(CPU *c); HANDLE dev_open(const WCHAR *name, u32 acc, u32 share, u32 flags, u32 *err); int dev_ioctl(CPU *c); int pass_ioctl(CPU *c); int dev_rw(CPU *c, int write); void dev_dup(HANDLE from, HANDLE to, u32 opt); int dev_of(HANDLE h);

/* the arguments of a call of the 64-bit DLLs */
static inline u64 ARG(CPU *c, int i)
{
    switch (i) { case 0: return c->r[RCX]; case 1: return c->r[RDX]; case 2: return c->r[R8]; case 3: return c->r[R9]; default: return *(u64*)((u32)c->r[RSP] + 8 + 8 * i); }
}
#define A32(i) h32(ARG(c, i))
#define PA(t, i) ((t*)h32(ARG(c, i)))
#define RET(v) (c->r[RAX] = (u64)(v))
#define RETS(v) (c->r[RAX] = (u64)(s64)(s32)(v))
#define SYS(n) void sys_##n(CPU *c)
#define TEB64(t, off, type) (*(type*)((t)->teb + (off)))
#include "r64sysd.h"                                            /* all SYS functions: made by tools/mk64.py */
#endif
