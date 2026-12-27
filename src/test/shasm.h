/* shasm.h - a small assembler for the shader tests: text to tokens, versions 1.0 to 3.0
 *     n = sh_asm("vs_1_1\n dcl_position v0\n m4x4 oPos, v0, c0\n", tokens);
 * One instruction a line; "+ " in front: co-issued.  On a mistake it prints the
 * line and returns 0.
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test) */
#ifndef SHASM_H
#define SHASM_H
#include <ctype.h>
typedef struct { const char *n; int op, nd, ns; } SAO;               /* ns -1: by version */
static const SAO sa_o[] = { { "nop", 0, 0, 0 }, { "mov", 1, 1, 1 }, { "add", 2, 1, 2 }, { "sub", 3, 1, 2 }, { "mad", 4, 1, 3 }, { "mul", 5, 1, 2 }, { "rcp", 6, 1, 1 }, { "rsq", 7, 1, 1 }, { "dp3", 8, 1, 2 }, { "dp4", 9, 1, 2 }, { "min", 10, 1, 2 }, { "max", 11, 1, 2 }, { "slt", 12, 1, 2 }, { "sge", 13, 1, 2 },
    { "exp", 14, 1, 1 }, { "log", 15, 1, 1 }, { "lit", 16, 1, 1 }, { "dst", 17, 1, 2 }, { "lrp", 18, 1, 3 }, { "frc", 19, 1, 1 }, { "m4x4", 20, 1, 2 }, { "m4x3", 21, 1, 2 }, { "m3x4", 22, 1, 2 }, { "m3x3", 23, 1, 2 }, { "m3x2", 24, 1, 2 }, { "call", 25, 0, 1 }, { "callnz", 26, 0, 2 }, { "loop", 27, 0, 2 }, { "ret", 28, 0, 0 }, { "endloop", 29, 0, 0 }, { "label", 30, 0, 1 },
    { "pow", 32, 1, 2 }, { "crs", 33, 1, 2 }, { "sgn", 34, 1, 3 }, { "abs", 35, 1, 1 }, { "nrm", 36, 1, 1 }, { "sincos", 37, 1, 3 }, { "rep", 38, 0, 1 }, { "endrep", 39, 0, 0 }, { "if", 40, 0, 1 }, { "else", 42, 0, 0 }, { "endif", 43, 0, 0 }, { "break", 44, 0, 0 }, { "mova", 46, 1, 1 },
    { "texcoord", 64, 1, 0 }, { "texcrd", 64, 1, 1 }, { "texkill", 65, 1, 0 }, { "tex", 66, 1, 0 }, { "texld", 66, 1, -1 }, { "texbem", 67, 1, 1 }, { "texbeml", 68, 1, 1 }, { "texreg2ar", 69, 1, 1 }, { "texreg2gb", 70, 1, 1 }, { "texm3x2pad", 71, 1, 1 }, { "texm3x2tex", 72, 1, 1 }, { "texm3x3pad", 73, 1, 1 }, { "texm3x3tex", 74, 1, 1 }, { "texm3x3spec", 76, 1, 2 },
    { "texm3x3vspec", 77, 1, 1 }, { "expp", 78, 1, 1 }, { "logp", 79, 1, 1 }, { "cnd", 80, 1, 3 }, { "texreg2rgb", 82, 1, 1 }, { "texdp3tex", 83, 1, 1 }, { "texm3x2depth", 84, 1, 1 }, { "texdp3", 85, 1, 1 }, { "texm3x3", 86, 1, 1 }, { "texdepth", 87, 1, 0 }, { "cmp", 88, 1, 3 }, { "bem", 89, 1, 2 }, { "dp2add", 90, 1, 3 }, { "dsx", 91, 1, 1 }, { "dsy", 92, 1, 1 }, { "texldd", 93, 1, 4 }, { "setp", 94, 1, 2 }, { "texldl", 95, 1, 2 }, { "breakp", 96, 0, 1 }, { "sincos3", 37, 1, 1 }, { "phase", 0xFFFD, 0, 0 } };
