/* vshtest.c - shaders without a picture: IDirect3DShaderValidator9
 *     VSHTEST.EXE OUT [DLL]
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test) */
#include "rxt.h"
typedef struct VAL VAL;
typedef HRESULT (WINAPI *VCB)(const char *file, int line, DWORD x, DWORD id, const char *text, void *ctx);
typedef struct { HRESULT (WINAPI *QI)(VAL *, const GUID *, void **); ULONG (WINAPI *AddRef)(VAL *); ULONG (WINAPI *Release)(VAL *); HRESULT (WINAPI *Begin)(VAL *, VCB, void *, DWORD); HRESULT (WINAPI *Instruction)(VAL *, const char *, int, const DWORD *, UINT); HRESULT (WINAPI *End)(VAL *); } VALV;
struct VAL { const VALV *v; };
typedef struct { int n, line[8]; DWORD id[8]; const char *file[8]; char text[8][200]; } SEEN;
static HRESULT WINAPI seen(const char *file, int line, DWORD x, DWORD id, const char *text, void *ctx)
{
    SEEN *s = (SEEN *)ctx; (void)x; if (!s || s->n >= 8) return S_OK;
    s->file[s->n] = file; s->line[s->n] = line; s->id[s->n] = id; strncpy(s->text[s->n], text ? text : "(null)", 199); s->n++; return S_OK;
}
static VAL *(WINAPI *mk)(void);
/* instructions as "n tokens" lines: a 0 ends the program */
#define VS11 0xFFFE0101UL
#define END 0x0000FFFFUL
#define DCLPOS 0x1F, 0x80000000UL, 0x900F0000UL
static const DWORD g_vs[] = { 1, VS11, 3, DCLPOS, 4, 9, 0xC0010000UL, 0x90E40000UL, 0xA0E40000UL, 4, 9, 0xC0020000UL, 0x90E40000UL, 0xA0E40001UL, 4, 9, 0xC0040000UL, 0x90E40000UL, 0xA0E40002UL, 4, 9, 0xC0080000UL, 0x90E40000UL, 0xA0E40003UL, 1, END, 0 };
static HRESULT feed(VAL *v, const DWORD *p, SEEN *s, int *at)                /* Begin, all of p, End */
{
    HRESULT h = v->v->Begin(v, seen, s, 0); int k = 0; *at = -1; if (h != S_OK) return h;
    while (*p) { int n = s->n; h = v->v->Instruction(v, "shader.asm", ++k, p + 1, (UINT)*p); if (h != S_OK) return h; if (s->n > n && *at < 0) *at = k; p += *p + 1; }
    return v->v->End(v);
}
typedef struct { const char *what; HRESULT h; DWORD id; int line; const DWORD *p; } CASE;
/* version 1.1 vertex shaders */
static const DWORD g_m44[] = { 1, VS11, 3, DCLPOS, 4, 20, 0xC00F0000UL, 0x90E40000UL, 0xA0E40000UL, 1, END, 0 };                     /* m4x4 oPos, v0, c0 */
static const DWORD g_rel[] = { 1, VS11, 3, DCLPOS, 3, 1, 0xB0010000UL, 0x90000000UL, 4, 20, 0xC00F0000UL, 0x90E40000UL, 0xA0E42004UL, 1, END, 0 };         /* mov a0.x, v0.x; m4x4 oPos, v0, c[a0.x + 4] */
static const DWORD g_nopos[] = { 1, VS11, 3, DCLPOS, 3, 1, 0xD00F0000UL, 0x90E40000UL, 1, END, 0 };                                  /* only oD0 */
static const DWORD g_unset[] = { 1, VS11, 3, DCLPOS, 3, 1, 0xC00F0000UL, 0x80E40001UL, 1, END, 0 };                                  /* mov oPos, r1 */
static const DWORD g_c96[] = { 1, VS11, 3, DCLPOS, 4, 5, 0xC00F0000UL, 0x90E40000UL, 0xA0E40060UL, 1, END, 0 };                      /* mul oPos, v0, c96 */
static const DWORD g_undecl[] = { 1, VS11, 3, DCLPOS, 3, 1, 0xC00F0000UL, 0x90E40001UL, 1, END, 0 };                                 /* mov oPos, v1 */
static const DWORD g_pow11[] = { 1, VS11, 3, DCLPOS, 4, 32, 0xC00F0000UL, 0x90000000UL, 0xA0000000UL, 1, END, 0 };                   /* pow is new in 2.0 */
static const DWORD g_short[] = { 1, VS11, 3, DCLPOS, 3, 9, 0xC0010000UL, 0x90E40000UL, 1, END, 0 };                                  /* dp4 with one source */
static const DWORD g_noend[] = { 1, VS11, 3, DCLPOS, 3, 1, 0xC00F0000UL, 0x90E40000UL, 0 };
/* 2.0: lengths in the token */
static const DWORD g_vs2[] = { 1, 0xFFFE0200UL, 3, 0x0200001FUL, 0x80000000UL, 0x900F0000UL, 4, 0x03000020UL, 0x80010000UL, 0x90000000UL, 0xA0000000UL, 4, 0x03000005UL, 0xC00F0000UL, 0x90E40000UL, 0x80000000UL, 1, END, 0 };
static const DWORD g_vs2len[] = { 1, 0xFFFE0200UL, 3, 0x0200001FUL, 0x80000000UL, 0x900F0000UL, 3, 0x03000001UL, 0xC00F0000UL, 0x90E40000UL, 1, END, 0 };    /* mov says 3, has 2 */
/* pixel shaders */
static const DWORD g_ps11[] = { 1, 0xFFFF0101UL, 2, 0x42, 0xB00F0000UL, 4, 5, 0x800F0000UL, 0xB0E40000UL, 0x90E40000UL, 1, END, 0 };                        /* tex t0; mul r0, t0, v0 */
static const DWORD g_ps11t[] = { 1, 0xFFFF0101UL, 4, 5, 0x800F0000UL, 0xB0E40000UL, 0x90E40000UL, 1, END, 0 };                                              /* t0 without tex */
static const DWORD g_ps11r[] = { 1, 0xFFFF0101UL, 3, 1, 0x800F0002UL, 0x90E40000UL, 1, END, 0 };                                                             /* r2 in 1.1 */
static const DWORD g_ps14[] = { 1, 0xFFFF0104UL, 3, 0x42, 0x800F0000UL, 0xB0E40000UL, 1, 0xFFFDUL, 4, 5, 0x800F0000UL, 0x80E40000UL, 0x90E40000UL, 1, END, 0 };  /* texld r0, t0; phase; mul r0, r0, v0 - r0.a is gone after phase */
static const DWORD g_ps14b[] = { 1, 0xFFFF0104UL, 1, 0xFFFDUL, 3, 0x42, 0x800F0000UL, 0xB0E40000UL, 4, 5, 0x800F0000UL, 0x80E40000UL, 0x90E40000UL, 1, END, 0 };
static const DWORD g_ps20[] = { 1, 0xFFFF0200UL, 3, 0x0200001FUL, 0x80000005UL, 0xB0030000UL, 3, 0x0200001FUL, 0x90000000UL, 0xA00F0800UL, 4, 0x03000042UL, 0x800F0000UL, 0xB0E40000UL, 0xA0E40800UL, 3, 0x02000001UL, 0x800F0800UL, 0x80E40000UL, 1, END, 0 };
static const DWORD g_ps20s[] = { 1, 0xFFFF0200UL, 3, 0x0200001FUL, 0x80000005UL, 0xB0030000UL, 4, 0x03000042UL, 0x800F0000UL, 0xB0E40000UL, 0xA0E40800UL, 3, 0x02000001UL, 0x800F0800UL, 0x80E40000UL, 1, END, 0 };         /* s0 not declared */
static const DWORD g_ver[] = { 1, 0xFFFE0400UL, 1, END, 0 };
static const DWORD g_com[] = { 1, 0xFFFF0101UL, 3, 0x0002FFFEUL, 0x12345678UL, 0xFFFFFFFFUL, 3, 1, 0x800F0000UL, 0x90E40000UL, 1, END, 0 };                 /* a comment inside */
static const CASE g_c[] = {
    { "vs_1_1 with dp4", S_OK, 0, 0, g_vs }, { "m4x4", S_OK, 0, 0, g_m44 }, { "c[a0.x + 4]", S_OK, 0, 0, g_rel }, { "no oPos", E_FAIL, 1, -1, g_nopos }, { "r1 never written", E_FAIL, 1, 3, g_unset }, { "c96 in 1.1", E_FAIL, 1, 3, g_c96 },
    { "v1 not declared", E_FAIL, 0x167, 3, g_undecl }, { "pow in 1.1", E_FAIL, 1, 3, g_pow11 }, { "dp4 with one source", E_FAIL, 1, 3, g_short }, { "no end mark", E_FAIL, 1, -1, g_noend },
    { "vs_2_0", S_OK, 0, 0, g_vs2 }, { "wrong length in vs_2_0", E_FAIL, 1, 3, g_vs2len }, { "ps_1_1", S_OK, 0, 0, g_ps11 }, { "t0 without tex", E_FAIL, 1, 2, g_ps11t }, { "r2 in ps_1_1", E_FAIL, 1, 2, g_ps11r },
    { "r0.a after phase", E_FAIL, 1, 4, g_ps14 }, { "ps_1_4", S_OK, 0, 0, g_ps14b }, { "ps_2_0", S_OK, 0, 0, g_ps20 }, { "s0 not declared", E_FAIL, 0x167, 3, g_ps20s }, { "version 4.0", E_FAIL, 1, 1, g_ver }, { "a comment", S_OK, 0, 0, g_com } };
