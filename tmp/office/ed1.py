import re
p='/home/claude/wt/office/src/core/rexpe.c'
s=open(p,encoding='latin1').read()
a=s.index("/* An empty section named .rex: the sign that a file was changed")
b=s.index("int rexpe_lower_subsystem(const char *path, int major, int minor, int *changed)")
new='''/* A DLL without a relocation table that is not marked as stripped of one: the
 * linkers from Visual C++ 2002 on write that for a DLL of resources only, in
 * which nothing needs relocating.  NT 3.1's loader takes the missing table for
 * "cannot be moved": when the preferred address is taken (0x400000, the
 * program's own, is these DLLs' usual one) it refuses the DLL with
 * STATUS_INVALID_IMAGE_FORMAT, error 193 (measured, and read in NTDLL). */
int rexpe_no_fixups(const char *path)
{
    PEV v; int r;
    if (pe_open2(path, &v, NULL, 0, 1) != REXPE_OK) return 0;
    r = (v.fh->Characteristics & 0x2001) == 0x2000 && v.nrva > 5 && !v.dd[5].VirtualAddress;
    pe_close(&v);
    return r;
}

/* A section named .rex without imports in it: the sign that a file was changed,
 * for one that has none to redirect - whoever reads the file gets the original
 * then (shimapi167.c) and an update of RetroExtender starts from that.
 * fixups: with an empty relocation table (one block that names nothing), what
 * the linkers of the nineties wrote for a DLL of resources, see above.
 * path is the changed copy of orig, the latter as long as the former. */
int rexpe_mark(const char *path, const char *orig, int fixups)
{
    PEV v; int rc, s; u32 end = 0, raw, rawsz, data[5]; SECH ns;
    rc = pe_open(path, &v, NULL, 0);
    if (rc != REXPE_OK) return rc;
    if (v.headers_end + sizeof(SECH) > v.sizeofheaders) { pe_close(&v); return REXPE_ERR_NOROOM; }
    for (s = 0; s < v.nsec; s++) {
        u32 e = v.sec[s].VirtualAddress + (v.sec[s].VirtualSize ? v.sec[s].VirtualSize : v.sec[s].SizeOfRawData);
        if (e > end) end = e;
    }
    end = alignup(end, v.secalign);
    rawsz = v.filealign ? v.filealign : 0x200;
    raw = alignup((u32)v.size, rawsz);
    memset(&ns, 0, sizeof ns);
    memcpy(ns.Name, ".rex\\0\\0\\0\\0", 8);
    ns.VirtualSize = sizeof data; ns.VirtualAddress = end; ns.SizeOfRawData = rawsz; ns.PointerToRawData = raw;
    ns.Characteristics = SCN_IDATA | SCN_READ;
    memcpy((u8 *)(v.sec + v.nsec), &ns, sizeof ns);
    v.fh->NumberOfSections = (u16)(v.nsec + 1);
    *(u32 *)(v.opt + v.sizeofimage_off) = alignup(end + sizeof data, v.secalign);
    memset(data, 0, sizeof data);
    memcpy(data, "REX", 4);
    data[2] = end; data[3] = 12;                 /* page, size of the block; two entries of type 0 (nothing) follow */
    if (fixups && v.nrva > 5) { v.dd[5].VirtualAddress = end + 8; v.dd[5].Size = 12; }
    rc = pe_put(&v, orig, path, raw, data, sizeof data, rawsz);
    pe_close(&v);
    return rc;
}

'''
s=s[:a]+new+s[b:]
open(p,'w',encoding='latin1').write(s)
p='/home/claude/wt/office/src/core/rexpe.h'
s=open(p,encoding='latin1').read()
s=s.replace('''int rexpe_mark(const char *path);                             /* an empty .rex section: "changed by RetroExtender" */
''','''int rexpe_no_fixups(const char *path);                        /* a DLL of resources, without a relocation table */
int rexpe_mark(const char *path, const char *orig, int fixups); /* a .rex section without imports: "changed by RetroExtender" */
''')
open(p,'w',encoding='latin1').write(s)
p='/home/claude/wt/office/src/loader/rexldr.c'
s=open(p,encoding='latin1').read()
a=s.index("    if (rc == REXPE_ERR_NOTFOUND || rc == REXPE_ERR_NOIMPORT) {\n        /* no import to redirect, but marked")
b=s.index("    if (rc != REXPE_OK) {\n        DeleteFileA(tmp);\n        if (rc == REXPE_ERR_NOTFOUND || rc == REXPE_ERR_NOIMPORT) {",a)
new='''    if (rc == REXPE_ERR_NOTFOUND || rc == REXPE_ERR_NOIMPORT) {
        /* no import to redirect, yet this loader refuses the file as it is: a
         * program marked for a newer Windows, or a DLL of resources without a
         * relocation table (measured: OSETUPUI.DLL of Office 2007's setup -
         * ERROR_BAD_EXE_FORMAT on NT 3.1) */
        int ma, mi, ch = 0, one = 0, old = is9x || LOBYTE(LOWORD(GetVersion())) < 5, fix = old && rexpe_no_fixups(path);
        rexh_subsys_max(&ma, &mi);
        DeleteFileA(tmp);
        if (CopyFileA(path, tmp, FALSE)) {
            SetFileAttributesA(tmp, FILE_ATTRIBUTE_NORMAL);
            if (rexpe_lower_subsystem(tmp, ma, mi, &ch) == REXPE_OK && (ch || fix)) {
                if (!is9x && LOBYTE(LOWORD(GetVersion())) < 4) rexpe_one_language(tmp, GetUserDefaultLangID(), &one);      /* NT 3.x resource search */
                rc = rexpe_mark(tmp, path, fix);
                ldr_trace("REXLDR: made loadable, no imports to redirect", path, (DWORD)((ch << 16) | (fix << 8) | one), (DWORD)rc);
                bare = rc == REXPE_OK;
            }
        }
    }
'''
s=s[:a]+new+s[b:]
open(p,'w',encoding='latin1').write(s)
