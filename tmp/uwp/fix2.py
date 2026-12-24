R='/home/claude/wt/uwp/src/winrt/'
def ed(f,*prs):
    s=open(R+f).read()
    for a,b in prs:
        assert s.count(a)==1,(f,a[:60],s.count(a)); s=s.replace(a,b)
    open(R+f,'w').write(s)
s=open(R+'wrthttp.c').read()
s=s.replace("""static HRESULT mt_init(WO *o) { o->bag = 1; return S_OK; }
static HRESULT hc_init(WO *o) { return wv_init(o); }
""","""static HRESULT hh_init(WO *o)                                /* of every class of that namespace: a list of values, or one value */
{
    const char *n = o->c ? NM(o->c->name) : ""; int k = lstrlenA(n);
    if (o->d) return S_OK;                                   /* (one of the three maps) */
    if (k > 10 && !strcmp(n + k - 10, "Collection")) return wv_init(o);
    o->bag = 1;
    return S_OK;
}
int wrt_http_text(WO *o, HS *out)                            /* IStringable of the classes here */
{
    if (!o->c || strncmp(NM(o->c->name), WH, sizeof WH - 1)) return 0;
    if (wrt_get_s(o, "*name")) { char n[60]; WO *hd = wo_of(wrt_get_o(o, "*of")); hs_to_a(wrt_get_s(o, "*name"), n, sizeof n); *out = hd ? hs_dup(hd_get(hd, n)) : NULL; return 1; }
    if (cls_has(o, "HttpMediaTypeHeaderValue")) { *out = hv_text(o->f ? (void *)wo_def(o) : NULL); return 1; }
    if (!wrt_prop(o, "*text")) return 0;
    *out = hs_dup(wrt_get_s(o, "*text"));
    return 1;
}
""")
s=s.replace("""    if (cl && wrt_get_i(cl, "*closed", 0)) { hj_free(j); return (HRESULT)0x80000013L; }\n""","")
i=s.index("RAW(any_close)"); j=s.index("const WI wrt_i_http"); s=s[:i]+"\n"+s[j:]
s=s.replace('{ WH "HttpMethod", mt_init, 1 }','{ WHH "*", hh_init, 0 }, { WH "HttpMethod", NULL, 1 }')
s=s.replace('hv_new(item, s); if (o && cls_has(v, "HttpMethodHeader")) wrt_put_s(o, "Method", s);','hv_new(item, s); if (o && cls_has(v, "HttpMethodHeader")) wrt_put_s(o, "Method", s); if (o && cls_has(v, "HttpLanguageHeader")) wrt_put_s(o, "LanguageTag", s);')
s=s.replace("    void *wa_prog(WO *op); void *p = wa_prog(op)","    void *p = wa_prog(op)")
s=s.replace("static HS uri_text(void *u)","void *wa_prog(WO *op);                                       /* wrtcoll.c: whom the operation tells how far it is */\nstatic HS uri_text(void *u)",1)
open(R+'wrthttp.c','w').write(s)
ed('wrtcoll.c',
 ("    if (t->code == 's') return hs_same(*(HS const *)x, *(HS const *)y);\n","    if (t->code == 's' && t->type == NOCASE) return hs_likely(*(HS const *)x, *(HS const *)y);\n    if (t->code == 's') return hs_same(*(HS const *)x, *(HS const *)y);\n"),
 ("static int alike(const WT *t, const void *x, const void *y)\n","""#define NOCASE 0xFFFE                                        /* WT.type of a map's texts that are the same in large and small letters (headers) */
static int hs_likely(HS x, HS y)
{
    UINT n, m, i; const WCHAR *a = hs_raw(x, &n), *b = hs_raw(y, &m); if (n != m) return 0;
    for (i = 0; i < n; i++) { WCHAR c = a[i], d = b[i]; if (c >= 'A' && c <= 'Z') c += 32; if (d >= 'A' && d <= 'Z') d += 32; if (c != d) return 0; }
    return 1;
}
static int alike(const WT *t, const void *x, const void *y)
"""),
 ("static WO *pair(const MIF *p, WMP *m, DWORD i)\n","""void wmap_nocase(WO *o) { WMP *m = map_of(o); if (m) m->k.t.type = NOCASE; }
int wmap_at(WO *o, DWORD i, HS *k, HS *v) { WMP *m = map_of(o); if (!m || i >= m->k.n) return 0; *k = ((HS *)m->k.b)[i]; *v = ((HS *)m->v.b)[i]; return 1; }        /* the i-th pair of texts; no references */
static WO *pair(const MIF *p, WMP *m, DWORD i)
"""),
 ("""RAW(m_remove)
{
    long i; BYTE k[64], v[64]; MAP; i = mfind(m, a + 1); if (i < 0) return WE_BOUNDS;
""","""static HRESULT mremove(WO *o, WMP *m, const void *key)
{
    BYTE k[64], v[64]; long i = mfind(m, key); if (i < 0) return WE_BOUNDS;
"""),
 ("    mnote(SELF, 2, k); leave(&m->k.t, k); leave(&m->v.t, v);\n    return S_OK;\n}\n","    mnote(o, 2, k); leave(&m->k.t, k); leave(&m->v.t, v);\n    return S_OK;\n}\nvoid wmap_del(WO *o, const void *key) { WMP *m = map_of(o); if (m) mremove(o, m, key); }\nRAW(m_remove) { MAP; return mremove(SELF, m, a + 1); }\n"),
 ("""HRESULT wa_run(const char *result, WAFN fn, void *ctx, void *out)
{
    WO *o; ASY *y; HANDLE t; DWORD id;
    if (!out) return E_POINTER;
    *(void **)out = NULL; if ((o = wa_op(result)) == NULL) return E_OUTOFMEMORY;
""","""void *wa_prog(WO *o) { ASY *y = (ASY *)o->d; IUnknown *p; wrt_lock(); p = y->status ? NULL : y->prog; if (p) ADDREF(p); wrt_unlock(); return p; }
static HRESULT run(WO *o, WAFN fn, void *ctx, void *out)
{
    ASY *y; HANDLE t; DWORD id;
    if (!out) return E_POINTER;
    *(void **)out = NULL; if (!o) return E_OUTOFMEMORY;
"""),
 ("RAW(a_setdone)\n","HRESULT wa_run(const char *result, WAFN fn, void *ctx, void *out) { return run(wa_op(result), fn, ctx, out); }\nHRESULT wa_runx(const MIF *i, const char *cls, WAFN fn, void *ctx, void *out) { return run(wa_opx(i, cls), fn, ctx, out); }\nRAW(a_setdone)\n"))
