/*
 * RetroExtender - the protections of single processes ("mitigation
 * policies", Windows 8 to 11): what they are called, how a program asks for
 * them, what is remembered.  Used by REX64.EXE for x64 programs and meant for
 * REXSHIM.DLL as well.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * There are two ways to ask: 64-bit words with four bits for each protection,
 * handed over with a new process (rexmit_attr), and one structure of flags
 * for each kind (rexmit_set).  Both end in the same flags.  A caller says
 * which flags it enforces (rexmit_can); everything else is refused, and
 * what is asked for is answered with what is in force, nothing else.
 */
#ifndef REXMITIG_H
#define REXMITIG_H
enum { MP_DEP, MP_ASLR, MP_CODE, MP_HANDLE, MP_SYSCALL, MP_MASK, MP_EXTPOINT, MP_CFG, MP_SIGNED, MP_FONT, MP_IMAGE, MP_FILTER, MP_PAYLOAD, MP_CHILD, MP_SIDECH, MP_SHADOW, MP_REDIR, MP_NUM };
/* flags of the structures (PROCESS_MITIGATION_..._POLICY) */
#define MF_DEP_ON 1u
#define MF_DEP_NOATL 2u
#define MF_ASLR_BOTTOMUP 1u
#define MF_ASLR_FORCE 2u
#define MF_ASLR_HIGH 4u
#define MF_ASLR_NOSTRIPPED 8u
#define MF_CODE_NONE 1u
#define MF_CODE_THREADS 2u              /* a thread may take itself out */
#define MF_HANDLE_RAISE 1u
#define MF_HANDLE_FOREVER 2u
#define MF_SYS_NOWIN32K 1u
#define MF_SYS_NOFSCTL 4u
#define MF_EXT_NONE 1u
#define MF_CFG_ON 1u
#define MF_SIGNED_MS 1u
#define MF_FONT_SYSTEM 1u
#define MF_IMG_NOREMOTE 1u
#define MF_IMG_NOLOW 2u
#define MF_IMG_SYS32 4u
#define MF_CHILD_NONE 1u
/* not of these structures: they belong to a process from its start.  Kept behind the others */
#define MP_START MP_NUM
#define MF_START_HEAPEND 1u             /* a damaged heap ends the program */
#define MF_START_SEHOP 2u               /* chains of handlers are checked: x64 code has none */
#define MF_START_NOKTM 4u               /* no transactions (component filter) */
typedef struct { unsigned int f[MP_NUM + 1]; } REXMIT;

/* the four bits at a place, what they mean when they are 1 (on) and 3 */
static const struct { unsigned char word, at, kind; unsigned int on, three; } rexmit_bits[] = {
    { 0, 8, MP_ASLR, MF_ASLR_FORCE, MF_ASLR_FORCE | MF_ASLR_NOSTRIPPED }, { 0, 12, MP_START, MF_START_HEAPEND, 0 }, { 0, 16, MP_ASLR, MF_ASLR_BOTTOMUP, 0 }, { 0, 20, MP_ASLR, MF_ASLR_HIGH, 0 },
    { 0, 24, MP_HANDLE, MF_HANDLE_RAISE | MF_HANDLE_FOREVER, 0 }, { 0, 28, MP_SYSCALL, MF_SYS_NOWIN32K, 0 }, { 0, 32, MP_EXTPOINT, MF_EXT_NONE, 0 }, { 0, 36, MP_CODE, MF_CODE_NONE, MF_CODE_NONE | MF_CODE_THREADS },
    { 0, 40, MP_CFG, MF_CFG_ON, 0 }, { 0, 44, MP_SIGNED, MF_SIGNED_MS, 0 }, { 0, 48, MP_FONT, MF_FONT_SYSTEM, 0 }, { 0, 52, MP_IMAGE, MF_IMG_NOREMOTE, 0 }, { 0, 56, MP_IMAGE, MF_IMG_NOLOW, 0 }, { 0, 60, MP_IMAGE, MF_IMG_SYS32, 0 },
    { 1, 56, MP_SYSCALL, MF_SYS_NOFSCTL, 0 },
};
#define REXMIT_NBITS (sizeof rexmit_bits / sizeof *rexmit_bits)
/* words given with a new process -> flags.  can: what the caller enforces.  0: taken; else the protection that is not (1 + its place, 100 + for the second word) */
static int rexmit_attr(const unsigned long long *w, int words, const REXMIT *can, REXMIT *out)
{
    unsigned long long left[2]; unsigned int i; int k; left[0] = w[0]; left[1] = words > 1 ? w[1] : 0;
    if (left[0] & 1) { if (!(can->f[MP_DEP] & 1)) return 1; out->f[MP_DEP] |= MF_DEP_ON; } if (left[0] & 2) out->f[MP_DEP] |= MF_DEP_NOATL; if (left[0] & 4) { if (!(can->f[MP_START] & MF_START_SEHOP)) return 3; out->f[MP_START] |= MF_START_SEHOP; } left[0] &= ~0xffull;
    for (i = 0; i < REXMIT_NBITS; i++) {
        unsigned int v = (unsigned int)(left[rexmit_bits[i].word] >> rexmit_bits[i].at) & 15, f = v == 1 ? rexmit_bits[i].on : v == 3 ? rexmit_bits[i].three : 0;
        left[rexmit_bits[i].word] &= ~(15ull << rexmit_bits[i].at); if (!v || v == 2) continue;      /* 2: always off */
        if (!f || (can->f[rexmit_bits[i].kind] & f) != f) return 1 + rexmit_bits[i].at + 100 * rexmit_bits[i].word; out->f[rexmit_bits[i].kind] |= f;
    }
    for (k = 0; k < 2; k++) for (i = 0; i < 64; i += 4) { unsigned int v = (unsigned int)(left[k] >> i) & 15; if (v && v != 2) return 1 + (int)i + 100 * k; }
    return 0;
}
/* the mask that says which words mean something here (ProcessMitigationOptionsMask) */
static void rexmit_mask(const REXMIT *can, unsigned long long *w)
{
    unsigned int i; w[0] = (can->f[MP_DEP] & 1 ? 3 : 0) | (can->f[MP_START] & MF_START_SEHOP ? 4 : 0); w[1] = 0;
    for (i = 0; i < REXMIT_NBITS; i++) if ((can->f[rexmit_bits[i].kind] & rexmit_bits[i].on) == rexmit_bits[i].on) w[rexmit_bits[i].word] |= 3ull << rexmit_bits[i].at;
}
/* the process sets one kind for itself: only ever stricter.  0: done, else the error: 87 (no such, or not enforced here), 5 (would take something back) */
static int rexmit_set(REXMIT *now, const REXMIT *can, unsigned int kind, unsigned int f)
{
    if (kind >= MP_NUM || kind == MP_MASK) return 87;
    if (f & ~can->f[kind]) return 87;
    if (now->f[kind] & ~f) return 5;
    now->f[kind] |= f; return 0;
}
#endif
