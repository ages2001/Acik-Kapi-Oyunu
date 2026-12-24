p='/home/claude/wt/games/src/core/rexpe.c'
s=open(p,encoding='latin-1',newline='').read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a[:80])
    s=s.replace(a,b)
rep('''    int big;                  /* base is reserved address space, see mem_get()  */
''','''    int big;                  /* base is reserved address space, see mem_get()  */
    int bad;                  /* no memory for a section: nothing is written back */
''')
rep('''    if (!mem_use(v, po, rs)) { v->sec[i].SizeOfRawData = 0; return; }     /* no memory: as if it had no data */
''','''    if (!mem_use(v, po, rs)) { v->bad = 1; return; }
''')
rep('''            if (v->lf) { pe_load(v, i); if (v->sec[i].SizeOfRawData != raw) return NULL; }
''','''            if (v->lf) pe_load(v, i);
            if (v->bad) return NULL;
''')
rep('''            if (v->lf) pe_load(v, i);
            return (long)v->sec[i].PointerToRawData + (long)(rva - va);''','''            if (v->lf) pe_load(v, i);
            if (v->bad) return -1;
            return (long)v->sec[i].PointerToRawData + (long)(rva - va);''')
rep('''    if (hdr > (u32)v->size) hdr = (u32)v->size;
    of = fopen(path, "r+b");''','''    if (hdr > (u32)v->size) hdr = (u32)v->size;
    if (v->bad) return REXPE_ERR_MEM;
    of = fopen(path, "r+b");''')
rep('''    fclose(of);
    return REXPE_OK;
}

static int put_zero''','''    return fclose(of) ? REXPE_ERR_WRITE : REXPE_OK;
}

static int put_zero''')
open(p,'w',encoding='latin-1',newline='').write(s)
