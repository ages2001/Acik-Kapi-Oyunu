p='/home/claude/wt/office/src/loader/rexldr.c'
s=open(p,encoding='latin1').read()
a=s.index("    if (rc == REXPE_ERR_NOTFOUND || rc == REXPE_ERR_NOIMPORT) {\n        /* no import to redirect, yet this loader")
b=s.index("    if (rc != REXPE_OK) {\n        DeleteFileA(tmp);\n        if (rc == REXPE_ERR_NOTFOUND || rc == REXPE_ERR_NOIMPORT) {",a)
new='''    if (rc == REXPE_ERR_NOTFOUND || rc == REXPE_ERR_NOIMPORT) {
        /* no import to redirect, yet this system refuses the file as it is: a
         * program marked for a newer Windows, or a DLL of resources without a
         * relocation table (measured: OSETUPUI.DLL of Office 2007's setup -
         * ERROR_BAD_EXE_FORMAT on NT 3.1) */
        int ma, mi, ch = 0, one = 0, r, dll = rexpe_is_dll(path);
        int fix = dll && (is9x || LOBYTE(LOWORD(GetVersion())) < 5) && rexpe_no_fixups(path);
        rexh_subsys_max(&ma, &mi);
        DeleteFileA(tmp);
        if ((fix || !dll) && CopyFileA(path, tmp, FALSE)) {
            SetFileAttributesA(tmp, FILE_ATTRIBUTE_NORMAL);
            if (rexpe_lower_subsystem(tmp, ma, mi, &ch) == REXPE_OK && (fix || ch)) {
                if (!is9x && LOBYTE(LOWORD(GetVersion())) < 4) rexpe_one_language(tmp, GetUserDefaultLangID(), &one);      /* NT 3.x resource search */
                r = rexpe_mark(tmp, path, fix);
                ldr_trace("REXLDR: made loadable, no imports to redirect", path, (DWORD)((ch << 16) | (fix << 8) | one), (DWORD)r);
                if (r == REXPE_OK || !fix) { rc = REXPE_OK; bare = 1; }
            }
        }
    }
'''
s=s[:a]+new+s[b:]
open(p,'w',encoding='latin1').write(s)