int main(int argc, char **argv)
{
    VAL *v; SEEN s; HRESULT h; int i, at; static const DWORD ps3[] = { 1, 0xFFFF0300UL, 0 }; const DWORD e = END, dcl9[] = { 0x0200001FUL, 0x80090005UL, 0x902F0009UL }, dcl10[] = { 0x0200001FUL, 0x80090005UL, 0x902F000AUL }, mov10[] = { 0x02000001UL, 0x80220002UL, 0x90FF000AUL };
    if (t_begin(argc, argv)) return 2; if (!t_dll) t_dll = LoadLibraryA("d3d9.dll"); mk = t_dll ? (VAL *(WINAPI *)(void))GetProcAddress(t_dll, "Direct3DShaderValidatorCreate9") : NULL;
    if (!OK1(mk != NULL, "no Direct3DShaderValidatorCreate9")) return t_end("VSHTEST");
    v = mk(); if (!OK1(v != NULL, "no validator")) return t_end("VSHTEST");
    /* the order of calls, as measured on Windows (Wine's test_shader_validator) */
    memset(&s, 0, sizeof s); h = feed(v, g_vs, &s, &at); OK4(h == S_OK && !s.n, "a good shader: %08lx, %d messages: %s", h, s.n, s.text[0]);
    memset(&s, 0, sizeof s); h = v->v->Begin(v, seen, &s, 0); OK2(h == S_OK, "Begin: %08lx", h);
    h = v->v->Instruction(v, "shader.asm", 28, g_vs + 3, 3); OK2(h == E_FAIL, "an instruction before the version: %08lx", h); OK2(s.n == 2, "%d messages instead of 2", s.n); OK3(s.id[0] == 0xEF && s.id[1] == 0xF0, "messages %lx, %lx", s.id[0], s.id[1]); OK3(s.line[0] == -1 && s.line[1] == 0, "lines %d, %d", s.line[0], s.line[1]); OK1(!s.file[0] && !s.file[1], "a file name");
    memset(&s, 0, sizeof s); h = v->v->End(v); OK3(h == E_FAIL && !s.n, "End after that: %08lx, %d messages", h, s.n);
    memset(&s, 0, sizeof s); h = v->v->Begin(v, seen, &s, 0); OK4(h == E_FAIL && s.n == 1 && s.id[0] == 0xEB, "Begin after that: %08lx, %d messages, %lx", h, s.n, s.id[0]); h = v->v->Begin(v, NULL, &s, 0); OK2(h == E_FAIL, "Begin without a callback: %08lx", h);
    OK1(v->v->Release(v) == 0, "references left"); v = mk();
    h = v->v->Begin(v, NULL, NULL, 0); OK2(h == S_OK, "Begin without a callback: %08lx", h); h = v->v->Instruction(v, "f", 1, ps3 + 1, 1); OK2(h == S_OK, "ps_3_0: %08lx", h); h = v->v->Instruction(v, "f", 5, &e, 1); OK2(h == S_OK, "end: %08lx", h); h = v->v->End(v); OK2(h == S_OK, "an empty ps_3_0: %08lx", h);
    for (i = 0; i < 3; i++) {
        static const DWORD id[3] = { 0, 0x12C, 0x167 }; const DWORD *t = i == 0 ? dcl9 : i == 1 ? dcl10 : mov10;
        memset(&s, 0, sizeof s); h = v->v->Begin(v, seen, &s, 0); OK3(h == S_OK, "%d: Begin %08lx", i, h); v->v->Instruction(v, "f", 1, ps3 + 1, 1); h = v->v->Instruction(v, "f", 3, t, 3); OK3(h == S_OK, "%d: Instruction %08lx", i, h);
        OK4(id[i] ? s.n == 1 && s.id[0] == id[i] && s.line[0] == 3 : !s.n, "%d: %d messages, %lx", i, s.n, s.id[0]); v->v->Instruction(v, "f", 5, &e, 1); h = v->v->End(v); OK3(h == (id[i] ? E_FAIL : S_OK), "%d: End %08lx", i, h);
    }
    /* shaders */
    for (i = 0; i < (int)(sizeof g_c / sizeof g_c[0]); i++) {
        const CASE *c = &g_c[i]; memset(&s, 0, sizeof s); h = feed(v, c->p, &s, &at); t_say("%-28s %s%s%s", c->what, h == S_OK ? "good" : "refused", s.n ? ": " : "", s.text[0]);
        OK4(h == c->h, "%s: %08lx, %d messages", c->what, h, s.n); if (c->id) { OK3(s.n >= 1, "%s: %d messages", c->what, s.n); OK4(at == c->line, "%s: found at instruction %d instead of %d", c->what, at, c->line); if (c->id > 1) OK3(s.id[0] == c->id, "%s: message %lx", c->what, s.id[0]); }
    }
    v->v->Release(v);
    return t_end("VSHTEST");
}
