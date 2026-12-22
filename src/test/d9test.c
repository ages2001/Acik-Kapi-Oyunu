/* d9test.c - Direct3D 9 pictures from any implementation, to be compared with each other
 *     D9TEST.EXE OUTDIR [DLL [SCENE]]
 * draws the scenes below into a 320x240 render target with the DLL named
 * (default d3d9.dll) and saves each as OUTDIR\D9nn.BMP; OUTDIR\D9TEST.TXT has
 * the caps, results of calls and times.  tools/dxcmp.py compares two folders.
 * by ages2001 (RetroExtender test) */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <d3d9.h>
#define W 320
#define H 240
#define PI 3.14159265f
static IDirect3DDevice9 *D; static IDirect3DSurface9 *g_rt, *g_sys, *g_bb; static FILE *f; static char g_dir[260]; static HWND g_w;
#define C(m, a) D->lpVtbl->m a
#define RS(s, v) D->lpVtbl->SetRenderState(D, s, (DWORD)(v))
#define TSS(i, s, v) D->lpVtbl->SetTextureStageState(D, i, s, (DWORD)(v))
#define SMP(i, s, v) D->lpVtbl->SetSamplerState(D, i, s, (DWORD)(v))
static DWORD fd(float v) { return *(DWORD *)&v; }
typedef struct { float x, y, z, w; DWORD c; float u, v; } TL;      /* XYZRHW | DIFFUSE | TEX1 */
#define FTL (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1)
typedef struct { float x, y, z, nx, ny, nz; DWORD c; float u, v; } LV; /* XYZ | NORMAL | DIFFUSE | TEX1 */
#define FLV (D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE | D3DFVF_TEX1)
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
static void quad(float x, float y, float w, float h, DWORD c, float u0, float v0, float u1, float v1, float z)
{
    TL v[4]; int i;
    for (i = 0; i < 4; i++) { v[i].x = x + (i & 1 ? w : 0) - 0.5f; v[i].y = y + (i & 2 ? h : 0) - 0.5f; v[i].z = z; v[i].w = 1; v[i].c = c; v[i].u = i & 1 ? u1 : u0; v[i].v = i & 2 ? v1 : v0; }
    C(SetFVF, (D, FTL)); C(DrawPrimitiveUP, (D, D3DPT_TRIANGLESTRIP, 2, v, sizeof v[0]));
}
static DWORD texel(int k, int x, int y, int n)
{
    switch (k) {
    case 0: return ((x ^ y) & (n / 8)) ? 0xFFE0C040UL : 0xFF204080UL;                                                  /* checker */
    case 1: { int dx = x - n / 2, dy = y - n / 2, r = dx * dx + dy * dy, R = n * n / 4; int a = r >= R ? 0 : 255 - r * 255 / R; return ((DWORD)a << 24) | (x * 255 / n << 16) | (y * 255 / n << 8) | 0x80; }      /* soft disc */
    case 2: return 0xFF000000UL | (x * 255 / (n - 1) << 16) | (y * 255 / (n - 1) << 8) | ((x + y) * 127 / (n - 1));          /* gradient */
    case 3: { int e = x == 0 || y == 0 || x == n - 1 || y == n - 1; return e ? 0xFFFF0000UL : (x + y) & 1 ? 0xFFFFFFFFUL : 0xFF0000FFUL; }       /* fine, red border */
    default: { int a = x * 255 / (n - 1); return ((DWORD)a << 24) | ((x / 4 + y / 4) & 1 ? 0xFFFFFF : 0x40FF40); }
    }
}
static WORD p565(DWORD c) { return (WORD)(((c >> 8) & 0xF800) | ((c >> 5) & 0x7E0) | ((c >> 3) & 0x1F)); }
static void putpix(BYTE *p, int fmt, int x, DWORD c)
{
    switch (fmt) {
    case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: ((DWORD *)p)[x] = c; break;
    case D3DFMT_R5G6B5: ((WORD *)p)[x] = p565(c); break;
    case D3DFMT_A1R5G5B5: ((WORD *)p)[x] = (WORD)(((c >> 16) & 0x8000) | ((c >> 9) & 0x7C00) | ((c >> 6) & 0x3E0) | ((c >> 3) & 0x1F)); break;
    case D3DFMT_A4R4G4B4: ((WORD *)p)[x] = (WORD)(((c >> 16) & 0xF000) | ((c >> 12) & 0xF00) | ((c >> 8) & 0xF0) | ((c >> 4) & 0xF)); break;
    case D3DFMT_L8: p[x] = (BYTE)(c >> 8); break; case D3DFMT_A8: p[x] = (BYTE)(c >> 24); break;
    case D3DFMT_A8L8: ((WORD *)p)[x] = (WORD)(((c >> 16) & 0xFF00) | ((c >> 8) & 0xFF)); break;
    default: break;
    }
}
static IDirect3DTexture9 *tex(int k, int n, int levels, int fmt)
{
    IDirect3DTexture9 *t = NULL; D3DLOCKED_RECT lr; int l, x, y; HRESULT h;
    h = C(CreateTexture, (D, n, n, levels, 0, (D3DFORMAT)fmt, D3DPOOL_MANAGED, &t, NULL)); if (h) { fprintf(f, "CreateTexture %d %d: %08lx\r\n", n, fmt, h); return NULL; }
    for (l = 0; l < (int)t->lpVtbl->GetLevelCount(t); l++) {
        int s = n >> l ? n >> l : 1;
        if (t->lpVtbl->LockRect(t, l, &lr, NULL, 0)) continue;
        for (y = 0; y < s; y++) for (x = 0; x < s; x++) {
            DWORD c = l && k == 3 ? (l == 1 ? 0xFF00FF00UL : l == 2 ? 0xFFFFFF00UL : l == 3 ? 0xFFFF00FFUL : 0xFF00FFFFUL) : texel(k, x << l, y << l, n);
            putpix((BYTE *)lr.pBits + y * lr.Pitch, fmt, x, c);
        }
        t->lpVtbl->UnlockRect(t, l);
    }
    return t;
}
static void settex(int i, IDirect3DTexture9 *t) { C(SetTexture, (D, i, (IDirect3DBaseTexture9 *)t)); }
static void rel(void *p) { if (p) ((IUnknown *)p)->lpVtbl->Release((IUnknown *)p); }
static void ident(D3DMATRIX *m) { memset(m, 0, sizeof *m); m->m[0][0] = m->m[1][1] = m->m[2][2] = m->m[3][3] = 1; }
static void persp(D3DMATRIX *m, float fov, float asp, float zn, float zf) { float ys = 1.0f / (float)tan(fov / 2); memset(m, 0, sizeof *m); m->m[0][0] = ys / asp; m->m[1][1] = ys; m->m[2][2] = zf / (zf - zn); m->m[2][3] = 1; m->m[3][2] = -zn * zf / (zf - zn); }
static void rot(D3DMATRIX *m, float ax, float ay, float tx, float ty, float tz)
{
    float cx = (float)cos(ax), sx = (float)sin(ax), cy = (float)cos(ay), sy = (float)sin(ay); ident(m);
    m->m[0][0] = cy; m->m[0][1] = sy * sx; m->m[0][2] = -sy * cx; m->m[1][1] = cx; m->m[1][2] = sx; m->m[2][0] = sy; m->m[2][1] = -cy * sx; m->m[2][2] = cy * cx;
    m->m[3][0] = tx; m->m[3][1] = ty; m->m[3][2] = tz;
}
static void cam(float ax, float ay, float tx, float ty, float tz)
{
    D3DMATRIX m; ident(&m); C(SetTransform, (D, D3DTS_VIEW, &m)); persp(&m, PI / 3, (float)W / H, 0.5f, 50.0f); C(SetTransform, (D, D3DTS_PROJECTION, &m)); rot(&m, ax, ay, tx, ty, tz); C(SetTransform, (D, D3DTS_WORLD, &m));
}
#define SN 16
static LV g_sv[(SN + 1) * (SN * 2 + 1)]; static WORD g_si[SN * SN * 2 * 6]; static int g_sq;
static void sphere(float r, DWORD c)
{
    int i, k, n = 0; if (g_sq != (int)c || 1) {
        for (i = 0; i <= SN; i++) for (k = 0; k <= SN * 2; k++) { float a = PI * i / SN, b = PI * k / SN; LV *v = &g_sv[i * (SN * 2 + 1) + k]; v->nx = (float)(sin(a) * cos(b)); v->ny = (float)cos(a); v->nz = (float)(sin(a) * sin(b)); v->x = v->nx * r; v->y = v->ny * r; v->z = v->nz * r; v->c = c; v->u = (float)k / SN; v->v = (float)i / SN; }
        for (i = 0; i < SN; i++) for (k = 0; k < SN * 2; k++) { WORD a = (WORD)(i * (SN * 2 + 1) + k), b = (WORD)(a + SN * 2 + 1); g_si[n++] = a; g_si[n++] = (WORD)(a + 1); g_si[n++] = b; g_si[n++] = (WORD)(a + 1); g_si[n++] = (WORD)(b + 1); g_si[n++] = b; }
        g_sq = (int)c;
    }
    C(SetFVF, (D, FLV)); C(DrawIndexedPrimitiveUP, (D, D3DPT_TRIANGLELIST, 0, (SN + 1) * (SN * 2 + 1), SN * SN * 4, g_si, D3DFMT_INDEX16, g_sv, sizeof(LV)));
}
static void base(void)
{
    int i; IDirect3DStateBlock9 *s = NULL; (void)s;
    RS(D3DRS_LIGHTING, 0); RS(D3DRS_CULLMODE, D3DCULL_NONE); RS(D3DRS_ZENABLE, 0); RS(D3DRS_ZWRITEENABLE, 1); RS(D3DRS_ZFUNC, 4); RS(D3DRS_ALPHABLENDENABLE, 0); RS(D3DRS_ALPHATESTENABLE, 0); RS(D3DRS_FOGENABLE, 0);
    RS(D3DRS_SPECULARENABLE, 0); RS(D3DRS_STENCILENABLE, 0); RS(D3DRS_SCISSORTESTENABLE, 0); RS(D3DRS_COLORWRITEENABLE, 15); RS(D3DRS_BLENDOP, 1); RS(D3DRS_FILLMODE, 3); RS(D3DRS_SHADEMODE, 2); RS(D3DRS_AMBIENT, 0);
    RS(D3DRS_FOGTABLEMODE, 0); RS(D3DRS_FOGVERTEXMODE, 0); RS(D3DRS_NORMALIZENORMALS, 0); RS(D3DRS_TEXTUREFACTOR, 0xFFFFFFFFUL); RS(D3DRS_DITHERENABLE, 0); RS(D3DRS_SEPARATEALPHABLENDENABLE, 0); RS(D3DRS_CLIPPLANEENABLE, 0);
    for (i = 0; i < 4; i++) { settex(i, NULL); TSS(i, D3DTSS_COLOROP, i ? 1 : 4); TSS(i, D3DTSS_ALPHAOP, i ? 1 : 4); TSS(i, D3DTSS_COLORARG1, 2); TSS(i, D3DTSS_COLORARG2, i ? 1 : 0); TSS(i, D3DTSS_ALPHAARG1, 2); TSS(i, D3DTSS_ALPHAARG2, i ? 1 : 0); TSS(i, D3DTSS_TEXCOORDINDEX, i); TSS(i, D3DTSS_TEXTURETRANSFORMFLAGS, 0); TSS(i, D3DTSS_RESULTARG, 1);
        SMP(i, D3DSAMP_MAGFILTER, 1); SMP(i, D3DSAMP_MINFILTER, 1); SMP(i, D3DSAMP_MIPFILTER, 0); SMP(i, D3DSAMP_ADDRESSU, 1); SMP(i, D3DSAMP_ADDRESSV, 1); SMP(i, D3DSAMP_MIPMAPLODBIAS, 0); SMP(i, D3DSAMP_MAXMIPLEVEL, 0); }
    for (i = 0; i < 4; i++) C(LightEnable, (D, i, FALSE));
    C(Clear, (D, 0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, 0xFF102030UL, 1.0f, 0));
}
static void light(int i, int type, float r, float g, float b, float x, float y, float z)
{
    D3DLIGHT9 l; memset(&l, 0, sizeof l); l.Type = (D3DLIGHTTYPE)type; l.Diffuse.r = r; l.Diffuse.g = g; l.Diffuse.b = b; l.Specular.r = l.Specular.g = l.Specular.b = 1; l.Ambient.r = 0.05f;
    if (type == D3DLIGHT_DIRECTIONAL) { l.Direction.x = x; l.Direction.y = y; l.Direction.z = z; } else { l.Position.x = x; l.Position.y = y; l.Position.z = z; l.Direction.z = 1; }
    l.Range = 100; l.Attenuation0 = 1; l.Attenuation1 = 0.05f; l.Theta = 0.3f; l.Phi = 0.8f; l.Falloff = 1; C(SetLight, (D, i, &l)); C(LightEnable, (D, i, TRUE));
}
static void material(float p) { D3DMATERIAL9 m; memset(&m, 0, sizeof m); m.Diffuse.r = 0.8f; m.Diffuse.g = 0.7f; m.Diffuse.b = 0.6f; m.Diffuse.a = 1; m.Ambient = m.Diffuse; m.Specular.r = m.Specular.g = m.Specular.b = 0.9f; m.Power = p; C(SetMaterial, (D, &m)); }

