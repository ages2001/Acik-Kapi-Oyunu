p='/home/claude/wt/office/src/shim/shimapi171.c'; s=open(p).read()
def rep(a,b,n=1):
    global s
    assert s.count(a)>=1,(a[:70]); s=s.replace(a,b)
# WKSTA_INFO_100, LSA structures
rep('''/* NETAPI32: a domain controller of Windows NT, as Windows 2000 describes one */
''','''typedef struct { DWORD platform; LPWSTR computer, langroup; DWORD major, minor; } WKSTA171;                            /* WKSTA_INFO_100 */
typedef struct { ULONG len; HANDLE root; void *name; ULONG attr; void *sd, *qos; } LSAOA171;                              /* LSA_OBJECT_ATTRIBUTES */
typedef struct { USHORT len, max; LPWSTR buf; PSID sid; } LSAPD171;                                                       /* POLICY_PRIMARY_DOMAIN_INFO */
/* NETAPI32: a domain controller of Windows NT, as Windows 2000 describes one */
''')
rep('''BYTE *i = NULL;
        if (g && !g(NULL, 100, &i) && i) { WCHAR *lg = *(WCHAR **)(i + 8); if (lg && len171(lg) < 256) lstrcpyW(d, lg); if (fr) fr(i); }''','''WKSTA171 *i = NULL;
        if (g && !g(NULL, 100, (LPBYTE *)&i) && i) { if (i->langroup && len171(i->langroup) < 256) lstrcpyW(d, i->langroup); if (fr) fr(i); }''')
rep('int st = 2 /* NetSetupWorkgroupName */; DWORD attr[6]; HANDLE h = NULL; DWORD *inf = NULL;','int st = 2 /* NetSetupWorkgroupName */; LSAOA171 attr; HANDLE h = NULL; LSAPD171 *inf = NULL;')
rep('memset(attr, 0, sizeof attr); attr[0] = sizeof attr;','memset(&attr, 0, sizeof attr); attr.len = sizeof attr;')
rep('o(NULL, attr, 1 /*','o(NULL, &attr, 1 /*')
rep('''                int n = *(USHORT *)inf / 2; if (n > 255) n = 255;
                memcpy(w, (void *)inf[1], n * sizeof(WCHAR)); w[n] = 0; if (inf[2]) st = 3;    /* NetSetupDomainName */''','''                int n = inf->len / 2; if (n > 255) n = 255;
                if (inf->buf) memcpy(w, inf->buf, n * sizeof(WCHAR)); else n = 0;
                w[n] = 0; if (inf->sid) st = 3;            /* NetSetupDomainName */''')
# RASDLG offsets
rep('''static BOOL dlg171(void *i, int at) {''','''#ifdef _WIN64
#define P171 4                                            /* (one pointer more or larger before it; packed to 4) */
#else
#define P171 0
#endif
static BOOL dlg171(void *i, int at) {''')
rep('dlg171(i, 24)','dlg171(i, 24 + P171)'); rep('dlg171(i, 28)','dlg171(i, 28 + 3 * P171)'); rep('dlg171(i, 536)','dlg171(i, 536 + P171)'); rep('dlg171(i, 280)','dlg171(i, 280 + P171)')
# VARIANT
rep('void *a; DWORD v[4]; LONG i; HRESULT hr = S_OK;','void *a; struct { WORD vt, r[3]; union { void *p; LONG l; ULONG_PTR room[2]; } u; } v; LONG i; HRESULT hr = S_OK;')
rep('''        memset(v, 0, sizeof v);
        if (names) { v[0] = 8 /* VT_BSTR */; v[2] = (DWORD)(DWORD_PTR)st(names[i]); if (!v[2]) hr = NOMEM171; } else { v[0] = 3 /* VT_I4 */; v[2] = nums[i]; }
        if (hr == S_OK) hr = pt(a, &i, v);
        if (names && v[2]) fs((void *)(DWORD_PTR)v[2]);''','''        memset(&v, 0, sizeof v);
        if (names) { v.vt = 8 /* VT_BSTR */; v.u.p = st(names[i]); if (!v.u.p) hr = NOMEM171; } else { v.vt = 3 /* VT_I4 */; v.u.l = (LONG)nums[i]; }
        if (hr == S_OK) hr = pt(a, &i, &v);
        if (names && v.u.p) fs(v.u.p);''')
rep('memset(var, 0, 16); *(WORD *)var = 0x2000 | 12; *(void **)((BYTE *)var + 8) = a;','memset(&v, 0, sizeof v); v.vt = 0x2000 | 12; v.u.p = a; memcpy(var, &v, sizeof v);')
open(p,'w').write(s)
