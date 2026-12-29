/* d8call.h - Direct3D 8 without its header (Open Watcom has none), in the words of Direct3D 9
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test)
 *
 * D9TEST's scenes and RWTEST call a version 9 device through C(Method, (args)).
 * With this header the same scenes run on a version 8 device: each x8_Method
 * calls the version 8 method by its place in the table and does what differs -
 * filters and addressing are texture stage states, the vertex format is a
 * vertex shader handle, render target and depth buffer are set together. */
#ifndef D8CALL_H
#define D8CALL_H
#pragma disable_message(202)
#define V8(o, n, T) ((T)(*(void ***)(o))[n])
#ifdef __WATCOMC__
#ifndef DWORD_PTR
#define DWORD_PTR DWORD
#endif
#endif
typedef HRESULT (WINAPI *X0)(void *); typedef HRESULT (WINAPI *X1)(void *, DWORD_PTR); typedef HRESULT (WINAPI *X2)(void *, DWORD_PTR, DWORD_PTR); typedef HRESULT (WINAPI *X3)(void *, DWORD_PTR, DWORD_PTR, DWORD_PTR); typedef HRESULT (WINAPI *X4)(void *, DWORD_PTR, DWORD_PTR, DWORD_PTR, DWORD_PTR);
typedef HRESULT (WINAPI *X5)(void *, DWORD_PTR, DWORD_PTR, DWORD_PTR, DWORD_PTR, DWORD_PTR); typedef HRESULT (WINAPI *X6)(void *, DWORD_PTR, DWORD_PTR, DWORD_PTR, DWORD_PTR, DWORD_PTR, DWORD_PTR); typedef HRESULT (WINAPI *X7)(void *, DWORD_PTR, DWORD_PTR, DWORD_PTR, DWORD_PTR, DWORD_PTR, DWORD_PTR, DWORD_PTR); typedef HRESULT (WINAPI *X8)(void *, DWORD_PTR, DWORD_PTR, DWORD_PTR, DWORD_PTR, DWORD_PTR, DWORD_PTR, DWORD_PTR, DWORD_PTR);
#define P(x) ((DWORD_PTR)(x))                                   /* (as wide as a pointer: the same source is an x64 test) */
static void *x8_rt, *x8_z;
static HRESULT x8_SetRenderState(void *d, DWORD s, DWORD v) { return s > 171 ? 0 : V8(d, 50, X2)(d, s, v); }                    /* (scissor test, two sided stencil, blend factor: version 9) */
static HRESULT x8_SetTextureStageState(void *d, DWORD i, DWORD s, DWORD v) { return V8(d, 63, X3)(d, i, s, v); }
static HRESULT x8_SetSamplerState(void *d, DWORD i, DWORD s, DWORD v) { static const BYTE t[11] = { 0, 13, 14, 25, 15, 16, 17, 18, 19, 20, 21 }; return s > 10 ? 0 : V8(d, 63, X3)(d, i, t[s], v); }
static HRESULT x8_SetFVF(void *d, DWORD f) { return V8(d, 76, X1)(d, f); }
static HRESULT x8_DrawPrimitiveUP(void *d, DWORD t, DWORD n, const void *v, DWORD st) { return V8(d, 72, X4)(d, t, n, P(v), st); }
static HRESULT x8_DrawIndexedPrimitiveUP(void *d, DWORD t, DWORD m, DWORD nv, DWORD n, const void *ix, DWORD fm, const void *v, DWORD st) { return V8(d, 73, X8)(d, t, m, nv, n, P(ix), fm, P(v), st); }
static HRESULT x8_DrawPrimitive(void *d, DWORD t, DWORD s, DWORD n) { return V8(d, 70, X3)(d, t, s, n); }
static HRESULT x8_DrawIndexedPrimitive(void *d, DWORD t, INT base, DWORD m, DWORD nv, DWORD s, DWORD n) { void *ib = NULL; UINT b = 0; V8(d, 86, X2)(d, P(&ib), P(&b)); if (b != (UINT)base) V8(d, 85, X2)(d, P(ib), base); if (ib) V8(ib, 2, X0)(ib); return V8(d, 71, X5)(d, t, m, nv, s, n); }
static HRESULT x8_CreateTexture(void *d, DWORD w, DWORD h, DWORD l, DWORD u, DWORD f, DWORD p, void *o, void *z) { (void)z; return V8(d, 20, X7)(d, w, h, l, u, f, p, P(o)); }
static HRESULT x8_CreateCubeTexture(void *d, DWORD w, DWORD l, DWORD u, DWORD f, DWORD p, void *o, void *z) { (void)z; return V8(d, 22, X6)(d, w, l, u, f, p, P(o)); }
static HRESULT x8_CreateVertexBuffer(void *d, DWORD n, DWORD u, DWORD fvf, DWORD p, void *o, void *z) { (void)z; return V8(d, 23, X5)(d, n, u, fvf, p, P(o)); }
static HRESULT x8_CreateIndexBuffer(void *d, DWORD n, DWORD u, DWORD f, DWORD p, void *o, void *z) { (void)z; return V8(d, 24, X5)(d, n, u, f, p, P(o)); }
static HRESULT x8_SetStreamSource(void *d, DWORD i, void *b, DWORD off, DWORD st) { (void)off; return V8(d, 83, X3)(d, i, P(b), st); }
static HRESULT x8_SetIndices(void *d, void *b) { return V8(d, 85, X2)(d, P(b), 0); }
static HRESULT x8_SetTexture(void *d, DWORD i, void *t) { return V8(d, 61, X2)(d, i, P(t)); }
static HRESULT x8_SetTransform(void *d, DWORD t, const void *m) { return V8(d, 37, X2)(d, t, P(m)); }
static HRESULT x8_LightEnable(void *d, DWORD i, DWORD on) { return V8(d, 46, X2)(d, i, on); }
static HRESULT x8_SetLight(void *d, DWORD i, const void *l) { return V8(d, 44, X2)(d, i, P(l)); }
static HRESULT x8_SetMaterial(void *d, const void *m) { return V8(d, 42, X1)(d, P(m)); }
static HRESULT x8_SetViewport(void *d, const void *v) { return V8(d, 40, X1)(d, P(v)); }
static HRESULT x8_SetClipPlane(void *d, DWORD i, const float *p) { return V8(d, 48, X2)(d, i, P(p)); }
static HRESULT x8_Clear(void *d, DWORD n, const void *r, DWORD fl, DWORD c, float z, DWORD s) { typedef HRESULT (WINAPI *F)(void *, DWORD, const void *, DWORD, DWORD, float, DWORD); return V8(d, 36, F)(d, n, r, fl, c, z, s); }
static HRESULT x8_SetRenderTarget(void *d, DWORD i, void *s) { (void)i; x8_rt = s; return V8(d, 31, X2)(d, P(x8_rt), P(x8_z)); }
static HRESULT x8_SetDepthStencilSurface(void *d, void *z) { x8_z = z; return V8(d, 31, X2)(d, P(x8_rt), P(x8_z)); }
static HRESULT x8_CreateRenderTarget(void *d, DWORD w, DWORD h, DWORD f, DWORD ms, DWORD q, DWORD lock, void *o, void *z) { (void)z; (void)q; return V8(d, 25, X6)(d, w, h, f, ms, lock, P(o)); }
static HRESULT x8_CreateDepthStencilSurface(void *d, DWORD w, DWORD h, DWORD f, DWORD ms, DWORD q, DWORD dis, void *o, void *z) { (void)z; (void)q; (void)dis; return V8(d, 26, X5)(d, w, h, f, ms, P(o)); }
static HRESULT x8_CreateOffscreenPlainSurface(void *d, DWORD w, DWORD h, DWORD f, DWORD pool, void *o, void *z) { (void)z; (void)pool; return V8(d, 27, X4)(d, w, h, f, P(o)); }
static HRESULT x8_CopyRects(void *d, void *s, const void *r, DWORD n, void *t, const void *p) { return V8(d, 28, X5)(d, P(s), P(r), n, P(t), P(p)); }
static HRESULT x8_GetRenderTargetData(void *d, void *s, void *t) { return x8_CopyRects(d, s, NULL, 0, t, NULL); }
static HRESULT x8_StretchRect(void *d, void *s, const RECT *a, void *t, const RECT *b, DWORD fi) { (void)fi; return a || b ? 0 : x8_CopyRects(d, s, NULL, 0, t, NULL); }    /* (version 8 copies without scaling) */
static HRESULT x8_GetBackBuffer(void *d, DWORD i, DWORD k, DWORD t, void *o) { (void)i; return V8(d, 16, X3)(d, k, t, P(o)); }
static HRESULT x8_GetDeviceCaps(void *d, void *c) { return V8(d, 7, X1)(d, P(c)); }
static HRESULT x8_BeginScene(void *d) { return V8(d, 34, X0)(d); }
static HRESULT x8_EndScene(void *d) { return V8(d, 35, X0)(d); }
static HRESULT x8_Present(void *d, const void *a, const void *b, HWND w, const void *r) { return V8(d, 15, X4)(d, P(a), P(b), P(w), P(r)); }
static HRESULT x8_SetScissorRect(void *d, const void *r) { (void)d; (void)r; return 0; }
static HRESULT x8_BeginStateBlock(void *d) { return V8(d, 52, X0)(d); }
static HRESULT x8_EndStateBlock(void *d, void *o) { return V8(d, 53, X1)(d, P(o)); }                 /* a number in place of an object */
static HRESULT x8_CreateStateBlock(void *d, DWORD t, void *o) { return V8(d, 57, X2)(d, t, P(o)); }
static HRESULT x8_ApplyStateBlock(void *d, DWORD b) { return V8(d, 54, X1)(d, b); }
static HRESULT x8_CaptureStateBlock(void *d, DWORD b) { return V8(d, 55, X1)(d, b); }
static HRESULT x8_DeleteStateBlock(void *d, DWORD b) { return V8(d, 56, X1)(d, b); }
static HRESULT x8_TestCooperativeLevel(void *d) { return V8(d, 3, X0)(d); }
static HRESULT x8_Reset(void *d, void *pp) { return V8(d, 14, X1)(d, P(pp)); }
#define C(m, a) x8_##m a
#define RS(s, v) x8_SetRenderState(D, s, (DWORD)(v))
#define TSS(i, s, v) x8_SetTextureStageState(D, i, s, (DWORD)(v))
#define SMP(i, s, v) x8_SetSamplerState(D, i, s, (DWORD)(v))
#define T_LEVELS(t) ((DWORD)V8(t, 13, X0)(t))
#define T_SURF(t, l, o) V8(t, 15, X2)(t, l, P(o))
#define T_LOCK(t, l, lr, r, f) V8(t, 16, X4)(t, l, P(lr), P(r), f)
#define T_UNLOCK(t, l) V8(t, 17, X1)(t, l)
#define Q_LOCK(t, k, l, lr, r, f) V8(t, 16, X5)(t, k, l, P(lr), P(r), f)
#define Q_UNLOCK(t, k, l) V8(t, 17, X2)(t, k, l)
#define S_LOCK(s, lr, r, f) V8(s, 9, X3)(s, P(lr), P(r), f)
#define S_UNLOCK(s) V8(s, 10, X0)(s)
#define VB_LOCK(b, o, n, p, f) V8(b, 11, X4)(b, o, n, P(p), f)
#define VB_UNLOCK(b) V8(b, 12, X0)(b)
#define SB_APPLY(b) x8_ApplyStateBlock(D, P(b))
#define SB_FREE(b) x8_DeleteStateBlock(D, P(b))
typedef struct { UINT w, h; DWORD fmt; UINT n; DWORD ms, swap; HWND wnd; BOOL win, autoz; DWORD zfmt, flags; UINT hz, ival; } PP8;      /* D3DPRESENT_PARAMETERS of version 8 */
#define DX_DLL "d3d8.dll"
static void *g_d3d;
static int dx_open(const char *dll, char *what)
{
    HMODULE m = LoadLibraryA(dll ? dll : DX_DLL); void *(WINAPI *mk)(UINT) = m ? (void *(WINAPI *)(UINT))GetProcAddress(m, "Direct3DCreate8") : NULL; static DWORD id[300];
    if (!mk) { sprintf(what, "no Direct3DCreate8: error %lu", GetLastError()); return 0; }
    g_d3d = mk(220); if (!g_d3d) { sprintf(what, "Direct3DCreate8: NULL"); return 0; }
    V8(g_d3d, 5, X3)(g_d3d, 0, 2 /* D3DENUM_NO_WHQL_LEVEL */, P(id)); sprintf(what, "%s - %s", (char *)id, (char *)id + 512); return 1;
}
static void dx_params(PP8 *pp, HWND w, int cx, int cy, DWORD fmt, int full, DWORD zf)
{
    memset(pp, 0, sizeof *pp); pp->win = !full; pp->wnd = w; pp->swap = full ? 2 : 1; pp->fmt = fmt; pp->w = cx; pp->h = cy; pp->n = 1; pp->ival = 0;
    if (zf) { pp->autoz = TRUE; pp->zfmt = zf; }
}
static HRESULT dx_device(HWND w, int cx, int cy, DWORD fmt, int full, DWORD zf, void *o) { PP8 pp; dx_params(&pp, w, cx, cy, fmt, full, zf); return V8(g_d3d, 15, X6)(g_d3d, 0, 1, P(w), 0x20 /* software vertex processing */, P(&pp), P(o)); }
static HRESULT dx_reset(void *d, HWND w, int cx, int cy, DWORD fmt, int full, DWORD zf) { PP8 pp; dx_params(&pp, w, cx, cy, fmt, full, zf); return x8_Reset(d, &pp); }
static HRESULT dx_checkfmt(DWORD scr, DWORD use, DWORD type, DWORD fmt) { return V8(g_d3d, 10, X6)(g_d3d, 0, 1, scr, use, type, fmt); }
static DWORD dx_modes(DWORD fmt) { (void)fmt; return (DWORD)V8(g_d3d, 6, X1)(g_d3d, 0); }
#endif