/* ---- the scenes ---- */
static void s_tri(void)
{
    TL v[3]; static const float p[3][2] = { { 160.3f, 20.7f }, { 300.2f, 200.4f }, { 20.6f, 180.1f } }; int i; static const DWORD c[3] = { 0xFFFF0000UL, 0xFF00FF00UL, 0xFF0000FFUL };
    TSS(0, D3DTSS_COLOROP, 3); TSS(0, D3DTSS_ALPHAOP, 3);
    for (i = 0; i < 3; i++) { v[i].x = p[i][0]; v[i].y = p[i][1]; v[i].z = 0.5f; v[i].w = 1; v[i].c = c[i]; v[i].u = v[i].v = 0; }
    C(SetFVF, (D, FTL)); C(DrawPrimitiveUP, (D, D3DPT_TRIANGLELIST, 1, v, sizeof v[0]));
    RS(D3DRS_SHADEMODE, 1); for (i = 0; i < 3; i++) { v[i].x = 10 + p[i][0] * 0.2f; v[i].y = 5 + p[i][1] * 0.2f; } C(DrawPrimitiveUP, (D, D3DPT_TRIANGLELIST, 1, v, sizeof v[0]));
}
static void s_sprite(void)
{
    IDirect3DTexture9 *a = tex(1, 64, 1, D3DFMT_A8R8G8B8), *b = tex(0, 64, 1, D3DFMT_A8R8G8B8), *c = tex(3, 32, 1, D3DFMT_X8R8G8B8);
    settex(0, b); quad(0, 0, 128, 128, 0xFFFFFFFFUL, 0, 0, 2, 2, 0); settex(0, a);
    RS(D3DRS_ALPHABLENDENABLE, 1); RS(D3DRS_SRCBLEND, 5); RS(D3DRS_DESTBLEND, 6);
    quad(10, 10, 64, 64, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); quad(80, 10, 64, 64, 0x80FFFFFFUL, 0, 0, 1, 1, 0); quad(10.5f, 80.25f, 64, 64, 0xFFFFFFFFUL, 0, 0, 1, 1, 0);
    SMP(0, D3DSAMP_MAGFILTER, 2); SMP(0, D3DSAMP_MINFILTER, 2); quad(150, 5, 64, 64, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); quad(80.5f, 80.25f, 64, 64, 0xFFFF80FFUL, 0, 0, 1, 1, 0);
    RS(D3DRS_ALPHABLENDENABLE, 0); settex(0, c); quad(150, 80, 100, 100, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); SMP(0, D3DSAMP_MAGFILTER, 1); SMP(0, D3DSAMP_MINFILTER, 1); quad(255, 80, 60, 60, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); quad(220, 5, 90, 70, 0xFFFFFFFFUL, 1, 0, 0, 1, 0); quad(5, 150, 32, 32, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); quad(40, 150, 32, 32, 0xFFFFFFFFUL, 1, 1, 0, 0, 0);
    rel(a); rel(b); rel(c); settex(0, NULL);
}
static void floorq(float rep) { LV v[4]; int i; for (i = 0; i < 4; i++) { v[i].x = i & 1 ? 8.0f : -8.0f; v[i].z = i & 2 ? 8.0f : -8.0f; v[i].y = 0; v[i].nx = v[i].nz = 0; v[i].ny = 1; v[i].c = 0xFFFFFFFFUL; v[i].u = i & 1 ? rep : 0; v[i].v = i & 2 ? rep : 0; } C(SetFVF, (D, FLV)); C(DrawPrimitiveUP, (D, D3DPT_TRIANGLESTRIP, 2, v, sizeof v[0])); }
static void s_floor(int mag, int mip) { IDirect3DTexture9 *t = tex(mip == 9 ? 3 : 0, 64, 0, D3DFMT_X8R8G8B8); settex(0, t); SMP(0, D3DSAMP_MAGFILTER, mag); SMP(0, D3DSAMP_MINFILTER, mag); SMP(0, D3DSAMP_MIPFILTER, mip == 9 ? 1 : mip); cam(0, 0.6f, 0, -1.5f, 7); floorq(8); rel(t); settex(0, NULL); }
static void s_floor1(void) { s_floor(1, 0); }
static void s_floor2(void) { s_floor(2, 2); }
static void s_floor3(void) { s_floor(1, 9); }
static void s_lit(void)
{
    RS(D3DRS_ZENABLE, 1); RS(D3DRS_LIGHTING, 1); RS(D3DRS_SPECULARENABLE, 1); RS(D3DRS_AMBIENT, 0x202020); RS(D3DRS_CULLMODE, D3DCULL_CCW); RS(D3DRS_COLORVERTEX, 0); material(20);
    TSS(0, D3DTSS_COLOROP, 3); TSS(0, D3DTSS_ALPHAOP, 3); light(0, D3DLIGHT_DIRECTIONAL, 1, 1, 1, 0.5f, -1, 1); cam(0, 0, -1.3f, 0.7f, 5); sphere(1, 0xFFFFFFFFUL);
    C(LightEnable, (D, 0, FALSE)); light(1, D3DLIGHT_POINT, 1, 0.5f, 0.2f, 3, 2, 2); light(3, D3DLIGHT_POINT, 0, 0.5f, 1, -1, -2, 2); cam(0, 0, 1.3f, 0.7f, 5); sphere(1, 0xFFFFFFFFUL);
    C(LightEnable, (D, 1, FALSE)); C(LightEnable, (D, 3, FALSE)); light(2, D3DLIGHT_SPOT, 1, 1, 0.5f, 0, -1.2f, 0); cam(0, 0, 0, -1.2f, 5); sphere(1, 0xFFFFFFFFUL); RS(D3DRS_COLORVERTEX, 1);
}
static void s_z(void) { int i; RS(D3DRS_ZENABLE, 1); TSS(0, D3DTSS_COLOROP, 3); TSS(0, D3DTSS_ALPHAOP, 3); for (i = 0; i < 6; i++) { static const DWORD c[6] = { 0xFFFF4040UL, 0xFF40FF40UL, 0xFF4040FFUL, 0xFFFFFF40UL, 0xFFFF40FFUL, 0xFF40FFFFUL }; cam(1.2f, i * PI / 6, 0, 0, 14 + i * 0.3f); { LV v[4]; int k; for (k = 0; k < 4; k++) { v[k].x = k & 1 ? 6.0f : -6.0f; v[k].y = k & 2 ? 6.0f : -6.0f; v[k].z = 0; v[k].nx = v[k].ny = 0; v[k].nz = -1; v[k].c = c[i]; v[k].u = v[k].v = 0; } C(SetFVF, (D, FLV)); C(DrawPrimitiveUP, (D, D3DPT_TRIANGLESTRIP, 2, v, sizeof v[0])); } } }
static void s_fog(void)
{
    int i; IDirect3DTexture9 *t = tex(0, 64, 0, D3DFMT_X8R8G8B8); settex(0, t); RS(D3DRS_FOGENABLE, 1); RS(D3DRS_FOGCOLOR, 0xC0C0D0); RS(D3DRS_FOGSTART, fd(3)); RS(D3DRS_FOGEND, fd(14)); RS(D3DRS_FOGDENSITY, fd(0.12f)); RS(D3DRS_ZENABLE, 1);
    for (i = 0; i < 4; i++) { D3DVIEWPORT9 v; v.X = (i & 1) * W / 2; v.Y = (i >> 1) * H / 2; v.Width = W / 2; v.Height = H / 2; v.MinZ = 0; v.MaxZ = 1; C(SetViewport, (D, &v)); RS(D3DRS_FOGVERTEXMODE, i == 0 ? 3 : 0); RS(D3DRS_FOGTABLEMODE, i == 0 ? 0 : i == 1 ? 3 : i == 2 ? 1 : 2); cam(0, 0.6f, 0, -1.5f, 7); floorq(8); }
    rel(t); settex(0, NULL);
}
static void s_atest(void) { int i; IDirect3DTexture9 *t = tex(1, 64, 1, D3DFMT_A8R8G8B8); settex(0, t); RS(D3DRS_ALPHATESTENABLE, 1); RS(D3DRS_ALPHAREF, 0x60); for (i = 1; i <= 8; i++) { RS(D3DRS_ALPHAFUNC, i); quad((float)((i - 1) % 4 * 78 + 4), (float)((i - 1) / 4 * 100 + 10), 70, 70, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); } rel(t); settex(0, NULL); }
static void s_blend(void)
{
    int s, d; IDirect3DTexture9 *t = tex(4, 32, 1, D3DFMT_A8R8G8B8), *b = tex(2, 64, 1, D3DFMT_X8R8G8B8); settex(0, b); quad(0, 0, W, H, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); settex(0, t); RS(D3DRS_ALPHABLENDENABLE, 1);
    for (s = 1; s <= 11; s++) for (d = 1; d <= 11; d++) { RS(D3DRS_SRCBLEND, s); RS(D3DRS_DESTBLEND, d); quad((float)((s - 1) * 28 + 6), (float)((d - 1) * 21 + 5), 24, 17, 0xFFC0FFFFUL, 0, 0, 1, 1, 0); }
    rel(t); rel(b); settex(0, NULL);
}
static void s_blendop(void)
{
    int o; IDirect3DTexture9 *t = tex(4, 32, 1, D3DFMT_A8R8G8B8), *b = tex(2, 64, 1, D3DFMT_X8R8G8B8); settex(0, b); quad(0, 0, W, H, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); settex(0, t); RS(D3DRS_ALPHABLENDENABLE, 1); RS(D3DRS_SRCBLEND, 5); RS(D3DRS_DESTBLEND, 6);
    for (o = 1; o <= 5; o++) { RS(D3DRS_BLENDOP, o); quad((float)((o - 1) * 62 + 6), 10, 56, 50, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); }
    RS(D3DRS_BLENDOP, 1); for (o = 0; o < 5; o++) { static const DWORD m[5] = { 1, 2, 4, 7, 9 }; RS(D3DRS_COLORWRITEENABLE, m[o]); quad((float)(o * 62 + 6), 70, 56, 50, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); }
    RS(D3DRS_COLORWRITEENABLE, 15); RS(D3DRS_BLENDFACTOR, 0xFF4080C0UL); RS(D3DRS_SRCBLEND, 14); RS(D3DRS_DESTBLEND, 15); quad(6, 130, 56, 50, 0xFFFFFFFFUL, 0, 0, 1, 1, 0);
    rel(t); rel(b); settex(0, NULL);
}
static void s_ops(void)
{
    int o; IDirect3DTexture9 *t = tex(2, 32, 1, D3DFMT_A8R8G8B8), *q = tex(4, 32, 1, D3DFMT_A8R8G8B8); settex(0, t); settex(1, q); RS(D3DRS_TEXTUREFACTOR, 0x60A0C0E0UL); TSS(1, D3DTSS_TEXCOORDINDEX, 0);
    TSS(0, D3DTSS_COLOROP, 2); TSS(0, D3DTSS_ALPHAOP, 2); TSS(1, D3DTSS_COLORARG1, 2); TSS(1, D3DTSS_COLORARG2, 1); TSS(1, D3DTSS_COLORARG0, 3); TSS(1, D3DTSS_ALPHAARG1, 2); TSS(1, D3DTSS_ALPHAARG2, 1);
    for (o = 2; o <= 26; o++) { if (o == 17 || o == 22 || o == 23) continue; TSS(1, D3DTSS_COLOROP, o); TSS(1, D3DTSS_ALPHAOP, 2); quad((float)((o - 2) % 6 * 52 + 5), (float)((o - 2) / 6 * 46 + 5), 46, 40, 0x80FF8040UL, 0, 0, 1, 1, 0); }
    for (o = 0; o < 5; o++) { static const DWORD a[5] = { 0x12, 0x22, 0x10, 0x32, 3 }; TSS(1, D3DTSS_COLOROP, 2); TSS(1, D3DTSS_COLORARG1, a[o]); quad((float)(o * 30 + 157), 189, 26, 40, 0x80FF8040UL, 0, 0, 1, 1, 0); }
    rel(t); rel(q); settex(0, NULL); settex(1, NULL);
}
static void s_stencil(void)
{
    IDirect3DTexture9 *t = tex(1, 64, 1, D3DFMT_A8R8G8B8); settex(0, t); RS(D3DRS_STENCILENABLE, 1); RS(D3DRS_ZENABLE, 1); RS(D3DRS_ZFUNC, 8); RS(D3DRS_STENCILFUNC, 8); RS(D3DRS_STENCILPASS, 7); RS(D3DRS_STENCILREF, 1); RS(D3DRS_COLORWRITEENABLE, 0); RS(D3DRS_ALPHATESTENABLE, 1); RS(D3DRS_ALPHAREF, 0x40); RS(D3DRS_ALPHAFUNC, 5);
    quad(20, 20, 160, 160, 0xFFFFFFFFUL, 0, 0, 1, 1, 0.5f); quad(100, 60, 160, 160, 0xFFFFFFFFUL, 0, 0, 1, 1, 0.5f); RS(D3DRS_COLORWRITEENABLE, 15); RS(D3DRS_ALPHATESTENABLE, 0); settex(0, NULL); TSS(0, D3DTSS_COLOROP, 3); TSS(0, D3DTSS_ALPHAOP, 3); RS(D3DRS_STENCILPASS, 1);
    RS(D3DRS_STENCILFUNC, 3); RS(D3DRS_STENCILREF, 1); quad(0, 0, W, H, 0xFFFF8000UL, 0, 0, 1, 1, 0.5f); RS(D3DRS_STENCILREF, 2); quad(0, 0, W, H, 0xFF00C0FFUL, 0, 0, 1, 1, 0.5f); rel(t);
}
static void s_rtt(void)
{
    IDirect3DTexture9 *r = NULL, *t = tex(0, 64, 1, D3DFMT_A8R8G8B8); IDirect3DSurface9 *s = NULL; HRESULT h; RECT a, b; int k; static const int fm[4] = { D3DFMT_A8R8G8B8, D3DFMT_R5G6B5, D3DFMT_X1R5G5B5, D3DFMT_X8R8G8B8 };
    for (k = 0; k < 4; k++) {
        h = C(CreateTexture, (D, 128, 128, 1, D3DUSAGE_RENDERTARGET, (D3DFORMAT)fm[k], D3DPOOL_DEFAULT, &r, NULL)); fprintf(f, "render target texture %d: %08lx\r\n", fm[k], h); if (h) continue;
        r->lpVtbl->GetSurfaceLevel(r, 0, &s); C(SetRenderTarget, (D, 0, s)); C(SetDepthStencilSurface, (D, NULL)); C(Clear, (D, 0, NULL, D3DCLEAR_TARGET, 0x00800000UL, 1, 0)); settex(0, t); quad(16, 16, 64, 64, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); quad(70, 60, 40, 40, 0xC0FF8080UL, 0, 0, 1, 1, 0);
        C(SetRenderTarget, (D, 0, g_rt)); settex(0, r); RS(D3DRS_ALPHABLENDENABLE, 1); RS(D3DRS_SRCBLEND, 5); RS(D3DRS_DESTBLEND, 6); SMP(0, D3DSAMP_MAGFILTER, 2); SMP(0, D3DSAMP_MINFILTER, 2); quad((float)(k * 78 + 4), 5, 74, 74, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); RS(D3DRS_ALPHABLENDENABLE, 0); SMP(0, D3DSAMP_MAGFILTER, 1); SMP(0, D3DSAMP_MINFILTER, 1); settex(0, NULL);
        SetRect(&a, 0, 0, 128, 128); SetRect(&b, k * 78 + 4, 85, k * 78 + 74, 150); h = C(StretchRect, (D, s, &a, g_rt, &b, D3DTEXF_POINT)); if (h) fprintf(f, "StretchRect: %08lx\r\n", h);
        SetRect(&b, k * 78 + 4, 155, k * 78 + 74, 230); h = C(StretchRect, (D, s, &a, g_rt, &b, D3DTEXF_LINEAR)); if (h) fprintf(f, "StretchRect: %08lx\r\n", h);
        rel(s); rel(r);
    }
    rel(t);
}
static void s_fmts(void)
{
    static const int fm[7] = { D3DFMT_A8R8G8B8, D3DFMT_R5G6B5, D3DFMT_A1R5G5B5, D3DFMT_A4R4G4B4, D3DFMT_L8, D3DFMT_A8, D3DFMT_A8L8 }; int i; RS(D3DRS_ALPHABLENDENABLE, 1); RS(D3DRS_SRCBLEND, 5); RS(D3DRS_DESTBLEND, 6);
    for (i = 0; i < 7; i++) { IDirect3DTexture9 *t = tex(1, 64, 1, fm[i]), *u = tex(2, 64, 1, fm[i]); settex(0, t); quad((float)(i % 4 * 78 + 4), (float)(i / 4 * 78 + 4), 72, 36, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); settex(0, u); quad((float)(i % 4 * 78 + 4), (float)(i / 4 * 78 + 42), 72, 36, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); settex(0, NULL); rel(t); rel(u); }
}
static void s_dxt(void)
{
    static const DWORD fm[3] = { MAKEFOURCC('D', 'X', 'T', '1'), MAKEFOURCC('D', 'X', 'T', '3'), MAKEFOURCC('D', 'X', 'T', '5') }; int i, x, y, k; RS(D3DRS_ALPHABLENDENABLE, 1); RS(D3DRS_SRCBLEND, 5); RS(D3DRS_DESTBLEND, 6); srand(5);
    for (i = 0; i < 3; i++) {
        IDirect3DTexture9 *t = NULL; D3DLOCKED_RECT lr; HRESULT h = C(CreateTexture, (D, 64, 64, 1, 0, (D3DFORMAT)fm[i], D3DPOOL_MANAGED, &t, NULL)); if (h) { fprintf(f, "DXT %d: %08lx\r\n", i, h); continue; }
        t->lpVtbl->LockRect(t, 0, &lr, NULL, 0);
        for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) { BYTE *b = (BYTE *)lr.pBits + y * lr.Pitch + x * (i ? 16 : 8); if (i) for (k = 0; k < 8; k++) *b++ = (BYTE)(rand() >> 4); { WORD *w = (WORD *)b; w[0] = p565(texel(2, x * 4, y * 4, 64)); w[1] = (WORD)(rand() * 7); w[2] = (WORD)rand(); w[3] = (WORD)(rand() * 3); } }
        t->lpVtbl->UnlockRect(t, 0); settex(0, t); quad((float)(i * 100 + 10), 10, 90, 90, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); quad((float)(i * 100 + 10), 110, 64, 64, 0xFFFFFFFFUL, 0, 0, 1, 1, 0); settex(0, NULL); rel(t);
    }
}
static void s_wrap(void)
{
    int m, l; IDirect3DTexture9 *t = tex(3, 16, 1, D3DFMT_X8R8G8B8), *u = tex(2, 16, 1, D3DFMT_X8R8G8B8);
    for (l = 1; l <= 2; l++) for (m = 1; m <= 5; m++) { SMP(0, D3DSAMP_ADDRESSU, m); SMP(0, D3DSAMP_ADDRESSV, m); SMP(0, D3DSAMP_BORDERCOLOR, 0xFF00FF80UL); SMP(0, D3DSAMP_MAGFILTER, l); SMP(0, D3DSAMP_MINFILTER, l); settex(0, t); quad((float)((m - 1) * 63 + 3), (float)((l - 1) * 118 + 3), 58, 54, 0xFFFFFFFFUL, -1.25f, -1.25f, 2.25f, 2.25f, 0); settex(0, u); quad((float)((m - 1) * 63 + 3), (float)((l - 1) * 118 + 60), 58, 54, 0xFFFFFFFFUL, -1.25f, -1.25f, 2.25f, 2.25f, 0); }
    settex(0, NULL); rel(t); rel(u);
}
static void s_texgen(void)
{
    IDirect3DTexture9 *t = tex(2, 64, 0, D3DFMT_X8R8G8B8); D3DMATRIX m; RS(D3DRS_ZENABLE, 1); RS(D3DRS_CULLMODE, D3DCULL_CCW); RS(D3DRS_NORMALIZENORMALS, 1); settex(0, t); SMP(0, D3DSAMP_MAGFILTER, 2); SMP(0, D3DSAMP_MINFILTER, 2);
    TSS(0, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_SPHEREMAP); cam(0.3f, 0.3f, -1.3f, 0.8f, 5); sphere(1, 0xFFFFFFFFUL);
    ident(&m); m._11 = 0.5f; m._22 = -0.5f; m._41 = m._42 = 0.5f; C(SetTransform, (D, D3DTS_TEXTURE0, &m)); TSS(0, D3DTSS_TEXTURETRANSFORMFLAGS, 2); TSS(0, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACENORMAL); cam(0.3f, 0.3f, 1.3f, 0.8f, 5); sphere(1, 0xFFFFFFFFUL);
    TSS(0, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION); cam(0.3f, 0.3f, -1.3f, -1.1f, 5); sphere(1, 0xFFFFFFFFUL);
    ident(&m); m._11 = 3; m._22 = 2; m._31 = 0.25f; m._32 = 0.1f; m._12 = 0.5f; C(SetTransform, (D, D3DTS_TEXTURE0, &m)); TSS(0, D3DTSS_TEXCOORDINDEX, 0); cam(0.3f, 0.3f, 1.3f, -1.1f, 5); sphere(1, 0xFFFFFFFFUL); settex(0, NULL); rel(t); ident(&m); C(SetTransform, (D, D3DTS_TEXTURE0, &m));
}
static void s_cube(void)
{
    IDirect3DCubeTexture9 *t = NULL; int k, x, y; HRESULT h = C(CreateCubeTexture, (D, 32, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &t, NULL)); if (h) { fprintf(f, "cube: %08lx\r\n", h); return; }
    for (k = 0; k < 6; k++) { D3DLOCKED_RECT lr; static const DWORD c[6] = { 0xFF0000, 0x800000, 0xFF00, 0x8000, 0xFF, 0x80 }; t->lpVtbl->LockRect(t, (D3DCUBEMAP_FACES)k, 0, &lr, NULL, 0); for (y = 0; y < 32; y++) for (x = 0; x < 32; x++) ((DWORD *)((BYTE *)lr.pBits + y * lr.Pitch))[x] = c[k] | ((x / 4 + y / 4) & 1 ? 0x404040 : 0) | (x < 6 && y < 6 ? 0xFFFFFF : 0); t->lpVtbl->UnlockRect(t, (D3DCUBEMAP_FACES)k, 0); }
    RS(D3DRS_ZENABLE, 1); RS(D3DRS_CULLMODE, D3DCULL_CCW); C(SetTexture, (D, 0, (IDirect3DBaseTexture9 *)t)); TSS(0, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR); TSS(0, D3DTSS_TEXTURETRANSFORMFLAGS, 3); cam(0.3f, 0.3f, -1.2f, 0, 4); sphere(1, 0xFFFFFFFFUL); TSS(0, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACENORMAL); cam(0.3f, 0.3f, 1.2f, 0, 4); sphere(1, 0xFFFFFFFFUL); settex(0, NULL); rel(t);
}
static void s_lines(void)
{
    TL v[24]; int i; TSS(0, D3DTSS_COLOROP, 3); TSS(0, D3DTSS_ALPHAOP, 3); for (i = 0; i < 24; i++) { float a = i * PI / 12; v[i].x = 80 + (i & 1 ? 0 : 70 * (float)cos(a)); v[i].y = 80 + (i & 1 ? 0 : 70 * (float)sin(a)); v[i].z = 0; v[i].w = 1; v[i].c = i & 1 ? 0xFFFFFFFFUL : 0xFFFF0000UL; v[i].u = v[i].v = 0; }
    C(SetFVF, (D, FTL)); C(DrawPrimitiveUP, (D, D3DPT_LINELIST, 12, v, sizeof v[0])); for (i = 0; i < 10; i++) { v[i].x = 180.0f + i * 14; v[i].y = i & 1 ? 20.0f : 90.0f; v[i].c = i & 1 ? 0xFF00FF00UL : 0xFFFFFF00UL; } C(DrawPrimitiveUP, (D, D3DPT_LINESTRIP, 9, v, sizeof v[0])); for (i = 0; i < 24; i++) { v[i].x = 170.0f + i * 6; v[i].y = 110.0f + (i * 7) % 20; } C(DrawPrimitiveUP, (D, D3DPT_POINTLIST, 24, v, sizeof v[0])); RS(D3DRS_POINTSIZE, fd(6)); for (i = 0; i < 8; i++) { v[i].x = 180.0f + i * 16; v[i].y = 150; } C(DrawPrimitiveUP, (D, D3DPT_POINTLIST, 8, v, sizeof v[0])); RS(D3DRS_POINTSIZE, fd(1));
    v[0].x = 240; v[0].y = 200; for (i = 0; i < 9; i++) { float a = i * PI / 4; v[i + 1].x = 240 + 34 * (float)cos(a); v[i + 1].y = 200 + 34 * (float)sin(a); v[i + 1].c = i & 1 ? 0xFF0080FFUL : 0xFFFF8000UL; } C(DrawPrimitiveUP, (D, D3DPT_TRIANGLEFAN, 8, v, sizeof v[0])); RS(D3DRS_FILLMODE, 2); RS(D3DRS_ZENABLE, 1); cam(0.4f, 0.2f, -2.2f, -1.6f, 6); sphere(1.1f, 0xFFFFFFFFUL);
}
static void s_scis(void) { RECT r; IDirect3DStateBlock9 *b = NULL; IDirect3DTexture9 *t = tex(0, 64, 1, D3DFMT_X8R8G8B8); settex(0, t); RS(D3DRS_SCISSORTESTENABLE, 1); SetRect(&r, 30, 20, 150, 130); C(SetScissorRect, (D, &r)); quad(0, 0, W, H, 0xFFFFFFFFUL, 0, 0, 5, 4, 0); C(BeginStateBlock, (D)); RS(D3DRS_SCISSORTESTENABLE, 0); TSS(0, D3DTSS_COLOROP, 3); settex(0, NULL); C(EndStateBlock, (D, &b)); SetRect(&r, 160, 20, 300, 130); C(SetScissorRect, (D, &r)); C(Clear, (D, 0, NULL, D3DCLEAR_TARGET, 0xFF00FF00UL, 1, 0)); if (b) b->lpVtbl->Apply(b); quad(100, 150, 100, 60, 0xFFFF00FFUL, 0, 0, 1, 1, 0); rel(b); rel(t); }
static void s_clipz(void) { IDirect3DTexture9 *t = tex(0, 64, 0, D3DFMT_X8R8G8B8); float p[4]; settex(0, t); SMP(0, D3DSAMP_MAGFILTER, 2); SMP(0, D3DSAMP_MINFILTER, 2); cam(0, 0.4f, 0, -0.7f, 2); floorq(16); p[0] = 1; p[1] = 0; p[2] = 0; p[3] = 0; C(SetClipPlane, (D, 0, p)); RS(D3DRS_CLIPPLANEENABLE, 1); cam(0, 0.4f, 0, 1.2f, 2); floorq(16); rel(t); settex(0, NULL); }
static void s_two(void) { IDirect3DTexture9 *a = tex(0, 64, 0, D3DFMT_X8R8G8B8), *b = tex(1, 64, 0, D3DFMT_A8R8G8B8); RS(D3DRS_ZENABLE, 1); RS(D3DRS_LIGHTING, 1); material(0); light(0, D3DLIGHT_DIRECTIONAL, 1, 1, 1, 0.3f, -0.5f, 1); RS(D3DRS_AMBIENT, 0x404040); settex(0, a); settex(1, b); TSS(1, D3DTSS_COLOROP, 13); TSS(1, D3DTSS_COLORARG1, 2); TSS(1, D3DTSS_COLORARG2, 1); TSS(1, D3DTSS_TEXCOORDINDEX, 0); SMP(0, D3DSAMP_MAGFILTER, 2); SMP(0, D3DSAMP_MINFILTER, 2); SMP(1, D3DSAMP_MAGFILTER, 2); SMP(1, D3DSAMP_MINFILTER, 2); RS(D3DRS_CULLMODE, D3DCULL_CCW); cam(0.3f, 0.7f, 0, 0, 3.2f); sphere(1.4f, 0xFFFFFFFFUL); settex(0, NULL); settex(1, NULL); rel(a); rel(b); }
/* what 2D games draw: hundreds of upright rectangles - whole, soft, faded, tinted, mirrored, scaled, half a pixel off, over the edge, as list, strip, fan, with indexes - and a sky */
static DWORD g_rnd = 1; static int rnd(int n) { g_rnd = g_rnd * 1103515245UL + 12345; return (int)((g_rnd >> 16) % (DWORD)n); }
static void s_game(void)
{
    IDirect3DTexture9 *t[5]; int i, k, j; TL v[6]; static const WORD ix[2][6] = { { 0, 1, 2, 2, 1, 3 }, { 0, 1, 2, 1, 3, 2 } };
    t[0] = tex(0, 32, 1, D3DFMT_A8R8G8B8); t[1] = tex(1, 64, 1, D3DFMT_A8R8G8B8); t[2] = tex(2, 32, 1, D3DFMT_X8R8G8B8); t[3] = tex(4, 48, 1, D3DFMT_A4R4G4B4); t[4] = tex(3, 16, 1, D3DFMT_A1R5G5B5);
    C(SetFVF, (D, FTL)); g_rnd = 7;
    settex(0, t[1]); TSS(0, D3DTSS_COLOROP, 3); TSS(0, D3DTSS_ALPHAOP, 3); TSS(0, D3DTSS_COLORARG1, 2); TSS(0, D3DTSS_COLORARG2, 0); TSS(0, D3DTSS_ALPHAARG1, 2); TSS(0, D3DTSS_ALPHAARG2, 0);
    for (i = 0; i < 4; i++) { v[i].x = (i & 1) ? W - 0.5f : -0.5f; v[i].y = (i & 2) ? H - 0.5f : -0.5f; v[i].z = 0; v[i].w = 1; v[i].c = (i & 2) ? 0xFFFFE8B0UL : 0xFF4070F0UL; v[i].u = v[i].v = 0; }
    { TL q[4]; q[0] = v[0]; q[1] = v[1]; q[2] = v[3]; q[3] = v[2]; C(DrawPrimitiveUP, (D, D3DPT_TRIANGLEFAN, 2, q, sizeof v[0])); }
    TSS(0, D3DTSS_COLOROP, 4); TSS(0, D3DTSS_ALPHAOP, 4); RS(D3DRS_ALPHABLENDENABLE, 1); RS(D3DRS_SRCBLEND, 5); RS(D3DRS_DESTBLEND, 6); RS(D3DRS_ALPHATESTENABLE, 1); RS(D3DRS_ALPHAREF, 1); RS(D3DRS_ALPHAFUNC, 7);
    for (i = 0; i < 260; i++) {
        static const int ts[5] = { 32, 64, 32, 48, 16 }; int w, h, x, y, flip = rnd(8), n; DWORD c; float off = rnd(5) ? 0.5f : 0.0f;
        k = rnd(5); n = ts[k]; settex(0, t[k]); w = h = n; if (!rnd(6)) { w = n / 2 + rnd(n); h = n / 2 + rnd(n); }
        x = rnd(W + 40) - 40; y = rnd(H + 40) - 40; c = rnd(3) ? 0xFFFFFFFFUL : rnd(2) ? ((DWORD)rnd(256) << 24) | 0xFFFFFFUL : ((DWORD)rnd(256) << 24) | ((DWORD)rnd(256) << 16) | ((DWORD)rnd(256) << 8) | (DWORD)rnd(256);
        j = rnd(4); SMP(0, D3DSAMP_MAGFILTER, 1 + (j & 1)); SMP(0, D3DSAMP_MINFILTER, 1 + (j & 1)); SMP(0, D3DSAMP_ADDRESSU, j & 2 ? 3 : 1); SMP(0, D3DSAMP_ADDRESSV, j & 2 ? 3 : 1);
        RS(D3DRS_ALPHABLENDENABLE, rnd(7) != 0); RS(D3DRS_CULLMODE, rnd(9) ? 1 : 2 + rnd(2));
        { static const BYTE bl[6][2] = { { 5, 6 }, { 2, 2 }, { 5, 2 }, { 2, 6 }, { 1, 3 }, { 1, 4 } }; int q = rnd(3) ? 0 : rnd(6); RS(D3DRS_SRCBLEND, bl[q][0]); RS(D3DRS_DESTBLEND, bl[q][1]); }
        for (j = 0; j < 4; j++) { v[j].x = x + (j & 1 ? w : 0) - off; v[j].y = y + (j & 2 ? h : 0) - off; v[j].z = 0; v[j].w = 1; v[j].c = c; v[j].u = ((j & 1) != 0) ^ (flip == 1) ? 1.0f : 0.0f; v[j].v = ((j & 2) != 0) ^ (flip == 2) ? 1.0f : 0.0f; if (flip == 3) { float q = v[j].u; v[j].u = v[j].v; v[j].v = q; } if (flip == 4) v[j].c = (j & 1) ? 0xFFFFFFFFUL : 0x80FF8040UL; }
        switch (i % 4) {
        case 0: C(DrawPrimitiveUP, (D, D3DPT_TRIANGLESTRIP, 2, v, sizeof v[0])); break;
        case 1: C(DrawIndexedPrimitiveUP, (D, D3DPT_TRIANGLELIST, 0, 4, 2, ix[0], D3DFMT_INDEX16, v, sizeof v[0])); break;
        case 2: C(DrawIndexedPrimitiveUP, (D, D3DPT_TRIANGLELIST, 0, 4, 2, ix[1], D3DFMT_INDEX16, v, sizeof v[0])); break;
        default: { TL q[6]; for (j = 0; j < 6; j++) q[j] = v[ix[0][j]]; C(DrawPrimitiveUP, (D, D3DPT_TRIANGLELIST, 2, q, sizeof v[0])); }
        }
    }
    settex(0, NULL); for (i = 0; i < 5; i++) rel(t[i]);
}
static const struct { const char *n; void (*f)(void); } g_s[] = { { "gouraud and flat triangle", s_tri }, { "sprites", s_sprite }, { "floor, point, no mip maps", s_floor1 }, { "floor, trilinear", s_floor2 }, { "floor, which mip level", s_floor3 }, { "three kinds of light", s_lit },
    { "depth", s_z }, { "fog: vertex, table linear, exp, exp2", s_fog }, { "alpha test functions", s_atest }, { "blend factors", s_blend }, { "blend operations, write masks", s_blendop }, { "texture stage operations", s_ops }, { "stencil", s_stencil }, { "render to texture, StretchRect", s_rtt },
    { "texture formats", s_fmts }, { "DXT", s_dxt }, { "address modes", s_wrap }, { "texture coordinate generation", s_texgen }, { "cube map", s_cube }, { "lines, points, fan, wire frame", s_lines }, { "scissor, state block", s_scis }, { "near plane, user clip plane", s_clipz }, { "two textures, light", s_two }, { "a 2D game", s_game } };
