def rep(p,a,b,n=1):
    s=open(p,encoding='latin-1',newline='').read()
    assert s.count(a)==n,(p,s.count(a),a[:70]); s=s.replace(a,b); open(p,'w',encoding='latin-1',newline='').write(s)
R='/home/claude/wt/games/'
rep(R+'src/core/rexpe.h','''/* called while a big file is copied''','''/* the output exists already and holds this input's data behind the last
 * section (a big file prepared before): only the image and the new section
 * are written */
void rexpe_set_keeptail(int on);
/* called while a big file is copied''')
rep(R+'src/core/rexpe.c','''static void (*g_progress)(long, long);''','''static int g_keeptail;
void rexpe_set_keeptail(int on) { g_keeptail = on; }
static void (*g_progress)(long, long);''')
rep(R+'src/core/rexpe.c','''    FILE *of, *f = NULL; int ok; long left = v->size - v->mem; u8 *cb = NULL; size_t k;
''','''    FILE *of, *f = NULL; int ok; long left = v->size - v->mem; u8 *cb = NULL; size_t k;
    if (left > 0 && g_keeptail) {
        of = fopen(outfile, "r+b");
        if (!of) return REXPE_ERR_WRITE;
        ok = fwrite(v->base, 1, (size_t)v->mem, of) == (size_t)v->mem && !fseek(of, v->size, SEEK_SET) &&
             put_zero(of, at - (u32)v->size) && fwrite(data, 1, len, of) == len && put_zero(of, raw - len);
        if (fclose(of)) ok = 0;
        return ok ? REXPE_OK : REXPE_ERR_WRITE;
    }
''')
rep(R+'src/loader/rexldr.c','''static int prep_locked(const char *instdir, const char *arg)
{''','''/* Can the prepared big file at path be prepared again without copying all of
 * it once more?  It must hold exactly the original's data behind the image:
 * .rex begins where the original ends (rounded up), and samples of the data
 * are the same.  (376 MB: minutes, after every update of RetroExtender.) */
static int same_tail(const char *backup, const char *path)
{
    static unsigned char a[4096], b[4096]; HANDLE h1, h2; DWORD z1, z2, n1, n2, at = 0, end = 0, k; int ok = 0;
    h1 = CreateFileA(backup, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    h2 = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h1 != INVALID_HANDLE_VALUE && h2 != INVALID_HANDLE_VALUE && (z1 = GetFileSize(h1, NULL)) != 0xFFFFFFFFUL && z1 >= BIG_FILE && (z2 = GetFileSize(h2, NULL)) != 0xFFFFFFFFUL && z2 > z1 &&
        ReadFile(h2, b, sizeof b, &n2, NULL) && n2 == sizeof b && b[0] == 'M' && b[1] == 'Z') {
        DWORD pe = *(DWORD *)(b + 0x3C);
        if (pe + 24 < sizeof b && !memcmp(b + pe, "PE\\0\\0", 4)) {
            unsigned ns = *(unsigned short *)(b + pe + 6), oh = *(unsigned short *)(b + pe + 20), i; unsigned char *sec = b + pe + 24 + oh;
            for (i = 0; i < ns && sec + 40 * (i + 1) <= b + sizeof b; i++) {
                DWORD rs = *(DWORD *)(sec + 40 * i + 16), po = *(DWORD *)(sec + 40 * i + 20);
                if (!memcmp(sec + 40 * i, ".rex\\0", 5)) at = po; else if (rs && po + rs > end) end = po + rs;
            }
        }
        ok = at >= z1 && at - z1 < 4096 && end < z1 && end > 0;
        for (k = 0; ok && k < 64; k++) {                     /* 64 places from the end of the image to the end of the data */
            DWORD o = end + (DWORD)((double)(z1 - end - 1) * k / 63.0) , n = sizeof a;
            if (o + n > z1) { if (z1 - end < n) n = z1 - end; o = z1 - n; }
            SetFilePointer(h1, (LONG)o, NULL, FILE_BEGIN); SetFilePointer(h2, (LONG)o, NULL, FILE_BEGIN);
            ok = ReadFile(h1, a, n, &n1, NULL) && ReadFile(h2, b, n, &n2, NULL) && n1 == n && n2 == n && !memcmp(a, b, n);
        }
    }
    if (h1 != INVALID_HANDLE_VALUE) CloseHandle(h1);
    if (h2 != INVALID_HANDLE_VALUE) CloseHandle(h2);
    return ok;
}
static int prep_locked(const char *instdir, const char *arg)
{''')
rep(R+'src/loader/rexldr.c','''    char win[MAX_PATH], prof[MAX_PATH], app[MAX_PATH], err[200], *fp;
    rex_tier_t tier = rex_detect_tier();
    int rc, is9x = (GetVersion() & 0x80000000UL) != 0;
''','''    char win[MAX_PATH], prof[MAX_PATH], app[MAX_PATH], err[200], busy[MAX_PATH], *fp;
    rex_tier_t tier = rex_detect_tier();
    int rc, is9x = (GetVersion() & 0x80000000UL) != 0, renew = 0;
''')
rep(R+'src/loader/rexldr.c','''    if (has_rex_section(path) && !tier_same(backup, tier) && GetFileAttributesA(backup) != 0xFFFFFFFF) {
''','''    rexl_mark83(backup, "UP", busy, MAX_PATH);
    if (busy[0] && GetFileAttributesA(busy) != 0xFFFFFFFFUL && GetFileAttributesA(backup) != 0xFFFFFFFFUL) {
        /* a renewal in place (below) did not come to its end */
        if (restore_orig(backup, path, bdir)) { DeleteFileA(busy); ldr_trace("REXLDR: renewal was cut off, starts again", path, 0, 0); }
    }
    if (busy[0] && has_rex_section(path) && GetFileAttributesA(backup) != 0xFFFFFFFFUL && (!tier_same(backup, tier) || older_than_shim(path, instdir)) && same_tail(backup, path)) {
        HANDLE h;
        SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        h = CreateFileA(path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);        /* (not while it runs) */
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
            h = CreateFileA(busy, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); renew = 1; ldr_trace("REXLDR prepares again (in place)", path, 0, 0); }
        }
    }
    if (renew) ;
    else if (has_rex_section(path) && !tier_same(backup, tier) && GetFileAttributesA(backup) != 0xFFFFFFFF) {
''')
rep(R+'src/loader/rexldr.c','''    if (has_rex_section(path) && GetFileAttributesA(backup) != 0xFFFFFFFF && older_than_shim(path, instdir)) {
''','''    if (!renew && has_rex_section(path) && GetFileAttributesA(backup) != 0xFFFFFFFF && older_than_shim(path, instdir)) {
''')
rep(R+'src/loader/rexldr.c','''    if (has_rex_section(path)) {
        /* prepared before: the runtime''','''    if (!renew && has_rex_section(path)) {
        /* prepared before: the runtime''')
