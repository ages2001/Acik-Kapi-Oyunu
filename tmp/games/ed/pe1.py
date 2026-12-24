import re
p='/home/claude/wt/games/src/core/rexpe.c'
s=open(p,encoding='latin-1',newline='').read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a[:80])
    s=s.replace(a,b)
rep('''    FILE *lf;                 /* lazy: the open file, sections read on first use */
    u8 lz[96];                /* lazy: section i has been read                  */
} PEV;
''','''    FILE *lf;                 /* lazy: the open file, sections read on first use */
    u8 lz[96];                /* lazy: section i has been read                  */
    long mem;                 /* bytes of the file from its start that are in base */
    int big;                  /* base is reserved address space, see mem_get()  */
} PEV;

/* Memory for a file.  A big one gets address space for all of it but memory
 * only for the parts that are read, and what lies behind the last section is
 * never read at all, only copied: a self-extracting game of 376 MB (a 364 KB
 * program, its data behind it) took 376 MB of memory twice over, and NT 3.1
 * with 512 MB of RAM paged for minutes without coming to an end (measured,
 * a Multimedia Fusion 2 game). */
#define PE_BIG  0x400000L     /* files from 4 MB on                            */
#define PE_ROOM 0x4000        /* usable behind the bytes read, zero in a big file */
#if defined(_WIN32) || defined(__NT__)
__declspec(dllimport) void * __stdcall VirtualAlloc(void *, size_t, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall VirtualFree(void *, size_t, unsigned long);
static u8 *mem_get(long n)              { return (u8 *)VirtualAlloc(NULL, (size_t)n + 0x20000, 0x2000, 4); }
static int mem_use(PEV *v, u32 at, u32 n) { return !v->big || VirtualAlloc(v->base + at, n + PE_ROOM, 0x1000, 4) != NULL; }
static void mem_put(PEV *v)
{ if (v->big && v->base) VirtualFree(v->base, 0, 0x8000); else free(v->base); v->base = NULL; }
#else                                     /* the Linux host commits on first use itself */
static u8 *mem_get(long n)              { return (u8 *)calloc(1, (size_t)n + 0x20000); }
static int mem_use(PEV *v, u32 at, u32 n) { (void)v; (void)at; (void)n; return 1; }
static void mem_put(PEV *v)             { free(v->base); v->base = NULL; }
#endif
''')
rep(''' * needs: Electron's 250 MB electron.exe, read whole once per step, kept a
 * Windows 95 machine with 256 MB paging for most of an hour during Setup. */''',''' * needs: Electron's 250 MB electron.exe, read whole once per step, kept a
 * Windows 95 machine with 256 MB paging for most of an hour during Setup.
 * lazy = 0 on a big file reads up to the end of the last section only
 * (v->mem); pe_put() copies the rest. */''')
rep('''    b = (u8 *)malloc((size_t)n + 0x4000);     /* headroom for a new section    */
    if (!b) { fclose(f); return REXPE_ERR_MEM; }
    hn = lazy ? (n < 0x1000 ? n : 0x1000) : n;
    if (fread(b,1,(size_t)hn,f)!=(size_t)hn){fclose(f);free(b);seterr(err,es,"read failed");return REXPE_ERR_OPEN;}
    if (lazy) {                               /* the whole header block        */''','''    v->big = n >= PE_BIG;
    b = v->base = v->big ? mem_get(n) : (u8 *)malloc((size_t)n + PE_ROOM);
    if (!b) { fclose(f); return REXPE_ERR_MEM; }
    hn = lazy || v->big ? (n < 0x1000 ? n : 0x1000) : n;
    if (!mem_use(v, 0, (u32)hn)) { fclose(f); mem_put(v); return REXPE_ERR_MEM; }
    if (fread(b,1,(size_t)hn,f)!=(size_t)hn){fclose(f);mem_put(v);seterr(err,es,"read failed");return REXPE_ERR_OPEN;}
    if (lazy || v->big) {                     /* the whole header block        */''')
rep('''        if (want > hn && fread(b + hn, 1, (size_t)(want - hn), f) != (size_t)(want - hn))
            { fclose(f); free(b); seterr(err,es,"read failed"); return REXPE_ERR_OPEN; }
        v->lf = f;
    } else fclose(f);
    v->base = b; v->size = n;

    d = (DOSH *)b;
    if (d->e_magic != 0x5A4D) { seterr(err,es,"not MZ"); return REXPE_ERR_FORMAT; }
    peoff = d->e_lfanew;
    if (peoff + 24 > (u32)n || *(u32 *)(b+peoff) != 0x00004550UL)
        { seterr(err,es,"no PE signature"); return REXPE_ERR_FORMAT; }''','''        if (want > hn && (!mem_use(v, 0, (u32)want) || fread(b + hn, 1, (size_t)(want - hn), f) != (size_t)(want - hn)))
            { fclose(f); mem_put(v); seterr(err,es,"read failed"); return REXPE_ERR_OPEN; }
        v->lf = f; hn = want;
    } else fclose(f);
    v->size = v->mem = n;

    d = (DOSH *)b;
    if (d->e_magic != 0x5A4D) { pe_close(v); seterr(err,es,"not MZ"); return REXPE_ERR_FORMAT; }
    peoff = d->e_lfanew;
    if (peoff + 24 > (u32)(v->lf ? hn : n) || *(u32 *)(b+peoff) != 0x00004550UL)
        { pe_close(v); seterr(err,es,"no PE signature"); return REXPE_ERR_FORMAT; }''')