static void save(int n)
{
    D3DLOCKED_RECT lr; char p[300]; FILE *o; BITMAPFILEHEADER bf; BITMAPINFOHEADER bi; int y, x; BYTE row[W * 3]; HRESULT h = C(GetRenderTargetData, (D, g_rt, g_sys));
    if (h || g_sys->lpVtbl->LockRect(g_sys, &lr, NULL, D3DLOCK_READONLY)) { fprintf(f, "read back: %08lx\r\n", h); return; }
    sprintf(p, "%s\\D9%02d.BMP", g_dir, n); o = fopen(p, "wb"); if (!o) return;
    memset(&bf, 0, sizeof bf); bf.bfType = 0x4D42; bf.bfOffBits = 54; bf.bfSize = 54 + sizeof row * H; memset(&bi, 0, sizeof bi); bi.biSize = 40; bi.biWidth = W; bi.biHeight = H; bi.biPlanes = 1; bi.biBitCount = 24; fwrite(&bf, 14, 1, o); fwrite(&bi, 40, 1, o);
    for (y = H - 1; y >= 0; y--) { BYTE *q = (BYTE *)lr.pBits + y * lr.Pitch; for (x = 0; x < W; x++) memcpy(row + x * 3, q + x * 4, 3); fwrite(row, sizeof row, 1, o); }
    fclose(o); g_sys->lpVtbl->UnlockRect(g_sys);
}
int main(int ac, char **av)
{
    WNDCLASSA wc; HMODULE m; IDirect3D9 *(WINAPI *mk)(UINT); IDirect3D9 *d; D3DPRESENT_PARAMETERS pp; HRESULT h; D3DCAPS9 c; D3DADAPTER_IDENTIFIER9 id; IDirect3DSurface9 *z = NULL; int i, only = ac > 3 ? atoi(av[3]) : -1; char p[300]; MSG q;
    if (ac < 2) return 1;
    lstrcpyA(g_dir, av[1]); sprintf(p, "%s\\D9TEST.TXT", g_dir); f = fopen(p, "wb"); if (!f) return 2;
    m = LoadLibraryA(ac > 2 ? av[2] : "d3d9.dll"); mk = m ? (IDirect3D9 *(WINAPI *)(UINT))GetProcAddress(m, "Direct3DCreate9") : NULL; if (!mk) { fprintf(f, "no Direct3DCreate9: error %lu\r\n", GetLastError()); return 3; }
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = wp; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "RexD9"; RegisterClassA(&wc); g_w = CreateWindowExA(0, "RexD9", "D9TEST", WS_POPUP | WS_VISIBLE, 0, 0, W * 2, H * 2, NULL, NULL, wc.hInstance, NULL);
    d = mk(32); if (!d) { fprintf(f, "Direct3DCreate9: NULL\r\n"); return 4; }
    d->lpVtbl->GetAdapterIdentifier(d, 0, 0, &id); fprintf(f, "%s - %s\r\n", id.Driver, id.Description);
    memset(&pp, 0, sizeof pp); pp.Windowed = TRUE; pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.BackBufferFormat = D3DFMT_X8R8G8B8; pp.BackBufferWidth = W; pp.BackBufferHeight = H; pp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
    h = d->lpVtbl->CreateDevice(d, 0, D3DDEVTYPE_HAL, g_w, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &D); fprintf(f, "CreateDevice: %08lx\r\n", h); if (h) { fclose(f); return 5; }
    C(GetDeviceCaps, (D, &c)); fprintf(f, "caps: Raster %08lx Texture %08lx Filter %08lx Ops %08lx Misc %08lx vs %08lx ps %08lx\r\n", c.RasterCaps, c.TextureCaps, c.TextureFilterCaps, c.TextureOpCaps, c.PrimitiveMiscCaps, c.VertexShaderVersion, c.PixelShaderVersion);
    h = C(CreateRenderTarget, (D, W, H, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &g_rt, NULL)); if (h) fprintf(f, "CreateRenderTarget: %08lx\r\n", h);
    C(CreateOffscreenPlainSurface, (D, W, H, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &g_sys, NULL)); C(CreateDepthStencilSurface, (D, W, H, D3DFMT_D24S8, D3DMULTISAMPLE_NONE, 0, TRUE, &z, NULL)); C(GetBackBuffer, (D, 0, 0, D3DBACKBUFFER_TYPE_MONO, &g_bb));
    for (i = 0; i < (int)(sizeof g_s / sizeof g_s[0]); i++) {
        LARGE_INTEGER t0, t1, fr; if (only >= 0 && i != only) continue;
        C(SetRenderTarget, (D, 0, g_rt)); C(SetDepthStencilSurface, (D, z)); C(BeginScene, (D)); base(); QueryPerformanceCounter(&t0); g_s[i].f(); QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&fr); C(EndScene, (D));
        fprintf(f, "%2d %-42s %8.2f ms\r\n", i, g_s[i].n, (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)fr.QuadPart); fflush(f); save(i);
        C(StretchRect, (D, g_rt, NULL, g_bb, NULL, D3DTEXF_NONE)); C(Present, (D, NULL, NULL, NULL, NULL)); while (PeekMessageA(&q, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&q); if (ac > 4) Sleep(atoi(av[4]));
    }
    rel(g_bb); rel(z); rel(g_sys); rel(g_rt); fprintf(f, "device references left: %lu\r\n", D->lpVtbl->Release(D)); fprintf(f, "Direct3D references left: %lu\r\n", d->lpVtbl->Release(d)); fclose(f);
    return 0;
}
