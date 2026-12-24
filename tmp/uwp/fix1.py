import re
p='/home/claude/wt/uwp/src/winrt/wrthttp.c'; s=open(p).read()
def cut(a,b,new):
    global s
    i=s.index(a); j=s.index(b,i); s=s[:i]+new+s[j:]
cut("static int ck_past(","static int ck_put(","""static LONGLONG now(void) { SYSTEMTIME y; FILETIME f; GetSystemTime(&y); SystemTimeToFileTime(&y, &f); return (LONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime; }
static int ck_past(WO *c) { LONGLONG t = 0; void *u = wrt_get_o(c, "Expires"); return u && wrt_unbox(u, PT_DATE, &t) && t <= now(); }
""")
cut("static int ck_fits(","static void ck_store(","""static int ck_mine(WO *c, const ADR *u)                      /* the cookie's domain: this host, or one it belongs to */
{
    UINT n, i; const WCHAR *d = hs_raw(wrt_get_s(c, "Domain"), &n); int dot = 0;
    if (n && *d == '.') d++, n--;
    if (!n || (int)n > u->nh) return 0;
    for (i = 0; i < n; i++) { if (low(d[i]) != low(u->host[u->nh - n + i])) return 0; if (d[i] == '.') dot = 1; }
    if ((int)n == u->nh) return 1;
    return dot && u->host[u->nh - n - 1] == '.' && !wrt_get_i(c, "*only", 0);
}
static int ck_fits(WO *c, const ADR *u)                      /* it is sent with this address */
{
    UINT n; const WCHAR *d = hs_raw(wrt_get_s(c, "Path"), &n);
    if (!ck_mine(c, u) || (int)n > u->np || memcmp(d, u->path, n * 2)) return 0;
    if (n && d[n - 1] != '/' && (int)n < u->np && u->path[n] != '/' && u->path[n] != '?') return 0;
    return u->tls || !wrt_get_i(c, "Secure", 0);
}
""")
i=s.index("    { UINT nd; const WCHAR *d = hs_raw(wrt_get_s(c, \"Domain\")"); j=s.index("    wo_rel(c);\n}\nstatic void ck_line",i)
s=s[:i]+"    if (ck_mine(c, u)) ck_put(c);                            /* a server speaks for itself and what it belongs to, for nobody else */\n"+s[j:]
s=s.replace("""void *b = NULL; SYSTEMTIME st; FILETIME f; GetSystemTime(&st); SystemTimeToFileTime(&st, &f); t = ((LONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime) + (LONGLONG)number(s) * 10000000;""","""void *b = NULL; t = now() + (LONGLONG)number(s) * 10000000;""")
i=s.index("RAW(cm_set)"); s=s[:i]+"""RAW(cm_set) { WO *c = wo_of((void *)a[1]); WT t; int at = wm_args(h->m, h->inst, 1, &t) & 0x80 ? 2 : 3; if (!a[at]) return E_POINTER; *(BYTE *)a[at] = 0; if (!c) return E_POINTER; *(BYTE *)a[at] = (BYTE)ck_put(c); return S_OK; }
RAW(cm_del) { WO *c = wo_of((void *)a[1]), *j = jar(); DWORD i; (void)h; if (!c || !j) return E_POINTER; wrt_lock(); for (i = 0; i < wv_n(j); i++) { WO *k = wo_of(wv_at(j, i)); if (hs_same(wrt_get_s(k, "Name"), wrt_get_s(c, "Name")) && hs_ci(wrt_get_s(k, "Domain"), wrt_get_s(c, "Domain")) && hs_same(wrt_get_s(k, "Path"), wrt_get_s(c, "Path"))) { wv_del(j, i); break; } } wrt_unlock(); return S_OK; }
RAW(cm_get)
{
    ADR u; WO *v, *j = jar(); DWORD i; HS s; (void)h;
    if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; if (!a[1]) return E_POINTER; if ((v = wo_new(WH "HttpCookieCollection")) == NULL || !j) return E_OUTOFMEMORY;
    s = uri_text((void *)a[1]);
    if (split(s, &u)) { wrt_lock(); for (i = 0; i < wv_n(j); i++) { void *q = wv_at(j, i); WO *c = wo_of(q); if (!ck_past(c) && ck_fits(c, &u)) wv_add(v, &q); } wrt_unlock(); }
    wrt_free(u.path); hs_del(s);
    return wo_out(v, out_of(a, 2));
}
static const WM M_CM[] = { { "SetCookie", (void *)cm_set }, { "DeleteCookie", (void *)cm_del }, { "GetCookies", (void *)cm_get }, { NULL, NULL } };
RAW(any_close) { (void)h; if (SELF->c && !strcmp(NM(SELF->c->name), WH "HttpClient")) wrt_put_i(SELF, "*closed", 1); return S_OK; }
static const WM M_CLO[] = { { "Close", (void *)any_close }, { NULL, NULL } };

const WI wrt_i_http[] = {
    { WHH "IHttpRequestHeaderCollection", M_HD, 1 }, { WHH "IHttpResponseHeaderCollection", M_HD, 1 }, { WHH "IHttpContentHeaderCollection", M_HD, 1 }, { WHH "I*", M_HV, 1 },
    { WH "IHttpMethodStatics", M_MTS, 1 }, { WH "IHttpMethodFactory", M_MTF, 1 }, { WH "IHttpContent", M_CT, 1 }, { WH "IHttpStringContentFactory", M_CFS, 1 }, { WH "IHttpBufferContentFactory", M_CFB, 1 }, { WH "IHttpStreamContentFactory", M_CFT, 1 }, { WH "IHttpFormUrlEncodedContentFactory", M_CFF, 1 },
    { WH "IHttpRequestMessageFactory", M_RQF, 1 }, { WH "IHttpResponseMessageFactory", M_RSF, 1 }, { WH "IHttpResponseMessage", M_RS, 1 }, { WH "IHttpCookieFactory", M_CKF, 1 }, { WH "IHttpCookieManager", M_CM, 1 },
    { WH "IHttpClientFactory", M_CLF, 1 }, { WH "IHttpClient", M_CL, 1 }, { WH "IHttpClient2", M_CL, 1 }, { WH "Filters.IHttpFilter", M_FL, 1 }, { NULL, NULL, 0 } };
const WC wrt_c_http[] = {
    { WHH "HttpRequestHeaderCollection", hd_init, 0 }, { WHH "HttpResponseHeaderCollection", hd_init, 0 }, { WHH "HttpContentHeaderCollection", hd_init, 0 },
    { WH "HttpMethod", mt_init, 1 }, { WH "HttpStringContent", cinit, 0 }, { WH "HttpBufferContent", cinit, 0 }, { WH "HttpStreamContent", cinit, 0 }, { WH "HttpFormUrlEncodedContent", cinit, 0 },
    { WH "HttpRequestMessage", rq_init, 1 }, { WH "HttpResponseMessage", rs_init, 1 }, { WH "HttpCookieCollection", wv_init, 0 }, { WH "HttpClient", cl_init, 1 }, { WH "Filters.HttpBaseProtocolFilter", fl_init, 1 }, { NULL, NULL, 0 } };
"""
open(p,'w').write(s)
