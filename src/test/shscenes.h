/* shscenes.h - SHDTEST's scenes
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test) */
#include "shasm.h"
/* ---- helpers ---- */
typedef D3DVERTEXELEMENT9 VE;
#ifdef D8TEST
/* Version 8: shaders are numbers; what register an element of the vertex goes
 * to stands in a declaration beside the program.  It is made here from the
 * elements and the text's dcl lines, which the version 8 program does not have. */
#define F8(n, T) V8(D, n, T)
static DWORD g_vs, g_ps;
static int regof(const char *t, int us, int ix) { static const char *const n[] = { "position", "blendweight", "blendindices", "normal", "psize", "texcoord", "", "", "", "", "color" }; char w[40]; const char *p; for (p = t; (p = strstr(p, "dcl_")) != NULL; p += 4) { int k = 0; const char *q = p + 4, *d; while (isalnum((unsigned char)*q) && k < 39) w[k++] = *q++; w[k] = 0; if (strncmp(w, n[us], strlen(n[us]))) continue; d = w + strlen(n[us]); if (*d && !isdigit((unsigned char)*d)) continue; if (atoi(d) == ix && *q == ' ' && q[1] == 'v') return atoi(q + 2); } return -1; }
static void novs(void) { if (g_vs) { F8(76, X1)(D, FLV); F8(78, X1)(D, g_vs); g_vs = 0; } }
static int vsh(const char *text, const VE *e)
{
    static DWORD o[2048]; static char t[4096]; DWORD dc[40]; int n, k = 0, at = 0, r; char *q = t; const char *l = text; HRESULT h; static const BYTE sz[8] = { 4, 8, 12, 16, 4, 4, 4, 8 };
    novs(); while (*l) { const char *z = strchr(l, '\n'); int m = z ? (int)(z - l) + 1 : (int)strlen(l); const char *w = l; while (*w == ' ') w++; if (strncmp(w, "dcl_", 4)) { memcpy(q, l, m); q += m; } l += m; } *q = 0;
    n = sh_asm(t, o); if (!n) { fprintf(f, "not assembled: %.60s\r\n", text); return 0; }
    for (dc[k++] = 0x20000000UL; e->Stream != 0xFF; e++) { if ((r = regof(text, e->Usage, e->UsageIndex)) < 0) continue; if (e->Offset > at) dc[k++] = 0x50000000UL | (DWORD)((e->Offset - at) / 4) << 16; dc[k++] = 0x40000000UL | (DWORD)e->Type << 16 | (DWORD)r; at = e->Offset + sz[e->Type]; }
    dc[k++] = 0xFFFFFFFFUL; h = F8(75, X4)(D, P(dc), P(o), P(&g_vs), 0); if (h) { fprintf(f, "CreateVertexShader %08lx: %.200s\r\n", h, text); return 0; }
    F8(76, X1)(D, g_vs); return 1;
}
static void vcs(int r, const float *v, int n) { F8(79, X3)(D, r, P(v), n); }
static void nops(void) { F8(88, X1)(D, 0); if (g_ps) { F8(90, X1)(D, g_ps); g_ps = 0; } }
static int psh(const char *text)
{
    static DWORD o[2048]; int n; HRESULT h; nops(); n = sh_asm(text, o); if (!n) { fprintf(f, "not assembled: %.60s\r\n", text); return 0; }
    h = F8(87, X2)(D, P(o), P(&g_ps)); if (h) { fprintf(f, "CreatePixelShader %08lx: %.200s\r\n", h, text); return 0; }
    F8(88, X1)(D, g_ps); return 1;
}
static void pcs(int r, const float *v) { F8(91, X3)(D, r, P(v), 1); }
#else
static IDirect3DVertexShader9 *g_vs; static IDirect3DPixelShader9 *g_ps; static IDirect3DVertexDeclaration9 *g_vd;
static void novs(void) { C(SetVertexShader, (D, NULL)); if (g_vs) { g_vs->lpVtbl->Release(g_vs); g_vs = NULL; } if (g_vd) { C(SetFVF, (D, FLV)); g_vd->lpVtbl->Release(g_vd); g_vd = NULL; } }
static int vsh(const char *text, const VE *e)
{
    static DWORD o[2048]; int n = sh_asm(text, o); HRESULT h; novs();
    if (!n) { fprintf(f, "not assembled: %.60s\r\n", text); return 0; }
    h = C(CreateVertexShader, (D, o, &g_vs)); if (h) { fprintf(f, "CreateVertexShader %08lx: %.200s\r\n", h, text); return 0; }
    C(CreateVertexDeclaration, (D, e, &g_vd)); C(SetVertexDeclaration, (D, g_vd)); C(SetVertexShader, (D, g_vs)); return 1;
}
static void vcs(int r, const float *v, int n) { C(SetVertexShaderConstantF, (D, r, v, n)); }
static void nops(void) { C(SetPixelShader, (D, NULL)); if (g_ps) { g_ps->lpVtbl->Release(g_ps); g_ps = NULL; } }
static int psh(const char *text)
{
    static DWORD o[2048]; int n = sh_asm(text, o); HRESULT h; nops();
    if (!n) { fprintf(f, "not assembled: %.60s\r\n", text); return 0; }
    h = C(CreatePixelShader, (D, o, &g_ps)); if (h) { fprintf(f, "CreatePixelShader %08lx: %.200s\r\n", h, text); return 0; }
    C(SetPixelShader, (D, g_ps)); return 1;
}
static void pcs(int r, const float *v) { C(SetPixelShaderConstantF, (D, r, v, 1)); }
#endif
static const VE E_LV[] = { { 0, 0, 2, 0, 0, 0 }, { 0, 12, 2, 0, 3, 0 }, { 0, 24, 4, 0, 10, 0 }, { 0, 28, 1, 0, 5, 0 }, { 0xFF, 0, 17, 0, 0, 0 } }, E_GV[] = { { 0, 0, 3, 0, 0, 0 }, { 0, 16, 3, 0, 5, 0 }, { 0, 32, 3, 0, 5, 1 }, { 0xFF, 0, 17, 0, 0, 0 } };
static void vc4(int r, float a, float b, float c, float d) { float v[4]; v[0] = a; v[1] = b; v[2] = c; v[3] = d; vcs(r, v, 1); }
static void pc4(int r, float a, float b, float c, float d) { float v[4]; v[0] = a; v[1] = b; v[2] = c; v[3] = d; pcs(r, v); }
static void mmul(float *o, const float *a, const float *b) { int i, j, k; float t[16]; for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) { float v = 0; for (k = 0; k < 4; k++) v += a[i * 4 + k] * b[k * 4 + j]; t[i * 4 + j] = v; } memcpy(o, t, sizeof t); }
static void vcm(int r, const float *m) { float t[16]; int i, j; for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) t[i * 4 + j] = m[j * 4 + i]; vcs(r, t, 4); }          /* columns: for dp4 */
/* world: turned by a around y and b around x, then moved; view and projection as one */
static void place(float *o, float a, float b, float x, float y, float z)
{
    float r[16], q[16], p[16]; const float n = 0.5f, fa = 50.0f, sy = 1.6f, sx = sy * H / W; int i; memset(r, 0, sizeof r); memset(q, 0, sizeof q); memset(p, 0, sizeof p);
    for (i = 0; i < 16; i += 5) r[i] = q[i] = 1; r[0] = (float)cos(a); r[2] = -(float)sin(a); r[8] = (float)sin(a); r[10] = (float)cos(a); q[5] = (float)cos(b); q[6] = (float)sin(b); q[9] = -(float)sin(b); q[10] = (float)cos(b); q[12] = x; q[13] = y; q[14] = z;
    p[0] = sx; p[5] = sy; p[10] = fa / (fa - n); p[11] = 1; p[14] = -n * fa / (fa - n); mmul(o, r, q); mmul(o, o, p);
}
static void cubev(LV *v, WORD *ix)                                           /* 24 corners, 36 indices */
{
    static const float n[6][3] = { { 0, 0, -1 }, { 0, 0, 1 }, { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 } }; int k, i;
    for (k = 0; k < 6; k++) for (i = 0; i < 4; i++) {
        float a = i & 1 ? 1.0f : -1.0f, b = i & 2 ? -1.0f : 1.0f; LV *q = &v[k * 4 + i]; float u[3], w[3]; u[0] = n[k][2] * -1 + n[k][1]; u[1] = 0; u[2] = n[k][0]; w[0] = 0; w[1] = n[k][1] ? 0.0f : 1.0f; w[2] = n[k][1] ? 1.0f : 0.0f; if (n[k][1]) { u[0] = n[k][1]; u[2] = 0; }
        q->x = n[k][0] + a * u[0] + b * w[0]; q->y = n[k][1] + a * u[1] + b * w[1]; q->z = n[k][2] + a * u[2] + b * w[2]; q->nx = n[k][0]; q->ny = n[k][1]; q->nz = n[k][2]; q->c = 0xFF000000UL | (k & 1 ? 0xFF8080 : 0x80FF80) | (k & 2 ? 0x40 : 0); q->u = (float)(i & 1); q->v = (float)(i >> 1);
    }
    for (k = 0; k < 6; k++) { static const BYTE t[6] = { 0, 1, 2, 2, 1, 3 }; for (i = 0; i < 6; i++) ix[k * 6 + i] = (WORD)(k * 4 + t[i]); }
}
typedef struct { float x, y, z, w, a[4], b[4]; } GV;                         /* place in pixels, two vectors */
#define FGV (D3DFVF_XYZW | D3DFVF_TEX2 | D3DFVF_TEXCOORDSIZE4(0) | D3DFVF_TEXCOORDSIZE4(1))
/* cell i of a grid: a strip over which t runs from -2 to 2; a = (t, t/2 + 1/4, 1 - t, t - 1/2), b = (3/4, -1/2, t * t, 3/2) */
static void strip(int i, int cols, int rows)
{
    static GV v[66]; int k, cx = W / cols, cy = H / rows, x0 = i % cols * cx + 2, y0 = i / cols * cy + 2;
    for (k = 0; k < 66; k++) { float t = (k >> 1) / 8.0f - 2.0f; GV *g = &v[k]; g->x = x0 + (k >> 1) * (cx - 4) / 32.0f; g->y = y0 + (k & 1 ? cy - 4.0f : 0.0f); g->z = 0.5f; g->w = 1; g->a[0] = t; g->a[1] = t * 0.5f + 0.25f; g->a[2] = 1 - t; g->a[3] = t - 0.5f; g->b[0] = 0.75f; g->b[1] = -0.5f; g->b[2] = t * t; g->b[3] = 1.5f; }
    C(DrawPrimitiveUP, (D, D3DPT_TRIANGLESTRIP, 64, v, sizeof v[0]));
}
/* each text: instructions from v1, v2, c0.. to r0; the picture shows r0 / 4 + 1/2 */
static void curves(const char *ver, const char *const *t, int cols, int rows)
{
    static char b[4096]; int i; settex(0, NULL); TSS(0, D3DTSS_COLOROP, 2); TSS(0, D3DTSS_COLORARG1, 0); TSS(1, D3DTSS_COLOROP, 1); RS(D3DRS_CULLMODE, 1); RS(D3DRS_ZENABLE, 0);
    vc4(90, 2.0f / W, -2.0f / H, 1, 1); vc4(91, -1.0f - 1.0f / W, 1.0f + 1.0f / H, 0, 0); vc4(92, 0.25f, 0.5f, 0, 1); vc4(0, 1.5f, -0.75f, 0.5f, 0.25f); vc4(1, 0.5f, 0.25f, -1.25f, 1); vc4(2, -1, 2, 0, 0.5f); vc4(3, 0.1f, 0.2f, 0.3f, 0.4f); vc4(4, 2, 1, 0, -1);
    for (i = 0; t[i]; i++) { sprintf(b, "%s\n dcl_position v0\n dcl_texcoord0 v1\n dcl_texcoord1 v2\n mov r0, c92.zzzz\n mad oPos, v0, c90, c91\n %s\n mad oD0, r0, c92.x, c92.y\n", ver, t[i]); if (vsh(b, E_GV)) strip(i, cols, rows); }
    novs();
}
/* ---- vertex shaders ---- */
static void s_vs1(void)                          /* a lit, textured cube */
{
    LV v[24]; WORD ix[36]; float m[16]; IDirect3DTexture9 *t = tex(0, 64, 0, D3DFMT_X8R8G8B8); int k;
    static const char sh[] = "vs_1_1\n def c20, 0.2, 0, 1, 0\n dcl_position v0\n dcl_normal v1\n dcl_color v2\n dcl_texcoord v3\n dp4 oPos.x, v0, c0\n dp4 oPos.y, v0, c1\n dp4 oPos.z, v0, c2\n dp4 oPos.w, v0, c3\n dp3 r0.x, v1, c4\n max r0.x, r0.x, c20.y\n add r0.x, r0.x, c20.x\n mul oD0, v2, r0.x\n mov oT0.xy, v3\n";
    cubev(v, ix); settex(0, t); RS(D3DRS_CULLMODE, 1); RS(D3DRS_ZENABLE, 1); if (!vsh(sh, E_LV)) return;
    for (k = 0; k < 4; k++) { place(m, 0.5f + k, 0.3f + k * 0.4f, k * 2.2f - 3.3f, k & 1 ? 0.6f : -0.6f, 6.0f + k); vcm(0, m); vc4(4, 0.5f, 0.7f, -0.5f, 0); C(DrawIndexedPrimitiveUP, (D, D3DPT_TRIANGLELIST, 0, 24, 12, ix, D3DFMT_INDEX16, v, sizeof v[0])); }
    novs(); settex(0, NULL); rel(t);
}
static const char *const g_v11[] = { "mov r0, v1", "mov r0, -v1.yzwx", "add r0, v1, v2", "sub r0, v1, v2", "mul r0, v1, v2", "mad r0, v1, v2, c0", "mov r0.xz, v1", "rcp r0, v1.x", "rsq r0, v2.z", "rsq r0.yz, v1.w", "dp3 r0, v1, v2", "dp4 r0.xy, v1, -v2",
    "min r0, v1, v2", "max r0, v1, v2", "slt r0, v1, v2", "sge r0, v1, c0", "exp r0, v1.x", "log r0, v2.z", "expp r0, v1.x", "logp r0, v2.z", "lit r0, v1", "dst r0, v1, v2", "frc r0.xy, v1", "mov r1, v1\n frc r1.xy, r1\n mov r0, r1.yxzw",
    "m4x4 r0, v1, c0", "m4x3 r0.xyz, v1, c0", "m3x3 r0.xyz, v1, c1", "m3x4 r0, v1, c0", "m3x2 r0.xy, v1, c2", "mov r0, v1\n mov r0.xy, r0.yx\n mul r0.zw, r0, r0.x", "mov a0.x, v2.z\n mov r0, c[a0.x]", "mov a0.x, v1.x\n mov r0, c[a0.x + 2]", "mov a0.x, v2.z\n dp4 r0, v1, c[a0.x]", "mov a0.x, c4.x\n m3x3 r0.xyz, v1, c[a0.x]", "mov r1, v1\n mad r1, r1.wzyx, -r1, r1\n mov r0, r1", NULL };