rep('''    if (magic != 0x10B && magic != 0x20B)
        { seterr(err,es,"unknown optional magic"); return REXPE_ERR_FORMAT; }
''','''    if (magic != 0x10B && magic != 0x20B)
        { pe_close(v); seterr(err,es,"unknown optional magic"); return REXPE_ERR_FORMAT; }
''')
rep('''    if (v->lf && (v->nsec > (int)sizeof v->lz || v->headers_end > (u32)n)) {   /* odd image: read it all */
        if (fseek(v->lf, 0, SEEK_SET) || fread(b, 1, (size_t)n, v->lf) != (size_t)n)
            { fclose(v->lf); v->lf = NULL; seterr(err,es,"read failed"); return REXPE_ERR_OPEN; }
        fclose(v->lf); v->lf = NULL;
    }
    return REXPE_OK;
}''','''    if (v->lf && (v->nsec > (int)sizeof v->lz || v->headers_end > (u32)hn || !lazy)) {
        if (!lazy && v->nsec <= (int)sizeof v->lz && v->headers_end <= (u32)hn) {
            /* a big file, whole image wanted: up to the end of the last section */
            u32 e = (u32)hn; int i;
            for (i = 0; i < v->nsec; i++) {
                u32 po = v->sec[i].PointerToRawData, rs = v->sec[i].SizeOfRawData;
                if (rs && po < (u32)n && po + rs > e) e = po + rs > (u32)n ? (u32)n : po + rs;
            }
            v->mem = (long)e;
        }                                                        /* else an odd image: read it all */
        if (!mem_use(v, 0, (u32)v->mem)) { pe_close(v); return REXPE_ERR_MEM; }
        if (fseek(v->lf, 0, SEEK_SET) || fread(b, 1, (size_t)v->mem, v->lf) != (size_t)v->mem)
            { pe_close(v); seterr(err,es,"read failed"); return REXPE_ERR_OPEN; }
        fclose(v->lf); v->lf = NULL;
    }
    return REXPE_OK;
}''')
rep('''static int pe_open(const char *path, PEV *v, char *err, int es) { return pe_open2(path, v, err, es, 0); }
static void pe_close(PEV *v)
{
    if (v->lf) { fclose(v->lf); v->lf = NULL; }
    free(v->base); v->base = NULL;
}
''','''static int pe_open(const char *path, PEV *v, char *err, int es) { return pe_open2(path, v, err, es, 0); }
''')
rep('''/* pe_open2: lazy = 0 reads the whole file;''','''static void pe_close(PEV *v)
{
    if (v->lf) { fclose(v->lf); v->lf = NULL; }
    mem_put(v);
}

/* pe_open2: lazy = 0 reads the whole file;''')
rep('''    if (po + rs > (u32)v->size) rs = (u32)v->size - po;
    if (fseek(v->lf, (long)po, SEEK_SET) || fread(v->base + po, 1, rs, v->lf) != rs) memset(v->base + po, 0, rs);
}''','''    if (po + rs > (u32)v->size) rs = (u32)v->size - po;
    if (!mem_use(v, po, rs)) { v->sec[i].SizeOfRawData = 0; return; }     /* no memory: as if it had no data */
    if (fseek(v->lf, (long)po, SEEK_SET) || fread(v->base + po, 1, rs, v->lf) != rs) memset(v->base + po, 0, rs);
}''')
# writers
rep('''static long rva2off(PEV *v, u32 rva)
{''','''static int put_zero(FILE *of, u32 n)
{
    static const u8 z[512]; u32 k;
    for (; n; n -= k) { k = n > sizeof z ? (u32)sizeof z : n; if (fwrite(z, 1, k, of) != k) return 0; }
    return 1;
}
/* the changed image as a new file with one section more: the bytes in memory,
 * the rest of the input file as it is, and the section's len bytes at offset
 * at, filled up to raw */
static int pe_put(PEV *v, const char *infile, const char *outfile, u32 at, const void *data, u32 len, u32 raw)
{
    FILE *of, *f = NULL; int ok; long left = v->size - v->mem; u8 *cb = NULL; size_t k;
    if (left > 0) {                          /* (an input that is also the output would be gone by then) */
        const char *a = infile, *b = outfile;
        while (*a && *a == *b) { a++; b++; }
        if (*a == *b || (cb = (u8 *)malloc(0x40000)) == NULL || (f = fopen(infile, "rb")) == NULL || fseek(f, v->mem, SEEK_SET))
            { if (f) fclose(f); free(cb); return REXPE_ERR_WRITE; }
    }
    of = fopen(outfile, "wb");
    if (!of) { if (f) fclose(f); free(cb); return REXPE_ERR_WRITE; }
    ok = fwrite(v->base, 1, (size_t)v->mem, of) == (size_t)v->mem;
    for (; ok && left > 0; left -= (long)k) {
        k = left > 0x40000 ? 0x40000 : (size_t)left;
        ok = fread(cb, 1, k, f) == k && fwrite(cb, 1, k, of) == k;
    }
    ok = ok && put_zero(of, at - (u32)v->size) && fwrite(data, 1, len, of) == len && put_zero(of, raw - len);
    if (fclose(of)) ok = 0;                  /* (a full disk may show only here) */
    if (f) fclose(f);
    free(cb);
    return ok ? REXPE_OK : REXPE_ERR_WRITE;
}

static long rva2off(PEV *v, u32 rva)
{''')
a=s.index('''        if (secRaw + rawsz > (u32)v.size + 0x4000) {     /* grow if needed      */''')
b=s.index('''        {
            SECH ns2; memset(&ns2, 0, sizeof ns2);''')
