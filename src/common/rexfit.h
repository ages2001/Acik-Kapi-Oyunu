/*
 * rexfit.h - RetroExtender: what every prepared file gets for this Windows,
 *            whichever tool prepared it
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REXSETUP (packages) and REXLDR (programs of any origin) bind a file's
 * imports each in its own way; the changes below belong to the system, not to
 * the tool.  They were in two places once, and what Windows 9x needs was
 * missing in REXLDR's: measured on Windows 95, Notepad++ 8.9.9.1 installed by
 * its own installer called through an import table that had been read again
 * from the file, unbound (rexpe_iat_writable), and ended in a stack overflow.
 *
 * Needs rexpe.h, rexhost.h (rexh_subsys_max).
 */
#ifndef REXFIT_H
#define REXFIT_H

#define REXFIT_RESID    1       /* resource numbers of 8000h and more lowered (9x) */
#define REXFIT_IAT      2       /* import tables' sections made writable (9x) */
#define REXFIT_ONELANG  4       /* one language per resource kept (NT 3.x) */

/* *rc: the result of the version change; the return value: REXFIT_ bits */
static int rexf_fit(const char *file, int *rc, int *ma, int *mi, int *changed)
{
    int isdll = rexpe_is_dll(file), n, f = 0; DWORD v = GetVersion();
    *rc = REXPE_ERR_NOTFOUND; *ma = *mi = 0; *changed = 0;
    if (isdll != 0 && isdll != 1) return 0;
    /* EXEs and DLLs alike: NT 3.x refuses a DLL with a newer subsystem
     * version (STATUS_INVALID_IMAGE_FORMAT) and so does Windows 95 ("The
     * ...\\MOZGLUE.DLL file expects a newer version of Windows", seen on 95
     * RTM); the NT 4.0 and later loaders ignore a DLL's version, where
     * lowering it changes nothing.  (5.01 -> 5.00 on 2000) */
    rexh_subsys_max(ma, mi);
    *rc = rexpe_lower_subsystem(file, *ma, *mi, changed);
    if (v & 0x80000000UL) {
        if (isdll == 0) rexpe_stack_commit(file, 0x40000UL);
        /* resource IDs of 8000h and more make the loader of 9x refuse the
         * image (ERROR_BAD_FORMAT); they become ID & 7FFFh, REXUNI finds them so */
        n = 0; rexpe_low_resids(file, &n); if (n) f |= REXFIT_RESID;
        n = 0; rexpe_iat_writable(file, 0, &n); if (n) f |= REXFIT_IAT;
    } else if (LOBYTE(LOWORD(v)) < 4) {
        /* the resource search of NT 3.x gives up on some directories with
         * many languages - the ReactOS runtime DLLs carry 35 */
        n = 0; rexpe_one_language(file, GetUserDefaultLangID(), &n); if (n) f |= REXFIT_ONELANG;
    }
    /* The loader of Windows NT writes the addresses into a read-only table all
     * the same: it lifts the protection from what the IAT's data directory
     * names, or, in a file without one (Borland's linker), from the section of
     * the import directory.  REX's new import directory lies in a section of
     * its own, so the old one stayed read-only: "failed to initialize properly
     * (0xc0000005)", GoldWave 5.70's installer on Windows 2000 */
    if (!(v & 0x80000000UL)) { n = 0; rexpe_iat_writable(file, 1, &n); if (n) f |= REXFIT_IAT; }
    return f;
}
#endif