static void s_vs2(void) { curves("vs_1_1", g_v11, 7, 5); }
static void s_vs3(void)                          /* an arm of three bones: places from a palette of matrices by index and weight */
{
    typedef struct { float x, y, z, w1, w2; DWORD bone; DWORD c; float nx, ny, nz; } SK; static SK v[17 * 13]; static WORD ix[16 * 12 * 6]; int i, j, n = 0; float m[16];
    static const D3DVERTEXELEMENT9 e[] = { { 0, 0, 2, 0, 0, 0 }, { 0, 12, 1, 0, 1, 0 }, { 0, 20, 5, 0, 2, 0 }, { 0, 24, 4, 0, 10, 0 }, { 0, 28, 2, 0, 3, 0 }, { 0xFF, 0, 17, 0, 0, 0 } };
    static const char sh[] = "vs_1_1\n def c95, 3, 0.25, 0, 1\n dcl_position v0\n dcl_blendweight v1\n dcl_blendindices v2\n dcl_color v3\n dcl_normal v4\n mul r3, v2, c95.x\n mov a0.x, r3.x\n m4x3 r0.xyz, v0, c[a0.x + 10]\n m3x3 r1.xyz, v4, c[a0.x + 10]\n mul r0.xyz, r0, v1.x\n mul r1.xyz, r1, v1.x\n"
        " mov a0.x, r3.y\n m4x3 r2.xyz, v0, c[a0.x + 10]\n mad r0.xyz, r2, v1.y, r0\n m3x3 r2.xyz, v4, c[a0.x + 10]\n mad r1.xyz, r2, v1.y, r1\n mov r0.w, c95.w\n m4x4 oPos, r0, c0\n dp3 r1.w, r1, r1\n rsq r1.w, r1.w\n mul r1.xyz, r1, r1.w\n dp3 r1.x, r1, c4\n max r1.x, r1.x, c95.z\n add r1.x, r1.x, c95.y\n mul oD0, v3, r1.x\n";
    for (i = 0; i < 17; i++) for (j = 0; j < 13; j++) { SK *q = &v[i * 13 + j]; float a = j * PI / 6, t = i / 16.0f * 3.0f - 0.5f, b = t < 0 ? 0 : t > 2 ? 2 : t; int k = b >= 2 ? 1 : (int)b; q->x = i * 0.35f - 2.8f; q->ny = (float)cos(a); q->nz = (float)sin(a); q->nx = 0; q->y = q->ny * 0.5f; q->z = q->nz * 0.5f; q->w2 = b - k; q->w1 = 1 - q->w2; q->bone = (DWORD)k | (DWORD)(k + 1) << 8; q->c = (i ^ j) & 1 ? 0xFFFFC080UL : 0xFF8080FFUL; }
    for (i = 0; i < 16; i++) for (j = 0; j < 12; j++) { WORD a = (WORD)(i * 13 + j); ix[n++] = a; ix[n++] = (WORD)(a + 13); ix[n++] = (WORD)(a + 1); ix[n++] = (WORD)(a + 1); ix[n++] = (WORD)(a + 13); ix[n++] = (WORD)(a + 14); }
    if (!vsh(sh, e)) return; RS(D3DRS_CULLMODE, 1); RS(D3DRS_ZENABLE, 1); TSS(0, D3DTSS_COLOROP, 2); TSS(0, D3DTSS_COLORARG1, 0); TSS(1, D3DTSS_COLOROP, 1); settex(0, NULL);
    place(m, 0.4f, -0.4f, 0, 0, 6); vcm(0, m); vc4(4, 0.4f, 0.7f, -0.6f, 0);
    for (i = 0; i < 3; i++) { float a = i * 0.7f - 0.3f, c = (float)cos(a), s = (float)sin(a); vc4(10 + i * 3, c, -s, 0, i * 0.4f); vc4(11 + i * 3, s, c, 0, i == 2 ? 0.9f : 0); vc4(12 + i * 3, 0, 0, 1, 0); }
    C(DrawIndexedPrimitiveUP, (D, D3DPT_TRIANGLELIST, 0, 17 * 13, n / 3, ix, D3DFMT_INDEX16, v, sizeof v[0])); novs();
}
static void s_vs4(void)                          /* fog and specular from the shader, two coordinate sets, a clip plane */
{
    LV v[24]; WORD ix[36]; float m[16], pl[4]; IDirect3DTexture9 *t = tex(0, 64, 0, D3DFMT_X8R8G8B8), *u = tex(4, 64, 0, D3DFMT_X8R8G8B8); int k;
    static const char sh[] = "vs_1_1\n dcl_position v0\n dcl_normal v1\n dcl_color v2\n dcl_texcoord v3\n m4x4 r0, v0, c0\n mov oPos, r0\n mov oD0, v2\n mul oD1, v1.xyzz, c5\n mad oFog.x, r0.w, c6.x, c6.y\n mov oT0.xy, v3\n mad oT1.xy, v0, c6.z, c6.w\n";
    cubev(v, ix); settex(0, t); settex(1, u); TSS(1, D3DTSS_COLOROP, 7); TSS(1, D3DTSS_COLORARG1, 2); TSS(1, D3DTSS_COLORARG2, 1); TSS(2, D3DTSS_COLOROP, 1); RS(D3DRS_CULLMODE, 1); RS(D3DRS_ZENABLE, 1); if (!vsh(sh, E_LV)) return;
    vc4(5, 0.5f, 0.3f, -0.4f, 0); vc4(6, -0.2f, 2.0f, 0.5f, 0.5f); RS(D3DRS_FOGCOLOR, 0xFF6080A0UL);
    for (k = 0; k < 4; k++) {
        place(m, 0.5f + k, 0.3f + k * 0.4f, k * 2.2f - 3.3f, k & 1 ? 0.6f : -0.6f, 6.0f + k); vcm(0, m); RS(D3DRS_FOGENABLE, k & 1); RS(D3DRS_SPECULARENABLE, k >> 1); pl[0] = 1; pl[1] = 1; pl[2] = 0; pl[3] = k == 3 ? -6.0f : 0; C(SetClipPlane, (D, 0, pl)); RS(D3DRS_CLIPPLANEENABLE, k == 3);
        C(DrawIndexedPrimitiveUP, (D, D3DPT_TRIANGLELIST, 0, 24, 12, ix, D3DFMT_INDEX16, v, sizeof v[0]));
    }
    novs(); RS(D3DRS_FOGENABLE, 0); RS(D3DRS_SPECULARENABLE, 0); RS(D3DRS_CLIPPLANEENABLE, 0); settex(0, NULL); settex(1, NULL); TSS(1, D3DTSS_COLOROP, 1); rel(t); rel(u);
}
static const char *const g_v20[] = { "lrp r0, v1, v2, c0", "abs r0, v1", "sgn r0, v1, r1, r2", "pow r0, v2.z, v1.y", "crs r0.xyz, v1, v2", "nrm r0, v1", "def c50, -1.5500992e-006, -2.1701389e-005, 0.0026041667, 0.00026041668\n def c51, -0.020833334, -0.12500000, 1.0, 0.50000000\n sincos r0.xy, v1.x, c50, c51",
    "mova a0.x, v1.x\n mov r0, c[a0.x + 2]", "mova a0.xy, v1\n add r0, c[a0.x + 2], c[a0.y + 2]", "mov r0, v1\n if b0\n mov r0.xy, v2\n else\n mov r0.zw, v2\n endif", "mov r0, v1\n if b1\n mov r0.xy, v2\n else\n mov r0.zw, v2\n endif", "mov r0, v1\n rep i0\n mad r0, r0, c1.x, c1.y\n endrep",
    "mov r0, c2.z\n loop aL, i0\n add r0, r0, c[aL + 1]\n endloop\n mul r0, r0, v1.x", "frc r0, v1", "slt r0, v1, v2\n mul r0, r0, v1", NULL };
