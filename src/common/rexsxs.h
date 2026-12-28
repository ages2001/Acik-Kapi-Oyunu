/*
 * rexsxs.h - REXLDR: a program's private side-by-side assemblies
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Since Windows XP a program's manifest can name assemblies of its own: folders
 * beside it (or files) with a manifest that lists DLLs, which the program
 * imports as if they were next to it.  Chrome as its installer leaves it is made
 * so: chrome.exe imports chrome_elf.dll, and that is in the folder with the
 * version's number.  Older loaders look beside the program only ("The dynamic
 * link library chrome_elf.dll could not be found").  They do take a path in an
 * import, below the folders they search: such an import becomes
 * "159.0.8154.113\chrome_elf.dll" (measured on NT 3.1, with the short names
 * there).
 */
/* is name in folder d?  shown (64): the name the disk has, the short one where there are no long ones */
static int sxs_file(const char *d, const char *name, char *shown)
{
    char f[MAX_PATH], sh[16];
    rex_path_join(d, name, f, MAX_PATH);
    if (GetFileAttributesA(f) != 0xFFFFFFFFUL) { rex_strlcpy(shown, name, 64); return 1; }
    if (lfn83(d, name, sh)) { lstrcpyA(shown, sh); return 1; }
    return 0;
}
/* a file as text, 0 characters as blanks; NULL: too large, or not there */
static char *sxs_text(const char *path, DWORD max, DWORD *len)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); DWORD n, got = 0, i; char *b;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    n = GetFileSize(h, NULL); b = n && n <= max ? (char *)malloc(n + 1) : NULL;
    if (b && (!ReadFile(h, b, n, &got, NULL) || got != n)) { free(b); b = NULL; }
    CloseHandle(h);
    if (b) { for (i = 0; i < n; i++) if (!b[i]) b[i] = ' '; b[n] = 0; *len = n; }
    return b;
}
/* the value of attribute at ("name") of the element that starts at p */
static int sxs_attr(const char *p, const char *at, char *out, int cap)
{
    int L = lstrlenA(at), n = 0; char q;
    for (; *p && *p != '>'; p++) {
        if ((p[-1] != ' ' && p[-1] != '\t' && p[-1] != '\r' && p[-1] != '\n') || rexl_strnicmp(p, at, L)) continue;
        p += L; while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (*p != '=') return 0;
        p++; while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        q = *p; if (q != '"' && q != '\'') return 0;
        for (p++; *p && *p != q && n < cap - 1; p++) out[n++] = *p;
        out[n] = 0; return *p == q && n > 0;
    }
    return 0;
}
/* the imports of the program FILE (in folder dir) that are in such an assembly: their names for the import table (g_al) */
static void deploy_sxs(const char *dir, const char *file)
{
    char *im, *q, *t = NULL, *p; DWORD v = GetVersion(), n = 0; int i, asked = 0;
    if (!(v & 0x80000000UL) && (LOBYTE(LOWORD(v)) > 5 || (LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v)) >= 1))) return;
    if (rexpe_is_dll(file) == 1) return;
    im = rexpe_import_dlls(file);
    for (q = im; q && *q; q += lstrlenA(q) + 1) {
        char s[64], an[64], ad[64], sub[MAX_PATH], mf[MAX_PATH], rel[130]; char *m, *e; DWORD mn;
        if (lstrlenA(q) >= 40 || rex_set_host(q) || sxs_file(dir, q, s) || rexh_has_dll(q)) continue;
        for (i = 0; i < g_nal; i++) if (!rex_stricmp(q, g_al[i][0])) break;
        if (i < g_nal || g_nal >= 40) continue;
        if (!asked) { asked = 1; t = sxs_text(file, 0x2000000UL, &n); }
        for (p = t; p && (p = strstr(p, "<dependentAssembly")) != NULL; ) {
            p += 18; e = strstr(p, "<assemblyIdentity"); if (!e) break;
            if (!sxs_attr(e + 17, "name", an, sizeof an) || !sxs_file(dir, an, ad)) continue;                 /* (its folder) */
            rex_path_join(dir, ad, sub, MAX_PATH);
            wsprintfA(rel, "%s.manifest", an); if (!sxs_file(sub, rel, s)) { wsprintfA(rel, "%s.dll", an); if (!sxs_file(sub, rel, s)) continue; }
            rex_path_join(sub, s, mf, MAX_PATH); m = sxs_text(mf, 0x100000UL, &mn); if (!m) continue;
            for (e = m; (e = strstr(e, "<file")) != NULL; ) {
                char fn[64]; e += 5;
                if (!sxs_attr(e, "name", fn, sizeof fn) || rex_stricmp(fn, q) || !sxs_file(sub, q, s) || lstrlenA(ad) + lstrlenA(s) > 38) continue;
                rex_strlcpy(g_al[g_nal][0], q, 40); wsprintfA(g_al[g_nal][1], "%s\\%s", ad, s); g_nal++;
                ldr_trace("REXLDR: import from the program's own assembly", g_al[g_nal - 1][1], 0, 0); e = NULL; break;
            }
            free(m);
            if (!e && g_nal && !rex_stricmp(g_al[g_nal - 1][0], q)) break;
        }
    }
    free(t); free(im);
}