rep(R+'src/loader/rexldr.c','''        rexl_mark83(b2, "NW", tmp, MAX_PATH);
        if (!tmp[0]) return 2;
    }
    DeleteFileA(tmp);
''','''        rexl_mark83(b2, "NW", tmp, MAX_PATH);
        if (!tmp[0]) return 2;
    }
again:
    DeleteFileA(tmp);
    if (renew) rex_strlcpy(tmp, path, MAX_PATH);              /* (image and section are written over the old ones) */
''')
rep(R+'src/loader/rexldr.c','''    rc = patch_one(path, tmp, g_prep_ini, instdir, dir, g_prep_force, g_prep_auto, g_prep_set ? g_prep_uni : is9x, tier, err, sizeof err);
    if (rc != REXPE_OK) {
''','''    rexpe_set_keeptail(renew);
    rc = patch_one(renew ? backup : path, tmp, g_prep_ini, instdir, dir, g_prep_force, g_prep_auto, g_prep_set ? g_prep_uni : is9x, tier, err, sizeof err);
    rexpe_set_keeptail(0);
    if (renew && rc != REXPE_OK) {                            /* the long way */
        char b2[MAX_PATH];
        ldr_trace("REXLDR: not in place", err, (DWORD)rc, 0);
        renew = 0;
        if (!restore_orig(backup, path, bdir)) return 2;
        DeleteFileA(busy);
        rex_path_join(bdir, base, b2, MAX_PATH); rexl_mark83(b2, "NW", tmp, MAX_PATH);
        goto again;
    }
    if (rc != REXPE_OK) {
''')
rep(R+'src/loader/rexldr.c','''    /* the original is kept, then the patched file takes its place */
''','''    if (renew) { DeleteFileA(busy); tier_mark(backup, tier); return 0; }
    /* the original is kept, then the patched file takes its place */
''')