static void s_vs5(void)
{
#ifndef D8TEST
    D3DCAPS9 c; BOOL b[2]; int i0[4]; C(GetDeviceCaps, (D, &c)); if ((c.VertexShaderVersion & 0xFFFF) < 0x200) { fprintf(f, "no vs_2_0\r\n"); return; }
    b[0] = TRUE; b[1] = FALSE; i0[0] = 3; i0[1] = 0; i0[2] = 1; i0[3] = 0; C(SetVertexShaderConstantB, (D, 0, b, 2)); C(SetVertexShaderConstantI, (D, 0, i0, 1)); curves("vs_2_0", g_v20, 4, 4);
#endif
}
/* ---- pixel shaders ---- */
typedef struct { float x, y, z, w; DWORD c, s; float t[4][4]; } PV;
#define FPV (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX4 | D3DFVF_TEXCOORDSIZE4(0) | D3DFVF_TEXCOORDSIZE4(1) | D3DFVF_TEXCOORDSIZE4(2) | D3DFVF_TEXCOORDSIZE4(3))
static int g_pcols, g_prows;
/* a cell: v0 red along x, green along y, blue against x, alpha along y; v1 another mixture; t0 the texture once, t1 turned, t2 and t3 vectors */
static void pcell(int i)
{
    PV v[4]; int k, cx = W / g_pcols, cy = H / g_prows; memset(v, 0, sizeof v);
    for (k = 0; k < 4; k++) {
        float a = (float)(k & 1), b = (float)(k >> 1); PV *q = &v[k]; q->x = i % g_pcols * cx + 1.5f + a * (cx - 4); q->y = i / g_pcols * cy + 1.5f + b * (cy - 4); q->z = 0.5f; q->w = 1;
        q->c = ((DWORD)(255 * b) << 24) | ((DWORD)(255 * a) << 16) | ((DWORD)(255 * b) << 8) | (DWORD)(255 * (1 - a)); q->s = 0x80000000UL | ((DWORD)(64 + 128 * b) << 16) | ((DWORD)(200 - 160 * a) << 8) | (DWORD)(96 * a);
        q->t[0][0] = a; q->t[0][1] = b; q->t[0][2] = 0.5f; q->t[0][3] = 1; q->t[1][0] = b; q->t[1][1] = 1 - a; q->t[1][2] = 1; q->t[1][3] = 0.5f; q->t[2][0] = a * 2 - 1; q->t[2][1] = b * 2 - 1; q->t[2][2] = 0.5f; q->t[2][3] = 1; q->t[3][0] = 0.3f; q->t[3][1] = a - b; q->t[3][2] = 1.2f - a; q->t[3][3] = 1;
    }
    C(SetFVF, (D, FPV)); C(DrawPrimitiveUP, (D, D3DPT_TRIANGLESTRIP, 2, v, sizeof v[0]));
}
static void pgrid(const char *ver, const char *const *t, int cols, int rows)
{
    static char b[4096]; int i; IDirect3DTexture9 *a = tex(4, 64, 1, D3DFMT_A8R8G8B8), *c = tex(0, 64, 1, D3DFMT_X8R8G8B8), *e = tex(5, 64, 1, D3DFMT_A8R8G8B8); g_pcols = cols; g_prows = rows;
    settex(0, a); settex(1, c); settex(2, e); settex(3, a); RS(D3DRS_CULLMODE, 1); RS(D3DRS_ZENABLE, 0); RS(D3DRS_ALPHABLENDENABLE, 0);
    for (i = 0; i < 4; i++) { SMP(i, D3DSAMP_ADDRESSU, 1); SMP(i, D3DSAMP_ADDRESSV, 1); SMP(i, D3DSAMP_MAGFILTER, 1); SMP(i, D3DSAMP_MINFILTER, 1); SMP(i, D3DSAMP_MIPFILTER, 0); }
    pc4(0, 0.75f, -0.5f, 0.25f, 0.5f); pc4(1, 0.2f, 0.4f, 0.8f, 1); pc4(2, -1, 1, 0.1f, 0.3f); pc4(3, 1.7f, -2.0f, 0.5f, 0.5f);
    for (i = 0; t[i]; i++) { sprintf(b, "%s\n %s\n", ver, t[i]); if (psh(b)) pcell(i); }
    nops(); for (i = 0; i < 4; i++) settex(i, NULL); rel(a); rel(c); rel(e);
}
static const char *const g_p11[] = { "mov r0, v0", "mov r0, v1", "tex t0\n mov r0, t0", "tex t0\n mul r0, t0, v0", "add r0, v0, v1", "sub r0, v0, v1", "add_sat r0, v0, -v1", "mad r0, v0, v1, c0", "mul_x2 r0, v0, v1", "mul_x4 r0, v0, v1", "add_d2 r0, v0, v1", "mov_sat r0, c0",
    "lrp r0, v0.a, v1, c1", "lrp r0, v0, v1, v0", "dp3 r0, v0, c1", "dp3_sat r0, v0_bx2, v1_bx2", "dp3 r0.rgb, v0_bx2, c0\n +mov r0.a, v0.b", "mov r0, 1-v0", "mov r0, v0_bias", "mov r0, v0_bx2", "mov r0, -v0_bias", "mov r1, v0\n mul r1.rgb, r1, c1\n +mov r1.a, c0.a\n mov r0, r1", "mov r0, v0\n cnd r0, r0.a, v0, v1", "def c4, 0.1, 0.6, 0.3, 1\n mul r0, v0.a, c4",
    "tex t0\n tex t1\n lrp r0, v0.a, t0, t1", "texcoord t2\n mov r0, t2", "texkill t2\n mov r0, v0", "tex t0\n texreg2ar t1, t0\n mov r0, t1", "tex t0\n texreg2gb t1, t0\n mov r0, t1", "tex t0\n texm3x2pad t2, t0\n texm3x2tex t3, t0\n mov r0, t3", "tex t2\n texm3x2pad t0, t2_bx2\n texm3x2tex t1, t2_bx2\n mov r0, t1", "mov r0, c3", "mov r0, v0\n mov r1.a, v1.b\n mov r0.rgb, r1.a\n +mov r1.a, r0.g\n mov r0.a, r1.a",
    "tex t0\n mul r0, t0, 1-t0", "mov r0.rgb, v0\n +mul r0.a, v0.a, v1.a", NULL };