ed('wrtstor.c',("static HRESULT open_file(HS path, int write, SRC **out)\n","""/* for wrthttp.c: a buffer and a stream with these bytes, the bytes of any buffer */
WO *wrt_buffer(const void *p, DWORD n) { return buf_new(p, p ? n : 0, n); }
BYTE *wrt_bufbytes(void *u, DWORD *n) { DWORD c; return buf_of(u, n, &c); }
WO *wrt_memstream(const void *p, DWORD n)
{
    SRC *s = src_new(NULL); DWORD got;
    if (!s || (n && FAILED(src_write(s, 0, p, n, &got)))) { src_rel(s); return NULL; }
    return str_new(WSS "InMemoryRandomAccessStream", s, 0, 1, 1);
}
static HRESULT open_file(HS path, int write, SRC **out)
"""))
ed('wrtsys.c',("static HRESULT WINAPI sb_text(WF *t, HS *out) { if (!out) return E_POINTER;","int wrt_http_text(WO *o, HS *out);                           /* wrthttp.c */\nstatic HRESULT WINAPI sb_text(WF *t, HS *out) { if (!out) return E_POINTER; if (wrt_http_text(t->o, out)) return S_OK;"))
ed('wrtmain.c',("wrt_i_stor, wrt_i_thr, wrt_i_xaml","wrt_i_stor, wrt_i_http, wrt_i_thr, wrt_i_xaml"),("wrt_c_stor, wrt_c_thr, wrt_c_xaml","wrt_c_stor, wrt_c_http, wrt_c_thr, wrt_c_xaml"),("extern const WI wrt_i_xaml[], wrt_i_thr[]; extern const WC wrt_c_xaml[], wrt_c_thr[];","extern const WI wrt_i_xaml[], wrt_i_thr[], wrt_i_http[]; extern const WC wrt_c_xaml[], wrt_c_thr[], wrt_c_http[];"))
