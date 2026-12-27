/* d9call.h - Direct3D 9 for D9TEST's and RWTEST's scenes (d8call.h: the same on version 8)
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test) */
#ifndef D9CALL_H
#define D9CALL_H
#pragma disable_message(202)
#define C(m, a) D->lpVtbl->m a
#define RS(s, v) D->lpVtbl->SetRenderState(D, s, (DWORD)(v))
#define TSS(i, s, v) D->lpVtbl->SetTextureStageState(D, i, s, (DWORD)(v))
#define SMP(i, s, v) D->lpVtbl->SetSamplerState(D, i, s, (DWORD)(v))
#define T_LEVELS(t) (t)->lpVtbl->GetLevelCount(t)
#define T_SURF(t, l, o) (t)->lpVtbl->GetSurfaceLevel(t, l, o)
#define T_LOCK(t, l, lr, r, f) (t)->lpVtbl->LockRect(t, l, lr, r, f)
#define T_UNLOCK(t, l) (t)->lpVtbl->UnlockRect(t, l)
#define Q_LOCK(t, k, l, lr, r, f) (t)->lpVtbl->LockRect(t, (D3DCUBEMAP_FACES)(k), l, lr, r, f)
#define Q_UNLOCK(t, k, l) (t)->lpVtbl->UnlockRect(t, (D3DCUBEMAP_FACES)(k), l)
#define S_LOCK(s, lr, r, f) (s)->lpVtbl->LockRect(s, lr, r, f)
#define S_UNLOCK(s) (s)->lpVtbl->UnlockRect(s)
#define VB_LOCK(b, o, n, p, f) (b)->lpVtbl->Lock(b, o, n, (void **)(p), f)
#define VB_UNLOCK(b) (b)->lpVtbl->Unlock(b)
#define SB_APPLY(b) (b)->lpVtbl->Apply(b)
#define SB_FREE(b) (b)->lpVtbl->Release(b)
#define DX_DLL "d3d9.dll"
static IDirect3D9 *g_d3d;
/* 1: the Direct3D object is there, what names the driver and the device */
static int dx_open(const char *dll, char *what)
{
    HMODULE m = LoadLibraryA(dll ? dll : DX_DLL); D3DADAPTER_IDENTIFIER9 id; IDirect3D9 *(WINAPI *mk)(UINT) = m ? (IDirect3D9 *(WINAPI *)(UINT))GetProcAddress(m, "Direct3DCreate9") : NULL;
    if (!mk) { sprintf(what, "no Direct3DCreate9: error %lu", GetLastError()); return 0; }
    g_d3d = mk(32); if (!g_d3d) { sprintf(what, "Direct3DCreate9: NULL"); return 0; }
    g_d3d->lpVtbl->GetAdapterIdentifier(g_d3d, 0, 0, &id); sprintf(what, "%s - %s", id.Driver, id.Description); return 1;
}
/* full: a mode of that size and format; zf: the depth buffer the device brings, 0 none */
static void dx_params(D3DPRESENT_PARAMETERS *pp, HWND w, int cx, int cy, DWORD fmt, int full, DWORD zf)
{
    memset(pp, 0, sizeof *pp); pp->Windowed = !full; pp->hDeviceWindow = w; pp->SwapEffect = full ? D3DSWAPEFFECT_FLIP : D3DSWAPEFFECT_DISCARD; pp->BackBufferFormat = (D3DFORMAT)fmt; pp->BackBufferWidth = cx; pp->BackBufferHeight = cy; pp->BackBufferCount = 1;
    pp->PresentationInterval = full ? D3DPRESENT_INTERVAL_DEFAULT : D3DPRESENT_INTERVAL_IMMEDIATE; if (zf) { pp->EnableAutoDepthStencil = TRUE; pp->AutoDepthStencilFormat = (D3DFORMAT)zf; }
}
static HRESULT dx_device(HWND w, int cx, int cy, DWORD fmt, int full, DWORD zf, IDirect3DDevice9 **o) { D3DPRESENT_PARAMETERS pp; dx_params(&pp, w, cx, cy, fmt, full, zf); return g_d3d->lpVtbl->CreateDevice(g_d3d, 0, D3DDEVTYPE_HAL, w, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, o); }
static HRESULT dx_reset(IDirect3DDevice9 *d, HWND w, int cx, int cy, DWORD fmt, int full, DWORD zf) { D3DPRESENT_PARAMETERS pp; dx_params(&pp, w, cx, cy, fmt, full, zf); return d->lpVtbl->Reset(d, &pp); }
static HRESULT dx_checkfmt(DWORD scr, DWORD use, DWORD type, DWORD fmt) { return g_d3d->lpVtbl->CheckDeviceFormat(g_d3d, 0, D3DDEVTYPE_HAL, (D3DFORMAT)scr, use, (D3DRESOURCETYPE)type, (D3DFORMAT)fmt); }
static DWORD dx_modes(DWORD fmt) { return g_d3d->lpVtbl->GetAdapterModeCount(g_d3d, 0, (D3DFORMAT)fmt); }
#endif