static void s_ps1(void) { pgrid("ps_1_1", g_p11, 7, 5); }
static const char *const g_p13[] = { "cmp r0, v0_bias, v1, c1", "dp4 r0, v0, c1", "tex t0\n texdp3 t2, t0\n mov r0, t2", "tex t0\n texdp3tex t1, t0\n mov r0, t1", "tex t0\n texreg2rgb t1, t0\n mov r0, t1", "tex t0\n texm3x3pad t1, t0_bx2\n texm3x3pad t2, t0_bx2\n texm3x3 t3, t0_bx2\n mov r0, t3", "mov r1, v0\n cmp r0, r1_bx2, r1, 1-r1", "dp4_x2 r0.rgb, v0, c0\n +mov r0.a, v0.a", NULL };
static void s_ps2(void) { pgrid("ps_1_3", g_p13, 4, 2); }
static const char *const g_p14[] = { "texld r0, t0", "texcrd r0.rgb, t2\n mov r0.a, c0.a", "texld r0, t0\n texld r1, t1\n mul r0, r0, r1", "texld r0, t1\n mov_x2 r0, r0", "texcrd r0.rgb, t0\n phase\n texld r1, r0\n mov r0, r1", "texld r0, t0\n mul r0.rg, r0, c0.a\n phase\n texld r1, r0\n mov r0, r1", "texcrd r1.rgb, t0\n texld r2, t1\n mad r1.rg, r2_bias, c1.r, r1\n phase\n texld r3, r1\n mov r0, r3",
    "texld r0, t0\n cnd r0, r0, v0, v1", "texld r0, t0\n cmp r0, r0_bias, v0, v1", "texld r2, t0\n mul_x4 r3, r2, v0\n add_d4 r0, r3, r2", "texcrd r0.rgb, t2\n dp3 r1, r0, r0\n mov_d2 r0, r1", "texcrd r0.rgb, t2\n phase\n texkill r0\n mov r0, v0", "texld r0, t2_dz.xyz\n mov r0, r0", "texcrd r4.rgb, t2\n mov r4.a, c0.a\n mul_x8 r0, r4, c1.r", "texld r5, t0\n mov r0, r5_x2", "texld r0, t0\n mov r0.rgb, 1-r0\n +mov r0.a, v0.a", NULL };