s=s[:a]+s[b:]
rep('''        of = fopen(outfile, "wb");
        if (!of) { rc = REXPE_ERR_WRITE; seterr(err,errsz,"cannot open output"); goto done2; }
        if (fwrite(v.base, 1, secRaw + rawsz, of) != secRaw + rawsz)
            { fclose(of); rc = REXPE_ERR_WRITE; seterr(err,errsz,"write failed"); goto done2; }
        fclose(of);
        rc = REXPE_OK;
        if (nredir) *nredir = ns;''','''        rc = pe_put(&v, infile, outfile, secRaw, bl.p, bl.len, rawsz);
        if (rc != REXPE_OK) { seterr(err,errsz,"write failed"); goto done2; }
        if (nredir) *nredir = ns;''')
rep('''    memset(v.base + secRaw, 0, rawsz);
    memcpy(v.base + secRaw, todll, strlen(todll)+1);
    {
        SECH ns;''','''    {
        SECH ns;''')
rep('''    of = fopen(outfile, "wb");
    if (!of) { free(v.base); return REXPE_ERR_WRITE; }
    if (fwrite(v.base, 1, secRaw + rawsz, of) != secRaw + rawsz)
        { fclose(of); free(v.base); return REXPE_ERR_WRITE; }
    fclose(of);
    free(v.base);
    return REXPE_OK;
}''','''    rc = pe_put(&v, infile, outfile, secRaw, todll, (u32)strlen(todll)+1, rawsz);
    pe_close(&v);
    return rc;
}''')
rep('''    u32 secVA, secRaw, rawsz; FILE *of;

    rc = pe_open(infile, &v, err, errsz);''','''    u32 secVA, secRaw, rawsz;

    rc = pe_open(infile, &v, err, errsz);''')
# rebase: sections as needed, written back in place
rep('''            if (rva - va + n > raw || (long)(v->sec[i].PointerToRawData + (rva - va) + n) > v->size) return NULL;
            return v->base''','''            if (rva - va + n > raw || (long)(v->sec[i].PointerToRawData + (rva - va) + n) > v->size) return NULL;
            if (v->lf) { pe_load(v, i); if (v->sec[i].SizeOfRawData != raw) return NULL; }
            return v->base''')
rep('''    PEV v; int rc; u32 old, delta, pos = 0, dsz; long ro; u8 *rel; FILE *of; int pass;
    if (changed) *changed = 0;
    rc = pe_open(path, &v, NULL, 0);''','''    PEV v; int rc; u32 old, delta, pos = 0, dsz; long ro; u8 *rel; int pass;
    if (changed) *changed = 0;
    rc = pe_open2(path, &v, NULL, 0, 1);''')
rep('''    of = fopen(path, "wb");
    if (!of) { free(v.base); return REXPE_ERR_WRITE; }
    if (fwrite(v.base, 1, (size_t)v.size, of) != (size_t)v.size) { fclose(of); free(v.base); return REXPE_ERR_WRITE; }
    fclose(of);
    if (changed) *changed = 1;
    free(v.base);
    return REXPE_OK;
}''','''    rc = pe_writeback(&v, path);
    if (rc == REXPE_OK && changed) *changed = 1;
    pe_close(&v);
    return rc;
}''')
s=s.replace('free(v.base);','pe_close(&v);')
open(p,'w',encoding='latin-1',newline='').write(s)
print(s.count('free(v'), s.count('pe_close(&v)'))
