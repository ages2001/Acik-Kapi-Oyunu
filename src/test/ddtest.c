/*
 * ddtest.c - RetroExtender probe: files dropped on an OLE drop target
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * DDTEST output-file [seconds]
 *
 * A window registered with RegisterDragDrop (an IDropTarget written here,
 * as programs of today take dropped files) and no DragAcceptFiles of its
 * own.  On Drop the CF_HDROP data is read through IDataObject::GetData and
 * the file names are written to the output file and shown in the window's
 * title.  Ends after the drop or after the given seconds (default 120).
 */
#include <windows.h>
#include <ole2.h>
#include <shellapi.h>
#include <stdio.h>

static FILE *g_out;
static HWND g_top;
static int g_done;

typedef struct { IDropTargetVtbl *lpVtbl; LONG refs; } TGT;

static HRESULT STDMETHODCALLTYPE t_qi(IDropTarget *t, REFIID iid, void **out)
{
    if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IDropTarget)) { *out = t; t->lpVtbl->AddRef(t); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE t_add(IDropTarget *t) { return (ULONG)InterlockedIncrement(&((TGT *)t)->refs); }
static ULONG STDMETHODCALLTYPE t_rel(IDropTarget *t) { return (ULONG)InterlockedDecrement(&((TGT *)t)->refs); }
static HRESULT STDMETHODCALLTYPE t_enter(IDropTarget *t, IDataObject *d, DWORD k, POINTL pt, DWORD *eff)
{
    FORMATETC f; HRESULT q;
    (void)t;
    f.cfFormat = CF_HDROP; f.ptd = NULL; f.dwAspect = DVASPECT_CONTENT; f.lindex = -1; f.tymed = TYMED_HGLOBAL;
    q = d->lpVtbl->QueryGetData(d, &f);
    fprintf(g_out, "DragEnter keys=%lx pt=%ld,%ld effect=%lx QueryGetData(CF_HDROP)=%08lx\n", k, pt.x, pt.y, *eff, (unsigned long)q);
    *eff = q == S_OK ? DROPEFFECT_COPY : DROPEFFECT_NONE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE t_over(IDropTarget *t, DWORD k, POINTL pt, DWORD *eff)
{
    (void)t; (void)k;
    fprintf(g_out, "DragOver pt=%ld,%ld\n", pt.x, pt.y);
    *eff = DROPEFFECT_COPY;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE t_leave(IDropTarget *t) { (void)t; fprintf(g_out, "DragLeave\n"); return S_OK; }
static HRESULT STDMETHODCALLTYPE t_drop(IDropTarget *t, IDataObject *d, DWORD k, POINTL pt, DWORD *eff)
{
    FORMATETC f; STGMEDIUM m; HRESULT hr; WCHAR name[MAX_PATH]; char a[MAX_PATH * 2]; UINT n, i;
    IEnumFORMATETC *en = NULL; FORMATETC got; ULONG c = 0;
    (void)t;
    f.cfFormat = CF_HDROP; f.ptd = NULL; f.dwAspect = DVASPECT_CONTENT; f.lindex = -1; f.tymed = TYMED_HGLOBAL;
    hr = d->lpVtbl->EnumFormatEtc(d, DATADIR_GET, &en);
    if (hr == S_OK && en) { en->lpVtbl->Next(en, 1, &got, &c); fprintf(g_out, "EnumFormatEtc first=%u count=%lu\n", got.cfFormat, c); en->lpVtbl->Release(en); }
    hr = d->lpVtbl->GetData(d, &f, &m);
    fprintf(g_out, "Drop keys=%lx pt=%ld,%ld GetData=%08lx\n", k, pt.x, pt.y, (unsigned long)hr);
    if (hr == S_OK) {
        HDROP hd = (HDROP)m.hGlobal;
        n = DragQueryFileW(hd, 0xFFFFFFFFU, NULL, 0);
        fprintf(g_out, "files=%u\n", n);
        for (i = 0; i < n; i++) {
            DragQueryFileW(hd, i, name, MAX_PATH);
            WideCharToMultiByte(CP_ACP, 0, name, -1, a, sizeof a, NULL, NULL);
            fprintf(g_out, "file %u: %s\n", i, a);
            if (!i) SetWindowTextW(g_top, name);
        }
        ReleaseStgMedium(&m);
    }
    *eff = DROPEFFECT_COPY;
    g_done = 1;
    return S_OK;
}
static IDropTargetVtbl g_vt = { t_qi, t_add, t_rel, t_enter, t_over, t_leave, t_drop };
static TGT g_tgt = { &g_vt, 1 };

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcW(h, m, w, l);
}

int main(int argc, char **argv)
{
    WNDCLASSW wc; MSG msg; DWORD t0, secs = 120; HRESULT hr;
    if (argc < 2 || (g_out = fopen(argv[1], "w")) == NULL) return 2;
    if (argc > 2) secs = (DWORD)atoi(argv[2]);
    fprintf(g_out, "DDTEST version %08lx\n", GetVersion());
    hr = OleInitialize(NULL);
    fprintf(g_out, "OleInitialize=%08lx\n", (unsigned long)hr);
    ZeroMemory(&wc, sizeof wc); wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = L"DdTest";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&wc);
    g_top = CreateWindowExW(0, L"DdTest", L"DDTEST - drop a file here", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                            320, 240, 310, 230, NULL, NULL, GetModuleHandleA(NULL), NULL);
    hr = RegisterDragDrop(g_top, (IDropTarget *)&g_tgt);
    fprintf(g_out, "RegisterDragDrop=%08lx exstyle=%08lx\n", (unsigned long)hr, GetWindowLongA(g_top, GWL_EXSTYLE));
    fflush(g_out);
    t0 = GetTickCount();
    while (!g_done && GetTickCount() - t0 < secs * 1000) {
        if (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        else Sleep(20);
    }
    if (g_done) { DWORD t1 = GetTickCount(); while (GetTickCount() - t1 < 4000) { if (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&msg); else Sleep(20); } }
    hr = RevokeDragDrop(g_top);
    fprintf(g_out, "RevokeDragDrop=%08lx dropped=%d\n", (unsigned long)hr, g_done);
    OleUninitialize();
    fclose(g_out);
    return 0;
}