static void s_ps3(void) { pgrid("ps_1_4", g_p14, 4, 4); }
static void s_ps4(void)                          /* bump environment, a cube by texm3x3tex and texm3x3vspec, fog and blending behind a shader, coordinates from the fixed functions */
{
    D3DLOCKED_RECT lr; IDirect3DTexture9 *t = tex(0, 64, 0, D3DFMT_X8R8G8B8), *b = NULL; IDirect3DCubeTexture9 *q = NULL; int i, x, y, k; float m[16]; LV v[24]; WORD ix[36]; g_pcols = 4; g_prows = 2; RS(D3DRS_CULLMODE, 1);
    if (C(CreateTexture, (D, 64, 64, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &b, NULL)) == 0 && T_LOCK(b, 0, &lr, NULL, 0) == 0) { for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) { float a = (float)sin(x * PI / 16) * 0.4f, c = (float)cos(y * PI / 8) * 0.4f; ((DWORD *)((BYTE *)lr.pBits + y * lr.Pitch))[x] = 0xFF000000UL | (DWORD)(127.5f + a * 127) << 16 | (DWORD)(127.5f + c * 127) << 8 | (DWORD)(127.5f + 110); } T_UNLOCK(b, 0); }
    if (C(CreateCubeTexture, (D, 32, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &q, NULL)) == 0) for (k = 0; k < 6; k++) if (Q_LOCK(q, k, 0, &lr, NULL, 0) == 0) { static const DWORD fc[6] = { 0xC02020, 0x20C020, 0x2020C0, 0xC0C020, 0xC020C0, 0x20C0C0 }; for (y = 0; y < 32; y++) for (x = 0; x < 32; x++) ((DWORD *)((BYTE *)lr.pBits + y * lr.Pitch))[x] = 0xFF000000UL | (fc[k] + (((x ^ y) & 4) ? 0x303030 : 0) + (DWORD)x * 0x10101); Q_UNLOCK(q, k, 0); }
    settex(0, b); settex(1, t); for (i = 0; i < 4; i++) { SMP(i, D3DSAMP_MAGFILTER, 2); SMP(i, D3DSAMP_MINFILTER, 2); }
    TSS(1, D3DTSS_BUMPENVMAT00, fd(0.15f)); TSS(1, D3DTSS_BUMPENVMAT01, fd(0)); TSS(1, D3DTSS_BUMPENVMAT10, fd(0)); TSS(1, D3DTSS_BUMPENVMAT11, fd(0.15f));
    if (psh("ps_1_1\n tex t0\n texbem t1, t0_bx2\n mov r0, t1\n")) pcell(0);
    if (psh("ps_1_4\n texld r0, t0\n texcrd r1.rgb, t1\n bem r1.rg, r1, r0_bx2\n phase\n texld r1, r1\n mov r0, r1\n")) pcell(1);
    C(SetTexture, (D, 3, (IDirect3DBaseTexture9 *)q));
    if (psh("ps_1_1\n tex t0\n texm3x3pad t1, t0_bx2\n texm3x3pad t2, t0_bx2\n texm3x3tex t3, t0_bx2\n mov r0, t3\n")) pcell(2);
    if (psh("ps_1_1\n tex t0\n texm3x3pad t1, t0_bx2\n texm3x3pad t2, t0_bx2\n texm3x3vspec t3, t0_bx2\n mov r0, t3\n")) pcell(3);
    pc4(5, 0.3f, -0.2f, 1, 0); if (psh("ps_1_1\n tex t0\n texm3x3pad t1, t0_bx2\n texm3x3pad t2, t0_bx2\n texm3x3spec t3, t0_bx2, c5\n mov r0, t3\n")) pcell(4);
    settex(0, t); settex(1, t); settex(3, NULL); RS(D3DRS_ALPHABLENDENABLE, 1); RS(D3DRS_SRCBLEND, 5); RS(D3DRS_DESTBLEND, 6); if (psh("ps_1_1\n tex t0\n mul r0.rgb, t0, v1\n +mov r0.a, v0.a\n")) pcell(5); RS(D3DRS_ALPHABLENDENABLE, 0);
    RS(D3DRS_ALPHATESTENABLE, 1); RS(D3DRS_ALPHAFUNC, 7); RS(D3DRS_ALPHAREF, 0x80); if (psh("ps_1_1\n tex t0\n mul r0.rgb, t0, v0\n +mov r0.a, v0.a\n")) pcell(6); RS(D3DRS_ALPHATESTENABLE, 0);
    /* a lit cube of the fixed functions with a shader behind it, in fog */
    cubev(v, ix); place(m, 0.7f, 0.5f, 3.2f, -1.9f, 7); { D3DMATRIX I; memset(&I, 0, sizeof I); I._11 = I._22 = I._33 = I._44 = 1; C(SetTransform, (D, D3DTS_WORLD, &I)); C(SetTransform, (D, D3DTS_VIEW, &I)); C(SetTransform, (D, D3DTS_PROJECTION, (D3DMATRIX *)m)); }
    RS(D3DRS_ZENABLE, 1); RS(D3DRS_LIGHTING, 0); RS(D3DRS_FOGENABLE, 1); RS(D3DRS_FOGCOLOR, 0xFF406080UL); RS(D3DRS_FOGVERTEXMODE, 3); RS(D3DRS_FOGTABLEMODE, 0); RS(D3DRS_FOGSTART, fd(-3.0f)); RS(D3DRS_FOGEND, fd(1.5f)); C(SetFVF, (D, FLV));
    if (psh("ps_1_1\n tex t0\n mul r0, t0, v0\n")) C(DrawIndexedPrimitiveUP, (D, D3DPT_TRIANGLELIST, 0, 24, 12, ix, D3DFMT_INDEX16, v, sizeof v[0]));
    RS(D3DRS_FOGENABLE, 0); nops(); settex(0, NULL); settex(1, NULL); rel(t); rel(b); rel(q);
}
static void s_ps5(void)                          /* both: a cube lit pixel by pixel */
{
    LV v[24]; WORD ix[36]; float m[16]; IDirect3DTexture9 *t = tex(0, 64, 0, D3DFMT_X8R8G8B8); int k;
    static const char vs[] = "vs_1_1\n def c20, 0.5, 0, 1, 0\n dcl_position v0\n dcl_normal v1\n dcl_color v2\n dcl_texcoord v3\n m4x4 oPos, v0, c0\n mov oD0, v2\n mad oD1.xyz, v1, c20.x, c20.x\n mov oT0.xy, v3\n mov oT1.xyz, v0\n";
    static const char ps[] = "ps_1_1\n def c1, 0.15, 0.15, 0.2, 1\n tex t0\n dp3_sat r0, v1_bx2, c0\n add r0, r0, c1\n mul r0, r0, v0\n mul_x2 r0, r0, t0\n";
    cubev(v, ix); settex(0, t); RS(D3DRS_CULLMODE, 1); RS(D3DRS_ZENABLE, 1); SMP(0, D3DSAMP_MIPFILTER, 2); if (!vsh(vs, E_LV) || !psh(ps)) return;
    pc4(0, 0.5f, 0.6f, -0.6f, 0);
    for (k = 0; k < 4; k++) { place(m, 0.5f + k, 0.3f + k * 0.4f, k * 2.2f - 3.3f, k & 1 ? 0.6f : -0.6f, 6.0f + k); vcm(0, m); C(DrawIndexedPrimitiveUP, (D, D3DPT_TRIANGLELIST, 0, 24, 12, ix, D3DFMT_INDEX16, v, sizeof v[0])); }
    novs(); nops(); settex(0, NULL); rel(t);
}
/* ---- versions 2.0 and 3.0 (dxsm.c) ---- */
#ifndef D8TEST
static int has(int ps, int v) { D3DCAPS9 c; C(GetDeviceCaps, (D, &c)); if (((ps ? c.PixelShaderVersion : c.VertexShaderVersion) & 0xFFFF) >= (DWORD)v) return 1; fprintf(f, "%s_%d_0 is not offered\r\n", ps ? "ps" : "vs", v >> 8); return 0; }
#define DCL2 "dcl v0\n dcl v1\n dcl t0\n dcl t1\n dcl t2\n dcl t3\n dcl_2d s0\n dcl_2d s1\n dcl_2d s2\n dcl_2d s3\n def c10, 0.5, 0.25, 0, 1\n "
#define OUT2 "\n mov oC0, r0\n"
static void pgrid2(const char *ver, const char *dcl, const char *const *t, int cols, int rows)
{
    static char b[4096]; int i; IDirect3DTexture9 *a = tex(4, 64, 0, D3DFMT_A8R8G8B8), *c = tex(0, 64, 0, D3DFMT_X8R8G8B8), *e = tex(5, 64, 0, D3DFMT_A8R8G8B8); g_pcols = cols; g_prows = rows;
    settex(0, a); settex(1, c); settex(2, e); settex(3, a); RS(D3DRS_CULLMODE, 1); RS(D3DRS_ZENABLE, 0); RS(D3DRS_ALPHABLENDENABLE, 0);
    for (i = 0; i < 4; i++) { SMP(i, D3DSAMP_ADDRESSU, 1); SMP(i, D3DSAMP_ADDRESSV, 1); SMP(i, D3DSAMP_MAGFILTER, i & 1 ? 2 : 1); SMP(i, D3DSAMP_MINFILTER, i & 1 ? 2 : 1); SMP(i, D3DSAMP_MIPFILTER, i == 1 ? 2 : i == 2 ? 1 : 0); }
    pc4(0, 0.75f, -0.5f, 0.25f, 0.5f); pc4(1, 0.2f, 0.4f, 0.8f, 1); pc4(2, -1, 1, 0.1f, 0.3f); pc4(3, 1.7f, -2.0f, 0.5f, 0.5f);
    for (i = 0; t[i]; i++) { sprintf(b, "%s\n %s%s%s", ver, dcl, t[i], OUT2); if (psh(b)) pcell(i); }
    nops(); for (i = 0; i < 4; i++) settex(i, NULL); rel(a); rel(c); rel(e);
}
static const char *const g_p20[] = { "mov r0, v0", "mov r0, v1", "texld r0, t0, s0", "texld r0, t0, s1", "texld r0, t1, s1", "mul r1, t0, c3.x\n texld r0, r1, s1", "mul r1, t0, c10.y\n texld r0, r1, s2", "texldp r0, t1.xyww, s1", "mov r1, t0\n mov r1.w, c3.x\n texldb r0, r1, s1", "add r0, v0, v1",
    "mad r0, v0, v1, c0", "sub_sat r0, v0, v1", "lrp r0, v0.w, v1, c1", "cmp r0, t2, v0, v1", "min r0, v0, v1", "max r0, v0, v1", "frc r0, t3", "abs r0, t2", "rcp r0, t3.w", "mov r1, t3\n rsq r0, r1.x", "exp r0, t2.x\n mul r0, r0, c10.x", "log r0, v0.x\n mad r0, r0, c10.y, c10.w", "pow r0, v0.x, t3.w",
    "crs r0.xyz, t2, c1\n mov r0.w, c10.w", "nrm r0, t2\n mad r0, r0, c10.x, c10.x", "mov r0, v0.xxyy",
    "dp2add r0, t2, t3, c0.z", "dp3 r0, v0, c1", "dp4 r0, v0, c1", "m3x3 r0.xyz, v0, c0\n mov r0.w, c10.w", "m4x4 r0, v0, c0", "texkill t2\n mov r0, v0", "mov r1, v0\n mov r1.xy, r1.yxzw\n mul r1.zw, r1, r1.x\n mov r0, r1", "texld r1, t0, s0\n texld r2, t1, s1\n mul r0, r1, r2\n mad r0, r0, v0, v1\n mov r0.w, r1.x", "mov r0, -v1.wzyx", NULL };