static const char *sa_p; static DWORD sa_v;
static void sa_sp(void) { while (*sa_p == ' ' || *sa_p == '\t' || *sa_p == ',') sa_p++; }
static int sa_word(char *o) { int n = 0; while (isalnum((unsigned char)*sa_p) || *sa_p == '_' || (*sa_p == '.' && n < 3)) { if (n < 39) o[n++] = *sa_p; sa_p++; } o[n] = 0; return n; }
static int sa_num(void) { int v = 0; while (isdigit((unsigned char)*sa_p)) v = v * 10 + *sa_p++ - '0'; return v; }
static int sa_comp(char c) { return c == 'x' || c == 'r' ? 0 : c == 'y' || c == 'g' ? 1 : c == 'z' || c == 'b' ? 2 : c == 'w' || c == 'a' ? 3 : -1; }
/* the register's bits, -1: none */
static long sa_reg(DWORD *rel)
{
    static const struct { const char *n; int t, i; } fix[] = { { "oPos", 4, 0 }, { "oFog", 4, 1 }, { "oPts", 4, 2 }, { "oDepth", 9, 0 }, { "aL", 15, 0 }, { "vPos", 17, 0 }, { "vFace", 17, 1 } }; static const char *const pre[] = { "oD", "oT", "oC", "o", "r", "v", "c", "a", "t", "s", "i", "b", "l", "p" }; static const int ty[] = { 5, 6, 8, 6, 0, 1, 2, 3, 3, 10, 7, 14, 18, 19 }; int i, t = -1, n = 0;
    for (i = 0; i < 7; i++) if (!strncmp(sa_p, fix[i].n, strlen(fix[i].n)) && !isalnum((unsigned char)sa_p[strlen(fix[i].n)])) { sa_p += strlen(fix[i].n); t = fix[i].t; n = fix[i].i; break; }
    if (t < 0) for (i = 0; i < 14; i++) { int k = (int)strlen(pre[i]); if (!strncmp(sa_p, pre[i], k) && (isdigit((unsigned char)sa_p[k]) || sa_p[k] == '[')) { sa_p += k; t = ty[i]; if (*sa_p == '[') { DWORD a = 0; sa_p++; sa_sp(); if (isdigit((unsigned char)*sa_p)) { n = sa_num(); sa_sp(); if (*sa_p == '+') sa_p++; sa_sp(); } a = (DWORD)sa_reg(NULL); i = 0; if (*sa_p == '.') { i = sa_comp(sa_p[1]); sa_p += 2; } if (rel) *rel = 0x80000000UL | a | (DWORD)i * 0x550000UL; sa_sp(); if (*sa_p == '+') { sa_p++; sa_sp(); n = sa_num(); } sa_sp(); if (*sa_p == ']') sa_p++; } else n = sa_num(); break; } }
    if (t < 0) return -1;
    return (long)((DWORD)n | ((DWORD)(t & 7) << 28) | ((DWORD)(t & 0x18) << 8));
}
static int sa_dst(DWORD *o, DWORD mod) { long r = sa_reg(NULL); DWORD m = 0; if (r == -1) return 0; if (*sa_p == '.') { sa_p++; while (sa_comp(*sa_p) >= 0) m |= 1UL << sa_comp(*sa_p++); } else m = 15; *o = 0x80000000UL | (DWORD)r | m << 16 | mod; return 1; }
static int sa_src(DWORD *o, int *n)
{
    static const struct { const char *s; int m, neg; } md[] = { { "_bias", 2, 3 }, { "_bx2", 4, 5 }, { "_x2", 7, 8 }, { "_dz", 9, 9 }, { "_dw", 10, 10 }, { "_abs", 11, 12 } }; int neg = 0, mod = 0, i, k = 0, sw[4]; DWORD rel = 0; long r;
    if (*sa_p == '-') { neg = 1; sa_p++; sa_sp(); } else if (*sa_p == '!') { mod = 13; sa_p++; } else if (*sa_p == '1' && sa_p[1] == '-') { mod = 6; sa_p += 2; } else if (*sa_p == '1' && sa_p[1] == ' ' && sa_p[2] == '-') { mod = 6; sa_p += 3; sa_sp(); }
    r = sa_reg(&rel); if (r == -1) return 0; if (neg) mod = 1;
    for (i = 0; i < 6; i++) if (!strncmp(sa_p, md[i].s, strlen(md[i].s)) && !isalnum((unsigned char)sa_p[strlen(md[i].s)])) { sa_p += strlen(md[i].s); mod = neg ? md[i].neg : md[i].m; break; }
    for (i = 0; i < 4; i++) sw[i] = i;
    if (*sa_p == '.') { sa_p++; while (k < 4 && sa_comp(*sa_p) >= 0) sw[k++] = sa_comp(*sa_p++); for (; k && k < 4; k++) sw[k] = sw[k - 1]; }
    o[(*n)++] = 0x80000000UL | (DWORD)r | (DWORD)mod << 24 | (DWORD)(sw[0] | sw[1] << 2 | sw[2] << 4 | sw[3] << 6) << 16 | (rel ? 0x2000 : 0);
    if (rel && (sa_v & 0xFFFF) >= 0x200) { o[*n] = rel; if (!(rel & 0xFF0000UL) && (rel >> 28 & 7) == 7) o[*n] |= 0xE40000UL; (*n)++; }
    return 1;
}
static int sh_asm(const char *text, DWORD *o)
{
    int n = 0, line = 0, i, proj = 0; char w[40]; DWORD pred[4]; const char *s = text; static const struct { const char *s; DWORD v; } us[] = { { "position", 0 }, { "blendweight", 1 }, { "blendindices", 2 }, { "normal", 3 }, { "psize", 4 }, { "texcoord", 5 }, { "color", 10 } }, tt[] = { { "_2d", 2 }, { "_cube", 3 }, { "_volume", 4 } };
    while (*s) {
        const char *b = s; int at, co = 0, k; DWORD spec = 0, mod = 0; float v;
        line++; while (*s && *s != '\n') s++;
        if (*s) s++;
        sa_p = b; sa_sp(); if (*sa_p == '\n' || !*sa_p || *sa_p == ';') continue;
        if (*sa_p == '+') { co = 1; sa_p++; sa_sp(); }
        sa_word(w); proj = 0; if (!strcmp(w, "texldp")) { proj = 1; w[5] = 0; } else if (!strcmp(w, "texldb")) { proj = 2; w[5] = 0; }
        if (!strncmp(w, "vs", 2) || !strncmp(w, "ps", 2)) { o[n++] = sa_v = (w[0] == 'v' ? 0xFFFE0000UL : 0xFFFF0000UL) | (DWORD)(w[3] - '0') << 8 | (DWORD)(w[5] == 'x' ? 1 : w[5] - '0'); continue; }
        if (!n) goto wrong;
        at = n++; pred[0] = 0; if (!w[0] && *sa_p == '(') { int k0 = 0; sa_p++; if (!sa_src(pred + 1, &k0)) goto wrong; if (*sa_p == ')') sa_p++; sa_sp(); sa_word(w); pred[0] = 1; }            /* (p0.x) add ... */
        if (!strncmp(w, "dcl", 3)) {
            DWORD sem = 0x80000000UL; for (i = 0; i < 3; i++) if (!strcmp(w + 3, tt[i].s)) sem |= tt[i].v << 27;
            for (i = 0; i < 7; i++) if (w[3] == '_' && !strncmp(w + 4, us[i].s, strlen(us[i].s))) { const char *d = w + 4 + strlen(us[i].s); if (!*d || isdigit((unsigned char)*d)) sem |= us[i].v | (DWORD)atoi(d) << 16; }
            o[n++] = sem; sa_sp(); if (!sa_dst(&o[n++], 0)) goto wrong; o[at] = 31;
        } else if (!strcmp(w, "def") || !strcmp(w, "defi") || !strcmp(w, "defb")) {
            sa_sp(); if (!sa_dst(&o[n++], 0)) goto wrong; o[at] = !w[3] ? 81 : w[3] == 'i' ? 48 : 47;
            for (k = 0; k < (w[3] == 'b' ? 1 : 4); k++) { char *q; sa_sp(); if (!strncmp(sa_p, "true", 4)) { o[n++] = 1; sa_p += 4; continue; } if (!strncmp(sa_p, "false", 5)) { o[n++] = 0; sa_p += 5; continue; } v = (float)strtod(sa_p, &q); if (q == sa_p) goto wrong; sa_p = q; if (w[3] == 'i') o[n++] = (DWORD)(int)v; else memcpy(&o[n++], &v, 4); }
        } else {
            static const struct { const char *s; DWORD m, c; } sx[] = { { "_sat", 0x100000UL, 0 }, { "_pp", 0x200000UL, 0 }, { "_x2", 0x1000000UL, 0 }, { "_x4", 0x2000000UL, 0 }, { "_x8", 0x3000000UL, 0 }, { "_d2", 0xF000000UL, 0 }, { "_d4", 0xE000000UL, 0 }, { "_d8", 0xD000000UL, 0 }, { "_gt", 0, 1 }, { "_eq", 0, 2 }, { "_ge", 0, 3 }, { "_lt", 0, 4 }, { "_ne", 0, 5 }, { "_le", 0, 6 } }; char *u; int ns, op; const SAO *a = NULL;
            for (;;) { int hit = 0; for (i = 0; i < 14; i++) { k = (int)strlen(w) - (int)strlen(sx[i].s); if (k > 0 && !strcmp(w + k, sx[i].s)) { mod |= sx[i].m; spec |= sx[i].c; w[k] = 0; hit = 1; } } if (!hit) break; }
            (void)u; for (i = 0; i < (int)(sizeof sa_o / sizeof sa_o[0]); i++) if (!strcmp(w, sa_o[i].n)) a = &sa_o[i];
            if (!a) goto wrong;
            op = a->op; ns = a->ns < 0 ? (sa_v & 0xFFFF) >= 0x200 ? 2 : 1 : a->ns; if (spec) { if (op == 40) { op = 41; ns = 2; } else if (op == 44) { op = 45; ns = 2; } }
            sa_sp(); if (a->nd && !sa_dst(&o[n++], mod)) goto wrong; if (pred[0]) o[n++] = pred[1];
            for (k = 0; k < ns; k++) { sa_sp(); if (*sa_p == '\n' || !*sa_p) { if (op == 34 || op == 37) break; goto wrong; } if (!sa_src(o, &n)) goto wrong; }
            o[at] = (DWORD)op | spec << 16 | (co ? 0x40000000UL : 0) | (pred[0] ? 0x10000000UL : 0); if (op == 66 && proj) o[at] |= (DWORD)proj << 16;
        }
        if ((sa_v & 0xFFFF) >= 0x200) o[at] |= (DWORD)(n - at - 1) << 24;
        sa_sp(); if (*sa_p && *sa_p != '\n' && *sa_p != ';' && *sa_p != '/') goto wrong;
        continue;
    wrong: printf("shader line %d, at \"%.30s\"\n", line, sa_p); return 0;
    }
    o[n++] = 0xFFFF; return n;
}
#endif
