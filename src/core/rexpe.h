/*
 * rexpe.h - PE import-table patcher (the RetroExtender core enabler)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Rewrites a copy of a target executable/DLL so that a chosen set of imported
 * functions are resolved from REXSHIM.DLL instead of from the host system DLL
 * that lacks them.  This is what lets a modern binary load at all on an OS
 * whose kernel32/user32 do not export those entry points - without modifying
 * a single operating-system file.
 *
 * The patcher is written freestanding (no windows.h) so the very same source
 * builds as a Linux host tool for testing and as REXPATCH.EXE for the target.
 */
#ifndef REXPE_H
#define REXPE_H

#ifdef __cplusplus
extern "C" {
#endif

#define REXPE_OK            0
#define REXPE_ERR_OPEN      1
#define REXPE_ERR_FORMAT    2
#define REXPE_ERR_NOROOM    3   /* not enough header padding for a section    */
#define REXPE_ERR_NOIMPORT  4
#define REXPE_ERR_NOTFOUND  5   /* none of the requested names were imported  */
#define REXPE_ERR_MEM       6
#define REXPE_ERR_WRITE     7

/*
 * Redirect each imported name in 'names' to 'shimdll'.
 *   infile  - source binary (never modified)
 *   outfile - patched copy to create (may equal infile to patch in place, but
 *             not for a file of 4 MB and more with data behind its last section)
 *   shimdll - e.g. "REXSHIM.DLL"
 *   names   - array of exact imported symbol names to redirect
 *   nnames  - count
 *   nredir  - optional out: how many names were actually found & redirected
 *   err/errsz - optional human-readable error buffer
 * Returns a REXPE_* code.
 */
/* keep (optional): called for every candidate import as keep(srcdll, name,
 * ctx); return 0 to leave that import alone.  REXSETUP passes a host check so
 * only the functions the running OS really lacks are redirected. */
typedef int (*rexpe_keep_fn)(const char *srcdll, const char *name, void *ctx);
typedef struct {
    const char *dll; const char *const *names; int n;
    rexpe_keep_fn keep; void *ctx;
} rexpe_group;

/* Redirect several groups of imports, each to its own shim DLL, in ONE pass. */
int rexpe_patch_groups(const char *infile, const char *outfile,
                       const rexpe_group *groups, int ngroups,
                       int *nredir, char *err, int errsz);

#define REXPE_MAXREN 640        /* renames in one call (QEMU 7.2 imports 34 DLLs with long names, on top of the ones REX has) */
/* The same in one pass, plus whole-DLL renames: every descriptor importing
 * ren[i][0] (case-insensitive) is repointed at ren[i][1] - for DLLs the host
 * does not have at all (uxtheme.dll on 2000, dwmapi.dll on XP).  Everything
 * goes into ONE appended section, so even images whose header has room for
 * a single extra section header can be patched. */
int rexpe_patch_ex(const char *infile, const char *outfile,
                   const rexpe_group *groups, int ngroups,
                   const char *const (*ren)[2], int nren,
                   int *nredir, int *nrenamed, char *err, int errsz);

/* rexpe_patch_ex plus preloads: for every pre[i] = { dll, export } the image
 * gets a static import of that export, so the DLL is loaded with the process.
 * Pre-Vista loaders allocate implicit TLS (__declspec(thread), C++11
 * thread_local, Rust #[thread_local]) only for modules present at process
 * start; a DLL with a TLS directory that the program LoadLibrary()s later
 * crashes on its first TLS access.  Preloading fixes exactly that.
 * ren[i][0] may end in '*' (prefix match: "api-ms-win-core-*"). */
int rexpe_patch_ex2(const char *infile, const char *outfile,
                    const rexpe_group *groups, int ngroups,
                    const char *const (*ren)[2], int nren,
                    const char *const (*pre)[2], int npre,
                    int *nredir, int *nrenamed, char *err, int errsz);

/* Windows 9x: rewrite direct PEB reads (mov r32, fs:[30h]) to REXCORE's
 * NT-layout PEB (REXCORE!RexPeb) in every following rexpe_patch_ex2 call */
void rexpe_set_pebfix(int on);
/* rebuild imports for loaders that bind by FirstThunk (Windows NT 3.1) */
void rexpe_set_iatrel(int on);
/* the delay imports of these DLLs keep the DLL's name (n = 0: none again); the
 * static imports are renamed as the caller's list says */
void rexpe_set_delay_keep(const char *const *names, int n);
/* the output exists already and holds this input's data behind the last
 * section (a big file prepared before): only the image and the new section
 * are written */
void rexpe_set_keeptail(int on);
/* every following rexpe_patch_ex2 call gives the image this preferred address
 * (see rexpe_rebase; 0: as it is) */
void rexpe_set_base(unsigned long base);
/* the output is this input prepared before, for the same address: only the
 * parts with imports are read, moved and written again (Chrome's DLL has 270
 * MB; NT 3.1 in QEMU took 13 minutes for all of it) */
void rexpe_set_again(int on);
int  rexpe_can_again(const char *path, const char *orig, unsigned long base);
/* ... and leave its relocation table out when the image is larger than this
 * (the largest one the system's kernel takes; 0: no limit) */
void rexpe_set_maximage(unsigned long n);
/* a program whose image would be larger than max because of its resources: a copy without the large ones (rexpe.c).  1: written */
#define REXPE_FAR 0x40000000UL          /* in OffsetToData: this resource is in the original file, at the RVA without this bit */
int rexpe_thin(const char *infile, const char *outfile, unsigned long max);
/* called while a big file is copied (bytes done, bytes in all); NULL: nobody */
void rexpe_set_progress(void (*fn)(long done, long total));
/* told about what will make the image's load fail (an import by a number that
 * has no name, tools/mkords.py); NULL: nobody */
void rexpe_set_note(void (*fn)(const char *what, const char *detail));
/* exported names of a DLL file: "a\0b\0\0" (malloc; NULL on error) */
char *rexpe_export_names(const char *path);
int rexpe_export_find(const char *ex, const char *fn, const char **fwd);
/* the DLL names an image imports: "a\0b\0\0" (malloc; NULL on error) */
char *rexpe_import_dlls(const char *path);
char *rexpe_import_names(const char *path, const char *dll);   /* what it imports from one of them: names, "#12" for an ordinal */
char *rexpe_delay_dlls(const char *path);  /* ... and the DLLs it delay-loads */
/* Windows 9x: resource IDs of 8000h and more become ID & 7FFFh (the 9x loader
 * refuses an image with such IDs); *changed = IDs renumbered */
int rexpe_low_resids(const char *path, int *changed);
/* Windows 9x: sections holding import address tables become writable (pages
 * of a read-only section come back from the file, unbound); *changed = sections */
int rexpe_iat_writable(const char *path, int nodir, int *changed);     /* nodir: only a file whose IAT has no data directory of its own */
/* make an export return at once ("ret" / "ret argbytes") */
int rexpe_neuter_export(const char *path, const char *name, int argbytes);

/* First exported name of a DLL (for a preload import); 0 on success */
int rexpe_first_export(const char *path, char *name, int namesz);

/* 1 when the image has a TLS directory (implicit thread-local storage) */
int rexpe_has_tls(const char *path);
int rexpe_managed(const char *path);      /* .NET: 1 IL only, 2 with native code, 0 no */
/* the entry stub of a DLL with thread-local storage that calls
 * REXCORE!RexTlsEntry first (the image must import it already) */
int rexpe_tls_entry(const char *path);
/* a packed DLL, and the entry stub through which it sees the header it came
 * with (REXCORE!RexHdrEntry, imported already; orig: the file before it was prepared) */
int rexpe_packed(const char *path);
int rexpe_hdr_entry(const char *path, const char *orig);
void rexpe_set_tlscb(int on);             /* ... and the callbacks are REXCORE's to call, not NTDLL's (Windows NT 3.x) */
/* Windows 9x: the TLS directory of a DLL with that stub is moved out of the
 * loader's sight (its loader refuses such a DLL in LoadLibrary) */
int rexpe_tls_hide(const char *path);
/* Windows 9x: at least this much of the stack is there from the start (SizeOfStackCommit) */
int rexpe_stack_commit(const char *path, unsigned long min);
/* Keep one language of every resource: the entry for `lang`, else its
 * primary language, else US English, else neutral, else the first.  (NT 3.1's
 * resource search aborts on some directories with several languages.) */
int rexpe_one_language(const char *path, unsigned lang, int *changed);

int rexpe_patch(const char *infile, const char *outfile,
                const char *shimdll, const char *const *names, int nnames,
                int *nredir, char *err, int errsz);

/*
 * Repoint a whole import descriptor from one DLL to another (for DLLs that do
 * not exist on the target at all, e.g. dwmapi.dll on XP).  'todll' must export
 * every name that descriptor imports.
 */
int rexpe_redirect_dll(const char *infile, const char *outfile,
                       const char *fromdll, const char *todll,
                       char *err, int errsz);

/*
 * Lower an image's subsystem version to major.minor when it is higher (the
 * loader of Windows 2000 refuses an EXE marked 5.01, NT 4.0 one marked 5.00,
 * ...).  Patches the file in place.  *changed (optional) receives 1 when the
 * file was modified.  DLLs are not checked by any loader, so callers apply
 * this to EXEs.
 */
int rexpe_lower_subsystem(const char *path, int major, int minor, int *changed);
int rexpe_no_fixups(const char *path);                        /* a DLL of resources, without a relocation table */
int rexpe_mark(const char *path, const char *orig, int fixups); /* a .rex section without imports: "changed by RetroExtender" */

/*
 * Preferred load addresses.  A DLL that cannot be mapped at the address in
 * its header (another module is already there) is relocated by the loader in
 * every process that loads it; on Windows before Vista each page so changed
 * becomes private memory of that process.  Linkers give every DLL the same
 * default (10000000h), so all DLLs of a program but the first collide.
 *
 * rexpe_span    the address range the image asks for and what it is
 * rexpe_rebase  moves a 32-bit image to another preferred address in the
 *               file: every entry of its base relocation table is applied
 *               (what the loader would do at run time) and ImageBase set.
 *               The address must be a multiple of 64 KB.  Nothing is written
 *               unless every entry can be applied in the file; an image
 *               without relocations (stripped) is refused.
 * rexpe_unbind  removes "bound import" information (addresses of another
 *               DLL's functions stored at link time, valid only while that
 *               DLL keeps its address); the loader then resolves by name.
 */
#define REXPE_SPAN_DLL     1
#define REXPE_SPAN_64      2
#define REXPE_SPAN_X86     4
#define REXPE_SPAN_MOVABLE 8
int rexpe_span(const char *path, unsigned long *base, unsigned long *size, int *flags);
int rexpe_rebase(const char *path, unsigned long newbase, int *changed);
int rexpe_unbind(const char *path, int *changed);

/* 1 when the image is a DLL, 0 when an EXE, <0 on error */
int rexpe_is_dll(const char *path);

const char *rexpe_strerror(int code);

#ifdef __cplusplus
}
#endif

#endif /* REXPE_H */