static void s_ps6(void) { if (has(1, 0x200)) pgrid2("ps_2_0", DCL2, g_p20, 7, 5); }
#define DCL3 "dcl_color0 v0\n dcl_color1 v1\n dcl_texcoord0 v2\n dcl_texcoord1 v3\n dcl_texcoord2 v4\n dcl_texcoord3 v5\n dcl_2d s0\n dcl_2d s1\n dcl_2d s2\n dcl_2d s3\n def c10, 0.5, 0.25, 0, 1\n defi i0, 4, 0, 1, 0\n defb b0, true\n defb b1, false\n "
static const char *const g_p30[] = { "mov r0, v0", "texld r0, v2, s1", "dsx r0, v2\n mul r0, r0, c20.x", "dsy r0, v2\n mul r0, r0, c20.x", "mul r1, v2, v2.y\n dsx r0, r1\n mul r0, r0_abs, c20.x", "mov r1, v2\n mov r1.w, c3.x\n texldl r0, r1, s1", "dsx r1, v2\n dsy r2, v2\n mul r1, r1, c3.x\n texldd r0, v2, s1, r1, r2",
    "mov r0, v0\n if_gt v2.x, c10.x\n mov r0, v1\n endif", "mov r0, v0\n if_lt v2.x, v2.y\n mov r0, v1\n else\n mul r0, r0, c10.x\n endif", "mov r0, c10.zzzw\n rep i0\n mad r0, r0, c10.x, v0\n endrep\n mul r0, r0, c10.x", "mov r0, c10.zzzw\n mov r1, v2\n rep i0\n add r0, r0, c10.y\n add r1, r1, c10.y\n break_gt r1.x, c10.w\n endrep",
    "mov r0, c10.zzzw\n loop aL, i0\n mad r0, r0, c10.x, v[aL]\n endloop\n mul r0, r0, c10.x", "setp_gt p0, v4, c10.z\n mov r0, v0\n (p0) mov r0, v1", "setp_le p0, v4, c10.z\n mov r0, v0\n (!p0.x) mul r0, r0, v1", "mov r0, v0\n if b0\n mov r0.x, v1\n else\n mov r0.y, v1\n endif\n if b1\n mov r0.z, v1.x\n endif",
    "setp_gt p0, v2, c10.x\n mov r0, v0\n if p0.x\n if p0.y\n mov r0, c10.w\n else\n mov r0, c1\n endif\n endif", "sincos3 r0.xy, v4.x\n mad r0, r0.xyyx, c10.x, c10.x", "texkill v4\n mov r0, v0", "mov r0, c10.zzzw\n mov r1, v2\n rep i0\n if_gt r1.x, c10.x\n add r0, r0, c10.y\n else\n add r0.x, r0.x, c10.y\n endif\n mad r1.x, r1.x, -c3.x, c10.w\n endrep",
    "mov r0, v0\n if_ge v2.x, c10.y\n if_lt v2.y, c10.x\n call l1\n endif\n endif", NULL };
