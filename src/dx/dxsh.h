/*
 * dxsh.h - RetroExtender DirectX: shader programs, taken apart
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#ifndef DXSH_H
#define DXSH_H
#include "dxd3d.h"

#include "dxshops.h"
/* registers */
enum { SR_TEMP, SR_INPUT, SR_CONST, SR_ADDR, SR_RAST, SR_ATTR, SR_TEXOUT, SR_CONSTI, SR_COLOROUT, SR_DEPTHOUT, SR_SAMPLER, SR_CONST2, SR_CONST3, SR_CONST4, SR_CONSTB, SR_LOOP, SR_TEMP16, SR_MISC, SR_LABEL, SR_PRED };
#define SR_TEXTURE SR_ADDR                       /* t# in a pixel shader */
typedef struct {
    BYTE type, mask, mod, shift;                 /* mask: written, or (source) unused; mod: result or source modifier; shift: result, signed */
    BYTE sw[4], rel, reltype, relnum, relsw;     /* which component goes where; rel: number + a register */
    WORD num;
} SHREG;
typedef struct {
    WORD op; BYTE spec, co, pred, nd, ns; int len;               /* len: DWORDs with everything */
    SHREG d, s[4], p; DWORD sem; union { float f[4]; int i[4]; } def;           /* p: the predicate; sem: a declaration's semantic */
} SHI;
#define SH_VS(v) ((v) >> 16 == 0xFFFEUL)
#define SH_VER(v) ((v) & 0xFFFF)                 /* 0x101, 0x200 ... */
int  rx_sh_ins(DWORD ver, const DWORD *t, int n, SHI *o);     /* one instruction from t, n DWORDs are there; its length, 0: not one of this version */
const char *rx_sh_name(DWORD ver, int op);

/* dxvs.c */
void *rx_vs_make(const DWORD *fn, int n, int nine); void rx_vs_free(void *p);
void rx_vs_begin(RXDEV *d, void *p, signed char *reg); float *rx_vs_input(int reg); void rx_vs_run(RXV *o, float *psize);

/* dxps.c */
void *rx_ps_make(const DWORD *fn, int n); void rx_ps_begin(const void *p, const float (*pc)[4]);
const DWORD *rx_ps_run(RXRS *r, const void *p, const DWORD *dif, const DWORD *spc, int n, BYTE *kill, int *killed);
int  rx_ps_needs(const void *p, const BYTE **look, const BYTE **set, const BYTE **proj, const BYTE **raw);

/* ---- checking ------------------------------------------------------------ */
typedef void (*SHSAY)(void *who, int id, const char *text);
typedef struct {
    DWORD ver; SHSAY say; void *who; int errors, count, tex, phase, depth, ended;            /* count: arithmetic instructions, tex: texture instructions */
    BYTE in[16], tmp[32], tx[8], out[3][16], addr; WORD smp; DWORD defs[8];                   /* components declared or written so far */
} SHCHECK;
int  rx_sh_begin(SHCHECK *c, DWORD ver, SHSAY say, void *who);       /* 0: no version that exists */
void rx_sh_check(SHCHECK *c, const DWORD *t, int n);                 /* one instruction */
void rx_sh_finish(SHCHECK *c);
/* message numbers.  The first ones are Windows' own as far as they are known
 * (measured there by Wine's tests); the others are this library's. */
enum { SHE_BEGIN = 0xEB, SHE_NOVERSION = 0xEF, SHE_FAILED = 0xF0, SHE_DCLREG = 0x12C, SHE_UNDECLARED = 0x167, SHE_VERSION = 0x2000, SHE_OP, SHE_LENGTH, SHE_DSTTYPE, SHE_SRCTYPE, SHE_NUMBER, SHE_MASK, SHE_MOD, SHE_UNSET, SHE_COUNT, SHE_NOPOS, SHE_AFTEREND, SHE_FLOW, SHE_NOEND };
#endif
