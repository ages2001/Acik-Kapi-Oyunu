/* d9play.c - draws a picture that REX_DXREC recorded (src/dx/dxrec.c), again and again
 *     D9PLAY.EXE FILE OUT.BMP [DLL [ROUNDS]]
 * with the DLL named (default, or -: d3d9.dll).  OUT.BMP is what came out,
 * OUT.TXT how long a round took: by the clock, and of the process's own time.
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test) */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#pragma pack(push, 4)
#include <d3d9.h>
#pragma pack(pop)
#include "../dx/dxrec.h"
#define C(m, a) D->lpVtbl->m a
static IDirect3DDevice9 *D; static BYTE *g_b; static DWORD g_n;
static IDirect3DTexture9 *g_tex[512];
typedef struct { const RECDRAW *h; IDirect3DVertexBuffer9 *vb[16]; IDirect3DIndexBuffer9 *ib; IDirect3DVertexDeclaration9 *decl; } CALL;
static CALL g_c[4096]; static int g_nc; static struct { const RECCLEAR *q; int at; } g_cl[64]; static int g_ncl;
static DWORD g_rs[210], g_tss[8][33], g_smp[8][14];
static int g_dec3n;                              /* this Direct3D takes normals of 3 x 10 bits */
/* a stream whose normals are packed in a way this Direct3D does not know: as three floats, behind the vertex */
static BYTE *unpack(const BYTE *p, DWORD verts, UINT *st, WORD at)
{
    UINT n = *st, i; BYTE *q = (BYTE *)malloc(verts * (n + 12)); if (!q) return NULL;
    for (i = 0; i < verts; i++) {
        DWORD v = *(const DWORD *)(p + i * n + at); float *f = (float *)(q + i * (n + 12) + n); memcpy(q + i * (n + 12), p + i * n, n);
        f[0] = (float)((long)(v << 22) >> 22) / 511.0f; f[1] = (float)((long)(v << 12) >> 22) / 511.0f; f[2] = (float)((long)(v << 2) >> 22) / 511.0f;
    }
    *st = n + 12; return q;
}
static double cpu(void)
{
    FILETIME c, e, k, u; ULARGE_INTEGER a, b;
    if (!GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u)) return 0;
    a.LowPart = k.dwLowDateTime; a.HighPart = k.dwHighDateTime; b.LowPart = u.dwLowDateTime; b.HighPart = u.dwHighDateTime; return ((double)(__int64)a.QuadPart + (double)(__int64)b.QuadPart) / 10000.0;
}
static double now(void) { LARGE_INTEGER t, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (double)t.QuadPart * 1000.0 / (double)f.QuadPart; }
static void prepare(void)
{
    DWORD o; int nt = 0, k; BYTE *p; void *w;
    for (o = 0; o + 8 <= g_n; ) {
        DWORD tag = *(DWORD *)(g_b + o), n = *(DWORD *)(g_b + o + 4); BYTE *q = g_b + o + 8; o += 8 + n;
        if (tag == REC_CLEAR && g_ncl < 64) { g_cl[g_ncl].q = (RECCLEAR *)q; g_cl[g_ncl++].at = g_nc; }
        else if (tag == REC_TEX && nt < 512) {
            RECTEX *h = (RECTEX *)q; DWORD l; IDirect3DTexture9 *t = NULL; p = q + sizeof *h;
            C(CreateTexture, (D, h->w, h->h, h->levels, 0, (D3DFORMAT)h->fmt, D3DPOOL_MANAGED, &t, NULL)); g_tex[nt++] = t;
            for (l = 0; l < h->levels; l++) {
                DWORD pitch = ((DWORD *)p)[0], rows = ((DWORD *)p)[1], y; D3DLOCKED_RECT r; p += 8;
                if (t && t->lpVtbl->LockRect(t, l, &r, NULL, 0) == D3D_OK) { for (y = 0; y < rows; y++) memcpy((BYTE *)r.pBits + y * r.Pitch, p + y * pitch, pitch < (DWORD)r.Pitch ? pitch : (DWORD)r.Pitch); t->lpVtbl->UnlockRect(t, l); }
                p += pitch * rows;
            }
        } else if (tag == REC_DRAW && g_nc < 4096) {
            RECDRAW *h = (RECDRAW *)q; CALL *c = &g_c[g_nc++]; static const D3DVERTEXELEMENT9 end = { 0xFF, 0, 17, 0, 0, 0 }; D3DVERTEXELEMENT9 e[25]; c->h = h; p = q + sizeof *h;
            
            for (k = 0; k < 16; k++) if (h->stride[k]) {
                DWORD z = h->verts * h->stride[k], z0 = z; const BYTE *from = p; int j; for (j = 0; j < h->nel; j++) if (h->el[j].Stream == k && h->el[j].Type == 14 && !g_dec3n) { from = unpack(p, h->verts, &h->stride[k], h->el[j].Offset); h->el[j].Type = 2; h->el[j].Offset = (WORD)(h->stride[k] - 12); z = h->verts * h->stride[k]; }
                C(CreateVertexBuffer, (D, z, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &c->vb[k], NULL)); if (c->vb[k]->lpVtbl->Lock(c->vb[k], 0, 0, &w, 0) == D3D_OK) { if (from) memcpy(w, from, z); c->vb[k]->lpVtbl->Unlock(c->vb[k]); }
                p += z0;
            }
            memcpy(e, h->el, h->nel * sizeof e[0]); e[h->nel] = end; C(CreateVertexDeclaration, (D, e, &c->decl));
            if (h->idxn) { DWORD z = h->idxn * h->isz; C(CreateIndexBuffer, (D, z, D3DUSAGE_WRITEONLY, h->isz == 4 ? D3DFMT_INDEX32 : D3DFMT_INDEX16, D3DPOOL_MANAGED, &c->ib, NULL)); if (c->ib->lpVtbl->Lock(c->ib, 0, 0, &w, 0) == D3D_OK) { memcpy(w, p, z); c->ib->lpVtbl->Unlock(c->ib); } }
        }
    }
}
static void draw(void)
{
    int i, k, s, cl = 0;
    C(BeginScene, (D));
    for (i = 0; i <= g_nc; i++) {
        const CALL *c = &g_c[i]; const RECDRAW *h;
        for (; cl < g_ncl && g_cl[cl].at <= i; cl++) { const RECCLEAR *q = g_cl[cl].q; D3DRECT r; r.x1 = q->r.left; r.y1 = q->r.top; r.x2 = q->r.right; r.y2 = q->r.bottom; C(Clear, (D, 1, &r, q->flags, q->color, q->z, q->stencil)); }
        if (i == g_nc) break;
        h = c->h;
        for (k = 7; k < 210; k++) if (h->rs[k] != g_rs[k]) { C(SetRenderState, (D, (D3DRENDERSTATETYPE)k, h->rs[k])); g_rs[k] = h->rs[k]; }
        for (s = 0; s < 8; s++) {
            for (k = 1; k < 33; k++) if (h->tss[s][k] != g_tss[s][k]) { C(SetTextureStageState, (D, s, (D3DTEXTURESTAGESTATETYPE)k, h->tss[s][k])); g_tss[s][k] = h->tss[s][k]; }
            for (k = 1; k < 14; k++) if (h->smp[s][k] != g_smp[s][k]) { C(SetSamplerState, (D, s, (D3DSAMPLERSTATETYPE)k, h->smp[s][k])); g_smp[s][k] = h->smp[s][k]; }
            C(SetTexture, (D, s, (IDirect3DBaseTexture9 *)(h->tex[s] >= 0 ? g_tex[h->tex[s]] : NULL)));
        }
        C(SetViewport, (D, &h->vp)); C(SetTransform, (D, D3DTS_VIEW, &h->xf[0])); C(SetTransform, (D, D3DTS_PROJECTION, &h->xf[1]));
        for (k = 0; k < 8; k++) C(SetTransform, (D, (D3DTRANSFORMSTATETYPE)(16 + k), &h->xf[2 + k])); for (k = 0; k < 4; k++) C(SetTransform, (D, (D3DTRANSFORMSTATETYPE)(256 + k), &h->xf[10 + k]));
        C(SetMaterial, (D, &h->mat)); for (k = 0; k < 8; k++) { if (k < h->nlights) C(SetLight, (D, k, &h->light[k])); C(LightEnable, (D, k, k < h->nlights)); }
        C(SetVertexDeclaration, (D, c->decl)); for (k = 0; k < 16; k++) if (c->vb[k]) C(SetStreamSource, (D, k, c->vb[k], 0, h->stride[k]));
        if (h->idxn) { C(SetIndices, (D, c->ib)); C(DrawIndexedPrimitive, (D, (D3DPRIMITIVETYPE)h->prim, -(INT)h->first, h->first, h->verts, 0, h->count)); }
        else C(DrawPrimitive, (D, (D3DPRIMITIVETYPE)h->prim, 0, h->count));
    }
    C(EndScene, (D));
}
static void save(const char *fn, IDirect3DSurface9 *s, int w, int h)
{
    FILE *f = fopen(fn, "wb"); BITMAPFILEHEADER a; BITMAPINFOHEADER b; D3DLOCKED_RECT r; int y, x; if (!f) return;
    memset(&a, 0, sizeof a); memset(&b, 0, sizeof b); a.bfType = 0x4D42; a.bfOffBits = 54; b.biSize = 40; b.biWidth = w; b.biHeight = h; b.biPlanes = 1; b.biBitCount = 24; b.biSizeImage = ((w * 3 + 3) & ~3) * h; a.bfSize = 54 + b.biSizeImage;
    fwrite(&a, 14, 1, f); fwrite(&b, 40, 1, f);
    if (s->lpVtbl->LockRect(s, &r, NULL, D3DLOCK_READONLY) == D3D_OK) {
        for (y = h - 1; y >= 0; y--) { static BYTE q[8192]; const DWORD *p = (DWORD *)((BYTE *)r.pBits + y * r.Pitch); for (x = 0; x < w; x++) { q[x * 3] = (BYTE)p[x]; q[x * 3 + 1] = (BYTE)(p[x] >> 8); q[x * 3 + 2] = (BYTE)(p[x] >> 16); } fwrite(q, (w * 3 + 3) & ~3, 1, f); }
        s->lpVtbl->UnlockRect(s);
    }
    fclose(f);
}
int main(int argc, char **argv)
{
    FILE *f; HMODULE m; IDirect3D9 *(WINAPI *mk)(UINT); IDirect3D9 *o; D3DPRESENT_PARAMETERS pp; HWND w; HRESULT hr; DWORD *h; int i, k, rounds; IDirect3DSurface9 *rt = NULL, *ds = NULL, *sys = NULL; char txt[300]; double t0, c0, best = 1e9, bc = 1e9;
    if (argc < 3 || (f = fopen(argv[1], "rb")) == NULL) { printf("D9PLAY FILE OUT.BMP [DLL [ROUNDS]]\n"); return 1; }
    fseek(f, 0, SEEK_END); g_n = ftell(f); fseek(f, 0, SEEK_SET); g_b = (BYTE *)VirtualAlloc(NULL, g_n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!g_b || fread(g_b, 1, g_n, f) != g_n) return 2; fclose(f);
    strcpy(txt, argv[2]); strcpy(txt + strlen(txt) - 3, "TXT"); if ((f = fopen(txt, "w")) == NULL) return 3;
    m = LoadLibraryA(argc > 3 && strcmp(argv[3], "-") ? argv[3] : "d3d9.dll"); mk = m ? (IDirect3D9 *(WINAPI *)(UINT))GetProcAddress(m, "Direct3DCreate9") : NULL; if (!mk || (o = mk(32)) == NULL) { fprintf(f, "no Direct3D 9 (error %lu)\n", GetLastError()); return 4; }
    h = (DWORD *)(g_b + 8); w = CreateWindowA("STATIC", "D9PLAY", WS_OVERLAPPEDWINDOW, 0, 0, 200, 100, NULL, NULL, NULL, NULL); rounds = argc > 4 ? atoi(argv[4]) : 5;
    memset(&pp, 0, sizeof pp); pp.Windowed = TRUE; pp.hDeviceWindow = w; pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.BackBufferFormat = D3DFMT_UNKNOWN; pp.BackBufferWidth = 16; pp.BackBufferHeight = 16;
    hr = o->lpVtbl->CreateDevice(o, 0, D3DDEVTYPE_HAL, w, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &D); if (hr != D3D_OK) { fprintf(f, "CreateDevice: %08lx\n", hr); return 5; }
    hr = C(CreateRenderTarget, (D, h[0], h[1], (D3DFORMAT)h[2], D3DMULTISAMPLE_NONE, 0, FALSE, &rt, NULL)); if (hr == D3D_OK) hr = C(CreateDepthStencilSurface, (D, h[0], h[1], (D3DFORMAT)(h[3] ? h[3] : D3DFMT_D24S8), D3DMULTISAMPLE_NONE, 0, FALSE, &ds, NULL));
    if (hr == D3D_OK) hr = C(CreateOffscreenPlainSurface, (D, h[0], h[1], (D3DFORMAT)h[2], D3DPOOL_SYSTEMMEM, &sys, NULL)); if (hr != D3D_OK) { fprintf(f, "surfaces %lux%lu format %lu / %lu: %08lx\n", h[0], h[1], h[2], h[3], hr); return 6; }
    C(SetRenderTarget, (D, 0, rt)); C(SetDepthStencilSurface, (D, ds));
    for (k = 7; k < 210; k++) C(GetRenderState, (D, (D3DRENDERSTATETYPE)k, &g_rs[k]));
    for (i = 0; i < 8; i++) { for (k = 1; k < 33; k++) C(GetTextureStageState, (D, i, (D3DTEXTURESTAGESTATETYPE)k, &g_tss[i][k])); for (k = 1; k < 14; k++) C(GetSamplerState, (D, i, (D3DSAMPLERSTATETYPE)k, &g_smp[i][k])); }
    { D3DCAPS9 cp; g_dec3n = C(GetDeviceCaps, (D, &cp)) == D3D_OK && (cp.DeclTypes & 0x80); fprintf(f, "packed normals: %s (vertex types %lx)\n", g_dec3n ? "as recorded" : "unpacked", cp.DeclTypes); }
    prepare();
    for (i = 0; i < rounds; i++) { double t, c; t0 = now(); c0 = cpu(); draw(); t = now() - t0; c = cpu() - c0; if (t < best) best = t; if (i && c < bc) bc = c; fprintf(f, "round %d: %.1f ms, processor %.1f ms\n", i, t, c); fflush(f); }
    if (rounds > 3) { t0 = now(); c0 = cpu(); for (i = 0; i < rounds; i++) draw(); fprintf(f, "%d rounds: %.2f ms each, processor %.2f ms each\n", rounds, (now() - t0) / rounds, (cpu() - c0) / rounds); }
    fprintf(f, "%lux%lu, %d draw calls, %d clears, best round %.1f ms\n", h[0], h[1], g_nc, g_ncl, best);
    hr = C(GetRenderTargetData, (D, rt, sys)); if (hr != D3D_OK) fprintf(f, "GetRenderTargetData: %08lx\n", hr); else save(argv[2], sys, (int)h[0], (int)h[1]);
    fclose(f); return 0;
}