static void s_ps7(void)
{
    int i, r; static char b[4096]; if (!has(1, 0x300)) return; (void)r;
    /* (version 3 of both kinds only goes together) */
    { static PV v[4]; static const D3DVERTEXELEMENT9 e[] = { { 0, 0, 3, 0, 0, 0 }, { 0, 16, 4, 0, 10, 0 }, { 0, 20, 4, 0, 10, 1 }, { 0, 24, 3, 0, 5, 0 }, { 0, 40, 3, 0, 5, 1 }, { 0, 56, 3, 0, 5, 2 }, { 0, 72, 3, 0, 5, 3 }, { 0xFF, 0, 17, 0, 0, 0 } };
      static const char vs[] = "vs_3_0\n dcl_position v0\n dcl_color0 v1\n dcl_color1 v2\n dcl_texcoord0 v3\n dcl_texcoord1 v4\n dcl_texcoord2 v5\n dcl_texcoord3 v6\n dcl_position o0\n dcl_color0 o1\n dcl_color1 o2\n dcl_texcoord0 o3\n dcl_texcoord1 o4\n dcl_texcoord2 o5\n dcl_texcoord3 o6\n mad o0, v0, c90, c91\n mov o1, v1\n mov o2, v2\n mov o3, v3\n mov o4, v4\n mov o5, v5\n mov o6, v6\n";
      IDirect3DTexture9 *a = tex(4, 64, 0, D3DFMT_A8R8G8B8), *c = tex(0, 64, 0, D3DFMT_X8R8G8B8); g_pcols = 5; g_prows = 4; settex(0, a); settex(1, c); settex(2, a); RS(D3DRS_CULLMODE, 1); RS(D3DRS_ZENABLE, 0);
      for (i = 0; i < 4; i++) { SMP(i, D3DSAMP_ADDRESSU, 1); SMP(i, D3DSAMP_ADDRESSV, 1); SMP(i, D3DSAMP_MAGFILTER, 2); SMP(i, D3DSAMP_MINFILTER, 2); SMP(i, D3DSAMP_MIPFILTER, 2); }
      if (!vsh(vs, e)) return; vc4(90, 2.0f / W, -2.0f / H, 1, 1); vc4(91, -1.0f - 1.0f / W, 1.0f + 1.0f / H, 0, 0);
      pc4(0, 0.75f, -0.5f, 0.25f, 0.5f); pc4(1, 0.2f, 0.4f, 0.8f, 1); pc4(3, 1.7f, -2.0f, 0.5f, 0.5f); pc4(20, 30, 30, 30, 1);
      for (i = 0; g_p30[i]; i++) {
          int k, cx = W / g_pcols, cy = H / g_prows; memset(v, 0, sizeof v);
          for (k = 0; k < 4; k++) { float x = (float)(k & 1), y = (float)(k >> 1); PV *q = &v[k]; q->x = i % g_pcols * cx + 1.5f + x * (cx - 4); q->y = i / g_pcols * cy + 1.5f + y * (cy - 4); q->z = 0.5f; q->w = 1; q->c = ((DWORD)(255 * y) << 24) | ((DWORD)(255 * x) << 16) | ((DWORD)(255 * y) << 8) | (DWORD)(255 * (1 - x)); q->s = 0x80000000UL | ((DWORD)(64 + 128 * y) << 16) | ((DWORD)(200 - 160 * x) << 8) | (DWORD)(96 * x);
              q->t[0][0] = x; q->t[0][1] = y; q->t[0][2] = 0.5f; q->t[0][3] = 1; q->t[1][0] = y; q->t[1][1] = 1 - x; q->t[2][0] = x * 2 - 1; q->t[2][1] = y * 2 - 1; q->t[2][2] = 0.5f; q->t[2][3] = 1; q->t[3][0] = 0.3f; q->t[3][1] = x - y; q->t[3][2] = 1.2f - x; q->t[3][3] = 0.5f; }
          sprintf(b, "ps_3_0\n %s%s%s%s", DCL3, g_p30[i], OUT2, strstr(g_p30[i], "call") ? " ret\n label l1\n mov r0, v1\n mul r0, r0, c1\n ret\n" : ""); if (psh(b)) C(DrawPrimitiveUP, (D, D3DPT_TRIANGLESTRIP, 2, v, sizeof v[0]));
      }
      nops(); novs(); settex(0, NULL); settex(1, NULL); settex(2, NULL); rel(a); rel(c); }
}
static void s_vs6(void)                          /* vs_3_0 and ps_3_0: a cube with light, mip maps and relief counted for every pixel, its vertices moved by a texture where that is offered */
{
    LV v[24]; WORD ix[36]; float m[16]; IDirect3DTexture9 *t = tex(0, 64, 0, D3DFMT_X8R8G8B8); int k; if (!has(1, 0x300) || !has(0, 0x300)) { rel(t); return; }
    { static const char vs[] = "vs_3_0\n def c20, 0.5, 0, 1, 0\n dcl_position v0\n dcl_normal v1\n dcl_color v2\n dcl_texcoord v3\n dcl_position o0\n dcl_color o1.xyz\n dcl_texcoord0 o2.xy\n dcl_texcoord1 o3.xyz\n dcl_texcoord2 o4.xyz\n m4x4 o0, v0, c0\n mov o1.xyz, v2\n mul o2.xy, v3, c20.z\n mov o3.xyz, v1\n mov o4.xyz, v0\n",
        ps[] = "ps_3_0\n def c1, 0.15, 0.15, 0.2, 1\n def c2, 16, 0.3, 2, 0\n dcl_color v0.xyz\n dcl_texcoord0 v1.xy\n dcl_texcoord1 v2.xyz\n dcl_texcoord2 v3.xyz\n dcl_2d s0\n texld r1, v1, s0\n mul r2.xyz, v3, c2.x\n sincos3 r3.y, r2.x\n sincos3 r4.y, r2.y\n mov r5.xyz, v2\n mad r5.x, r3.y, c2.y, r5.x\n mad r5.y, r4.y, c2.y, r5.y\n nrm r6.xyz, r5\n dp3_sat r0.x, r6, c0\n mov r7.xyz, c0\n sub r7.xyz, r7, v3\n nrm r8.xyz, r7\n dp3_sat r0.y, r6, r8\n pow r0.y, r0.y, c2.x\n mad r1.xyz, r1, r0.x, r0.y\n add r1.xyz, r1, c1\n mov r1.w, c1.w\n mov oC0, r1\n";
      cubev(v, ix); settex(0, t); RS(D3DRS_CULLMODE, 1); RS(D3DRS_ZENABLE, 1); SMP(0, D3DSAMP_MIPFILTER, 2); SMP(0, D3DSAMP_MAGFILTER, 2); SMP(0, D3DSAMP_MINFILTER, 2); if (!vsh(vs, E_LV) || !psh(ps)) return;
      pc4(0, 0.5f, 0.6f, -0.6f, 0);
      for (k = 0; k < 4; k++) { place(m, 0.5f + k, 0.3f + k * 0.4f, k * 2.2f - 3.3f, k & 1 ? 0.6f : -0.6f, 6.0f + k); vcm(0, m); C(DrawIndexedPrimitiveUP, (D, D3DPT_TRIANGLELIST, 0, 24, 12, ix, D3DFMT_INDEX16, v, sizeof v[0])); } }
    novs(); nops(); settex(0, NULL); rel(t);
}
static void s_rt1(void)                          /* targets of 16 and 32 bits floating point, two at once, blending into them, and read again */
{
    static const D3DFORMAT fm[4] = { D3DFMT_A16B16G16R16F, D3DFMT_G32R32F, D3DFMT_R16F, D3DFMT_A8R8G8B8 }; IDirect3DTexture9 *t[4], *a = tex(0, 64, 1, D3DFMT_X8R8G8B8); IDirect3DSurface9 *s; int i; D3DVIEWPORT9 vp; if (!has(1, 0x200)) { rel(a); return; }
    g_pcols = 1; g_prows = 1; RS(D3DRS_CULLMODE, 1); RS(D3DRS_ZENABLE, 0); C(SetDepthStencilSurface, (D, NULL)); for (i = 0; i < 4; i++) { t[i] = NULL; if (C(CreateTexture, (D, W, H, 1, D3DUSAGE_RENDERTARGET, fm[i], D3DPOOL_DEFAULT, &t[i], NULL))) fprintf(f, "no target of format %d\r\n", (int)fm[i]); }
    settex(0, a); SMP(0, D3DSAMP_MAGFILTER, 2);
    for (i = 0; i < 4; i++) if (t[i]) {
        t[i]->lpVtbl->GetSurfaceLevel(t[i], 0, &s); C(SetRenderTarget, (D, 0, s)); rel(s); s = NULL; if (i == 0 && t[3]) { t[3]->lpVtbl->GetSurfaceLevel(t[3], 0, &s); C(SetRenderTarget, (D, 1, s)); rel(s); }
        if (i == 3) break; C(Clear, (D, 0, NULL, 1, 0xFF204060UL, 1, 0));
        if (psh(i == 0 && t[3] ? "ps_2_0\n def c0, 4, -1.5, 0.5, 1\n dcl v0\n dcl t0\n dcl_2d s0\n texld r0, t0, s0\n mad r0, r0, c0.x, c0.y\n mov oC0, r0\n mul r1, v0, c0.z\n mov oC1, r1\n" : "ps_2_0\n def c0, 4, -1.5, 0.5, 1\n dcl v0\n dcl t0\n dcl_2d s0\n texld r0, t0, s0\n mad r0, r0, c0.x, c0.y\n mov oC0, r0\n")) pcell(0);
        C(SetRenderTarget, (D, 1, NULL));
        RS(D3DRS_ALPHABLENDENABLE, 1); RS(D3DRS_SRCBLEND, 2); RS(D3DRS_DESTBLEND, 2); if (psh("ps_2_0\n def c0, 0.25, 0.5, 0.75, 1\n mov r0, c0\n mov oC0, r0\n")) pcell(0); RS(D3DRS_ALPHABLENDENABLE, 0);
    }
    C(SetRenderTarget, (D, 0, g_rt)); vp.X = vp.Y = 0; vp.Width = W; vp.Height = H; vp.MinZ = 0; vp.MaxZ = 1; C(SetViewport, (D, &vp)); g_pcols = g_prows = 2; SMP(0, D3DSAMP_MAGFILTER, 1); SMP(0, D3DSAMP_MINFILTER, 1);
    for (i = 0; i < 4; i++) if (t[i]) { settex(0, t[i]); if (psh("ps_2_0\n def c0, 0.25, 0.25, 0.25, 1\n dcl t0\n dcl_2d s0\n texld r0, t0, s0\n mad r0, r0, c0.x, c0.y\n mov oC0, r0\n")) pcell(i); }
    nops(); settex(0, NULL); for (i = 0; i < 4; i++) rel(t[i]); rel(a);
}
static void s_vol(void)                          /* a volume, a cube, a shadow map, sRGB, occlusion queries */
{
    IDirect3DVolumeTexture9 *v = NULL; D3DLOCKED_BOX b; int x, y, z, i; IDirect3DTexture9 *t = tex(0, 64, 0, D3DFMT_X8R8G8B8); IDirect3DQuery9 *q = NULL; DWORD n = 0; if (!has(1, 0x200)) { rel(t); return; }
    g_pcols = 3; g_prows = 2; RS(D3DRS_CULLMODE, 1); RS(D3DRS_ZENABLE, 0);
    if (C(CreateVolumeTexture, (D, 16, 16, 16, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &v, NULL)) == 0 && v->lpVtbl->LockBox(v, 0, &b, NULL, 0) == 0) {
        for (z = 0; z < 16; z++) for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) ((DWORD *)((BYTE *)b.pBits + z * b.SlicePitch + y * b.RowPitch))[x] = 0xFF000000UL | (DWORD)(x * 17) << 16 | (DWORD)(y * 17) << 8 | (DWORD)(z * 17);
        v->lpVtbl->UnlockBox(v, 0); C(SetTexture, (D, 0, (IDirect3DBaseTexture9 *)v));
        for (i = 0; i < 2; i++) { SMP(0, D3DSAMP_MAGFILTER, i + 1); SMP(0, D3DSAMP_MINFILTER, i + 1); SMP(0, D3DSAMP_ADDRESSW, 1); if (psh("ps_2_0\n def c0, 1, 1, 2, 0.5\n dcl t0\n dcl_volume s0\n mov r1, t0\n mul r1.z, t0.x, c0.w\n mad r1.z, t0.y, c0.w, r1.z\n texld r0, r1, s0\n mov oC0, r0\n")) pcell(i); }
    } else fprintf(f, "no volume texture\r\n");
    settex(0, t); SMP(0, D3DSAMP_SRGBTEXTURE, 1); if (psh("ps_2_0\n dcl t0\n dcl_2d s0\n texld r0, t0, s0\n mov oC0, r0\n")) pcell(2); SMP(0, D3DSAMP_SRGBTEXTURE, 0); RS(194, 1); if (psh("ps_2_0\n dcl v0\n mov oC0, v0\n")) pcell(3); RS(194, 0);
    if (C(CreateQuery, (D, D3DQUERYTYPE_OCCLUSION, &q)) == 0) {
        q->lpVtbl->Issue(q, D3DISSUE_BEGIN); if (psh("ps_2_0\n dcl v0\n dcl t2\n texkill t2\n mov oC0, v0\n")) pcell(4); q->lpVtbl->Issue(q, D3DISSUE_END); while (q->lpVtbl->GetData(q, &n, sizeof n, D3DGETDATA_FLUSH) == S_FALSE) Sleep(1); fprintf(f, "pixels with a shader: %lu\r\n", n);
        nops(); settex(0, NULL); TSS(0, D3DTSS_COLOROP, 2); TSS(0, D3DTSS_COLORARG1, 0); q->lpVtbl->Issue(q, D3DISSUE_BEGIN); pcell(5); q->lpVtbl->Issue(q, D3DISSUE_END); while (q->lpVtbl->GetData(q, &n, sizeof n, D3DGETDATA_FLUSH) == S_FALSE) Sleep(1); fprintf(f, "pixels without: %lu\r\n", n); rel(q);
    } else fprintf(f, "no occlusion query\r\n");
    nops(); settex(0, NULL); rel(v); rel(t);
}
static void s_inst(void)                         /* one indexed square many times (SetStreamSourceFreq), moved and coloured by a second stream; a grid moved by a vertex texture */
{
    static const D3DVERTEXELEMENT9 e[] = { { 0, 0, 1, 0, 0, 0 }, { 1, 0, 3, 0, 5, 0 }, { 1, 16, 4, 0, 10, 0 }, { 0xFF, 0, 17, 0, 0, 0 } }; IDirect3DVertexBuffer9 *a = NULL, *b = NULL; IDirect3DIndexBuffer9 *x = NULL; float *p; WORD *w; int i, j; DWORD *c; IDirect3DTexture9 *t = NULL; D3DLOCKED_RECT lr;
    if (!has(0, 0x300)) return; RS(D3DRS_CULLMODE, 1); RS(D3DRS_ZENABLE, 0); settex(0, NULL);
    C(CreateVertexBuffer, (D, 17 * 17 * 8, 0, 0, D3DPOOL_MANAGED, &a, NULL)); C(CreateVertexBuffer, (D, 24 * 20, 0, 0, D3DPOOL_MANAGED, &b, NULL)); C(CreateIndexBuffer, (D, 16 * 16 * 12, 0, D3DFMT_INDEX16, D3DPOOL_MANAGED, &x, NULL));
    if (!a || !b || !x) { fprintf(f, "no buffers\r\n"); return; }
    a->lpVtbl->Lock(a, 0, 0, (void **)&p, 0); for (i = 0; i < 4; i++) { p[i * 2] = (float)(i & 1); p[i * 2 + 1] = (float)(i >> 1); } a->lpVtbl->Unlock(a);
    b->lpVtbl->Lock(b, 0, 0, (void **)&p, 0); for (i = 0; i < 24; i++) { p[i * 5] = 10.0f + i % 8 * 38; p[i * 5 + 1] = 8.0f + i / 8 * 38; p[i * 5 + 2] = 34; p[i * 5 + 3] = 20.0f + i % 5 * 3; c = (DWORD *)&p[i * 5 + 4]; *c = 0xFF000000UL | (DWORD)(i * 10) << 16 | (DWORD)(255 - i * 10) << 8 | (i & 1 ? 0xC0 : 0x20); } b->lpVtbl->Unlock(b);
    x->lpVtbl->Lock(x, 0, 0, (void **)&w, 0); { static const BYTE q[6] = { 0, 1, 2, 2, 1, 3 }; for (i = 0; i < 6; i++) w[i] = q[i]; } x->lpVtbl->Unlock(x);
    vc4(90, 2.0f / W, -2.0f / H, 0, 0); vc4(91, -1.0f - 1.0f / W, 1.0f + 1.0f / H, 0.5f, 1);
    if (vsh("vs_3_0\n dcl_position v0\n dcl_texcoord0 v1\n dcl_color v2\n dcl_position o0\n dcl_color o1\n mul r0.xy, v0, v1.zwzw\n add r0.xy, r0, v1\n mad r0.xy, r0, c90, c91\n mov r0.zw, c91\n mov o0, r0\n mov o1, v2\n", e) && psh("ps_3_0\n dcl_color v0\n mov oC0, v0\n")) {
        C(SetStreamSource, (D, 0, a, 0, 8)); C(SetStreamSource, (D, 1, b, 0, 20)); C(SetIndices, (D, x)); C(SetStreamSourceFreq, (D, 0, 0x40000000UL | 24)); C(SetStreamSourceFreq, (D, 1, 0x80000000UL | 1));
        C(DrawIndexedPrimitive, (D, D3DPT_TRIANGLELIST, 0, 0, 4, 0, 2)); C(SetStreamSourceFreq, (D, 0, 1)); C(SetStreamSourceFreq, (D, 1, 1)); C(SetStreamSource, (D, 1, NULL, 0, 0));
    }
    novs();
    a->lpVtbl->Lock(a, 0, 0, (void **)&p, 0); for (i = 0; i < 17 * 17; i++) { p[i * 2] = i % 17 / 16.0f; p[i * 2 + 1] = i / 17 / 16.0f; } a->lpVtbl->Unlock(a);
    x->lpVtbl->Lock(x, 0, 0, (void **)&w, 0); for (i = 0; i < 16; i++) for (j = 0; j < 16; j++) { WORD q = (WORD)(i * 17 + j); *w++ = q; *w++ = (WORD)(q + 1); *w++ = (WORD)(q + 17); *w++ = (WORD)(q + 17); *w++ = (WORD)(q + 1); *w++ = (WORD)(q + 18); } x->lpVtbl->Unlock(x);
    if (C(CreateTexture, (D, 16, 16, 1, 0, D3DFMT_A32B32G32R32F, D3DPOOL_MANAGED, &t, NULL)) == 0 && T_LOCK(t, 0, &lr, NULL, 0) == 0) {
        for (i = 0; i < 16; i++) for (j = 0; j < 16; j++) { float *q = (float *)((BYTE *)lr.pBits + i * lr.Pitch) + j * 4; q[0] = 6 * (float)sin(i * 0.8f); q[1] = 6 * (float)cos(j * 0.8f); q[2] = i / 15.0f; q[3] = j / 15.0f; } T_UNLOCK(t, 0);
        C(SetTexture, (D, 257, (IDirect3DBaseTexture9 *)t)); C(SetSamplerState, (D, 257, D3DSAMP_MAGFILTER, 1)); C(SetSamplerState, (D, 257, D3DSAMP_MINFILTER, 1)); vc4(5, 280, 80, 20, 130);
        if (vsh("vs_3_0\n def c6, 0, 0.5, 1, 0\n dcl_2d s0\n dcl_position v0\n dcl_position o0\n dcl_color o1\n mov r1, c6.x\n mov r1.xy, v0\n texldl r2, r1, s0\n mad r0.xy, v0, c5, c5.zwzw\n add r0.xy, r0, r2\n mad r0.xy, r0, c90, c91\n mov r0.zw, c91\n mov o0, r0\n mov o1, r2.zwzz\n", e)) { C(SetStreamSource, (D, 0, a, 0, 8)); C(DrawIndexedPrimitive, (D, D3DPT_TRIANGLELIST, 0, 0, 17 * 17, 0, 512)); }
        C(SetTexture, (D, 257, NULL)); rel(t);
    } else fprintf(f, "no vertex texture\r\n");
    novs(); nops(); C(SetStreamSource, (D, 0, NULL, 0, 0)); C(SetIndices, (D, NULL)); rel(a); rel(b); rel(x);
}
#endif
static const struct { const char *n; void (*f)(void); } g_s[] = { { "vs_1_1: a lit cube", s_vs1 }, { "vs_1_1: each instruction", s_vs2 }, { "vs_1_1: skinned by a palette", s_vs3 }, { "vs_1_1: fog, specular, two textures, clip plane", s_vs4 }, { "vs_2_0: each instruction", s_vs5 },
    { "ps_1_1: arithmetic and texture reads", s_ps1 }, { "ps_1_3: what is new there", s_ps2 }, { "ps_1_4: two phases", s_ps3 }, { "ps: bump environment, cubes, fog, blending", s_ps4 }, { "vs_1_1 and ps_1_1 together", s_ps5 }
#ifndef D8TEST
    , { "ps_2_0: each instruction", s_ps6 }, { "ps_3_0: gradients, branches, loops, predicates", s_ps7 }, { "vs_3_0 and ps_3_0: a cube", s_vs6 }, { "float targets, two targets, blending", s_rt1 }, { "volume, sRGB, occlusion", s_vol }, { "instancing, a vertex texture", s_inst }
#endif
    };
