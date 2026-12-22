/*
 * dxsh.h - RetroExtender DirectX: shader programs, taken apart
 * by ages2001
 */
#ifndef DXSH_H
#define DXSH_H
#include "dxd3d.h"

/* instructions (Direct3D's numbers) */
enum { SH_NOP, SH_MOV, SH_ADD, SH_SUB, SH_MAD, SH_MUL, SH_RCP, SH_RSQ, SH_DP3, SH_DP4, SH_MIN, SH_MAX, SH_SLT, SH_SGE, SH_EXP, SH_LOG, SH_LIT, SH_DST, SH_LRP, SH_FRC,
       SH_M4X4, SH_M4X3, SH_M3X4, SH_M3X3, SH_M3X2, SH_CALL, SH_CALLNZ, SH_LOOP, SH_RET, SH_ENDLOOP, SH_LABEL, SH_DCL, SH_POW, SH_CRS, SH_SGN, SH_ABS, SH_NRM, SH_SINCOS,
       SH_REP, SH_ENDREP, SH_IF, SH_IFC, SH_ELSE, SH_ENDIF, SH_BREAK, SH_BREAKC, SH_MOVA, SH_DEFB, SH_DEFI,
       SH_TEXCOORD = 64, SH_TEXKILL, SH_TEX, SH_TEXBEM, SH_TEXBEML, SH_TEXREG2AR, SH_TEXREG2GB, SH_TEXM3X2PAD, SH_TEXM3X2TEX, SH_TEXM3X3PAD, SH_TEXM3X3TEX, SH_TEXM3X3DIFF,
       SH_TEXM3X3SPEC, SH_TEXM3X3VSPEC, SH_EXPP, SH_LOGP, SH_CND, SH_DEF, SH_TEXREG2RGB, SH_TEXDP3TEX, SH_TEXM3X2DEPTH, SH_TEXDP3, SH_TEXM3X3, SH_TEXDEPTH, SH_CMP, SH_BEM,
       SH_DP2ADD, SH_DSX, SH_DSY, SH_TEXLDD, SH_SETP, SH_TEXLDL, SH_BREAKP, SH_PHASE = 0xFFFD, SH_COMMENT = 0xFFFE, SH_END = 0xFFFF };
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
