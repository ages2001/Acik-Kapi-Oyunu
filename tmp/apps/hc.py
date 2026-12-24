import re
p='src/shim/shimapi146.c'; s=open(p).read()
s=s.replace('typedef struct AI146 {','''void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
void hc146(const char *l)
{
    typedef BOOLEAN (WINAPI *V)(HANDLE, DWORD, void *); static V v; DWORD r;
    if (!v) {
        FARPROC f = (GetProcAddress)(GetModuleHandleA("NTDLL.DLL"), "RtlValidateHeap");
        static const BYTE C[] = { 0x55, 0x8B, 0xEC, 0xFF, 0x75, 0x10, 0xFF, 0x75, 0x0C, 0xFF, 0x75, 0x08, 0xB8, 0, 0, 0, 0, 0xFF, 0xD0, 0x8B, 0xE5, 0x5D, 0xC2, 0x0C, 0 };
        BYTE *t = (BYTE *)VirtualAlloc(NULL, 4096, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        memcpy(t, C, sizeof C); memcpy(t + 13, &f, 4); v = (V)t;
    }
    r = v(GetProcessHeap(), 0, NULL) & 0xFF;
    rexsh_trace("HEAP", l, r, 0);
}
typedef struct AI146 {''',1)
open(p,'w').write(s)
def wrap(p, ret, name, params, args):
    s=open(p).read()
    m=re.search(r'REXAPI '+re.escape(ret)+r' WINAPI rex_'+name+r'\(',s); assert m,name
    e=s.index('{',m.start()); 
    head=s[m.start():e]
    st='static '+ret+' WINAPI hci_'+name+'('+params+')\n'
    new='void hc146(const char *);\n'+st.rstrip()+';\n'+head+'{ '+ret+' r; hc146("'+name+' in"); r = hci_'+name+'('+args+'); hc146("'+name+' out"); return r; }\n'+st
    s=s[:m.start()]+new+s[e:]
    open(p,'w').write(s)
wrap('src/shim/shimapi17.c','int','GetDIBits','HDC dc, HBITMAP bm, UINT s, UINT n, void *bits, BITMAPINFO *bi, UINT use','dc,bm,s,n,bits,bi,use')
wrap('src/shim/shimapi17.c','int','StretchDIBits','HDC dc, int xd, int yd, int wd, int hd, int xs, int ys, int ws, int hs, const void *bits, const BITMAPINFO *bi, UINT use, DWORD rop','dc,xd,yd,wd,hd,xs,ys,ws,hs,bits,bi,use,rop')
wrap('src/shim/shimapi17.c','HBITMAP','CreateDIBSection','HDC dc, const BITMAPINFO *bi, UINT use, void **bits, HANDLE sec, DWORD off','dc,bi,use,bits,sec,off')
wrap('src/shim/shimapi146.c','BOOL','DestroyIcon','HICON h','h')
wrap('src/shim/shimapi146.c','HICON','CreateIconIndirect','PICONINFO ii','ii')
wrap('src/shim/shimapi12.c','HANDLE','CopyImage','HANDLE h, UINT type, int cx, int cy, UINT fl','h,type,cx,cy,fl')
