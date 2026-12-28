/*
 * fatres.c - runtime binding of the executive-resource API for the single
 * universal (NT 3.1 - 4.0) binary.
 *
 * The resource functions split across NT versions with no statically-
 * importable common set:
 *   - NT 3.1 exports the legacy names (ExInitializeResource,
 *     ExAcquireResourceExclusive/Shared, ExReleaseResourceForThread,
 *     ExDeleteResource) and operates the OLD ERESOURCE layout. It has no
 *     Lite forms.
 *   - NT 3.51+ export the Lite names (ExInitializeResourceLite, ...) and
 *     operate the NEW ERESOURCE layout. The legacy names still exist for
 *     source compatibility, but on NT 3.51 routing our Lite-era code through
 *     the legacy compat path mismatches the structure and faults inside the
 *     kernel's resource wait (bugcheck 0xA on a bogus wait object).
 *
 * A static import that the running kernel does not export makes the OS loader
 * reject the driver as "missing or corrupt", so neither name set can be
 * imported outright. Instead the driver imports none of them and, at
 * DriverEntry, finds ntoskrnl in memory and resolves each function by name -
 * preferring the Lite form, falling back to the legacy form. Each NT then
 * runs its own native, structurally-matched resource functions (and true
 * shared acquisition is preserved everywhere).
 */

#include "fat.h"

#ifdef FAT_NT31
ULONG        FatNtBuild       = 0;     /* 0: NT 3.1 (it exports no NtBuildNumber) */
#else
ULONG        FatNtBuild       = 2195;  /* set from PsGetVersion in DriverEntry */
#endif

#ifdef FAT_NT31

FAT_PINITRES FatpInitRes      = NULL;
FAT_PACQRES  FatpAcqExcl      = NULL;
FAT_PACQRES  FatpAcqShared    = NULL;
FAT_PDELRES  FatpDelRes       = NULL;
FAT_PRELRES  FatpRelForThread = NULL;

FAT_PVOLEVENT FatpVolEvent    = NULL;  /* FsRtlNotifyVolumeEvent (2000+) */
FAT_PTEARDOWNCTX FatpTeardownCtx = NULL; /* FsRtlTeardownPerStreamContexts (XP+) */
FAT_PLASTCHANCE  FatpLastChance  = NULL; /* IoRegisterLastChanceShutdownNotification (2000+) */
FAT_PPROCNOTIFY  FatpProcNotify  = NULL; /* PsSetCreateProcessNotifyRoutine (NT 3.5+) */
#ifdef FAT_CROSS
FAT_PALLOCTAG FatpAllocTag    = NULL;
FAT_PVOIDFN   FatpEnterCr     = NULL;
FAT_PVOIDFN   FatpLeaveCr     = NULL;
FAT_PGETTOP   FatpGetTop      = NULL;
FAT_PSETTOP   FatpSetTop      = NULL;
FAT_PREQPROC  FatpReqProc     = NULL;
FAT_PGETVFY   FatpGetVfy      = NULL;
FAT_PSETVFY   FatpSetVfy      = NULL;
#endif

BOOLEAN         FatNotifyLive = FALSE; /* TRUE once the FsRtlNotifyFull API is resolved (NT 3.51+) */
FAT_PNF_SYNC    FatpNfInit    = NULL;
FAT_PNF_SYNC    FatpNfUninit  = NULL;
FAT_PNF_CLEANUP FatpNfCleanup = NULL;
FAT_PNF_CHGDIR  FatpNfChgDir  = NULL;
FAT_PNF_REPORT  FatpNfReport  = NULL;

typedef BOOLEAN (NTAPI *FAT_PCANTRUNC)(PSECTION_OBJECT_POINTERS, PLARGE_INTEGER);
static FAT_PCANTRUNC FatpCanTrunc;      /* MmCanFileBeTruncated (NT 3.5+) */

static int FatpStrEq(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (*a == 0 && *b == 0);
}

/*
 * Walk ntoskrnl's export directory (the image is mapped at Base with sections
 * at their RVAs) and return the address of the named export, or NULL.
 */
static PVOID FatpFindExport(ULONG Base, const char *Name)
{
    ULONG   lfanew  = *(ULONG *)(Base + 0x3C);
    ULONG nt    = Base + lfanew;
    ULONG   expRva  = *(ULONG *)(nt + 0x78);     /* DataDirectory[0].VirtualAddress */
    ULONG ed;
    ULONG   nNames, funcsRva, namesRva, ordsRva, i;

    if (*(USHORT *)Base != 0x5A4D) return NULL;   /* 'MZ' */
    if (*(ULONG  *)nt   != 0x00004550) return NULL;/* 'PE\0\0' */
    if (expRva == 0) return NULL;

    ed       = Base + expRva;
    nNames   = *(ULONG *)(ed + 0x18);
    funcsRva = *(ULONG *)(ed + 0x1C);
    namesRva = *(ULONG *)(ed + 0x20);
    ordsRva  = *(ULONG *)(ed + 0x24);

    for (i = 0; i < nNames; i++) {
        ULONG   nameRva = *(ULONG  *)(Base + namesRva + i * 4);
        USHORT  ord     = *(USHORT *)(Base + ordsRva  + i * 2);
        ULONG   funcRva;
        if (FatpStrEq((const char *)(Base + nameRva), Name)) {
            funcRva = *(ULONG *)(Base + funcsRva + ord * 4);
            return (PVOID)(Base + funcRva);
        }
    }
    return NULL;
}

static PVOID FatpResolve2(ULONG Base, const char *Lite, const char *Legacy)
{
    PVOID p = FatpFindExport(Base, Lite);
    if (p == NULL) p = FatpFindExport(Base, Legacy);
    return p;
}

/*
 * Resolve the resource API against the running ntoskrnl. Called first thing in
 * DriverEntry, before any resource is initialised. Returns FALSE if ntoskrnl
 * could not be located or a function is missing (the driver then fails to
 * load cleanly rather than faulting later).
 */
BOOLEAN FatResolveResourceApi(VOID)
{
    /* KeInitializeEvent is imported from ntoskrnl, so its address lands inside
     * the ntoskrnl image; round down to the page and scan back to the 'MZ'. */
    ULONG p = ((ULONG)(PVOID)&KeInitializeEvent) & ~(ULONG)0xFFF;
    ULONG limit = p > 0x02000000 ? p - 0x02000000 : 0;            /* don't scan more than 32 MB */
    ULONG base = 0;

    for (; p > limit; p -= 0x1000) {
        if (!MmIsAddressValid((PVOID)p)) {       /* a discarded section between: later kernels */
            continue;
        }
        if (*(USHORT *)p == 0x5A4D) {            /* 'MZ' */
            ULONG lfanew = *(ULONG *)(p + 0x3C);
            if (lfanew < 0x1000 && *(ULONG *)(p + lfanew) == 0x00004550) {
                base = p;
                break;
            }
        }
    }
    if (base == 0) return FALSE;

    FatpInitRes      = (FAT_PINITRES)FatpResolve2(base, "ExInitializeResourceLite",        "ExInitializeResource");
    FatpAcqExcl      = (FAT_PACQRES) FatpResolve2(base, "ExAcquireResourceExclusiveLite",  "ExAcquireResourceExclusive");
    FatpAcqShared    = (FAT_PACQRES) FatpResolve2(base, "ExAcquireResourceSharedLite",     "ExAcquireResourceShared");
    FatpDelRes       = (FAT_PDELRES) FatpResolve2(base, "ExDeleteResourceLite",            "ExDeleteResource");
    FatpRelForThread = (FAT_PRELRES) FatpResolve2(base, "ExReleaseResourceForThreadLite",  "ExReleaseResourceForThread");

    {
        PULONG Build = (PULONG)FatpFindExport(base, "NtBuildNumber");
        FatNtBuild = (Build != NULL) ? (*Build & 0xFFFF) : 0;
    }

    /* Directory change-notification: present from NT 3.51 on. Missing on NT 3.1,
       which is not an error - the driver just falls back to the pending-until-
       cleanup path. Never affects the load result below. */
    FatpNfInit    = (FAT_PNF_SYNC)   FatpFindExport(base, "FsRtlNotifyInitializeSync");
    FatpNfUninit  = (FAT_PNF_SYNC)   FatpFindExport(base, "FsRtlNotifyUninitializeSync");
    FatpNfCleanup = (FAT_PNF_CLEANUP)FatpFindExport(base, "FsRtlNotifyCleanup");
    FatpNfChgDir  = (FAT_PNF_CHGDIR) FatpFindExport(base, "FsRtlNotifyFullChangeDirectory");
    FatpNfReport  = (FAT_PNF_REPORT) FatpFindExport(base, "FsRtlNotifyFullReportChange");
    FatNotifyLive = (BOOLEAN)(FatpNfInit && FatpNfUninit && FatpNfCleanup &&
                              FatpNfChgDir && FatpNfReport);

    /* Windows 2000+: volume events for the mount manager and the shell */
    FatpVolEvent  = (FAT_PVOLEVENT)  FatpFindExport(base, "FsRtlNotifyVolumeEvent");

    /* Windows XP+: per-stream filter contexts (System Restore, filter manager) */
    FatpTeardownCtx = (FAT_PTEARDOWNCTX)FatpFindExport(base, "FsRtlTeardownPerStreamContexts");

    /* Windows 2000+: a second shutdown notification after the hives are flushed */
    FatpLastChance = (FAT_PLASTCHANCE)FatpFindExport(base, "IoRegisterLastChanceShutdownNotification");

    /* NT 3.5+: process creation callbacks (the drive letter pass made when
       Session Manager is created) */
    FatpProcNotify = (FAT_PPROCNOTIFY)FatpFindExport(base, "PsSetCreateProcessNotifyRoutine");

#ifdef FAT_CROSS
    /* NT 3.51+: the per-thread top-level IRP and device-to-verify, the
       requestor process, critical regions and tagged pool. The get/set pairs
       are taken together or not at all, so the slot they share stays one. */
    FatpAllocTag  = (FAT_PALLOCTAG)  FatpFindExport(base, "ExAllocatePoolWithTag");
    FatpEnterCr   = (FAT_PVOIDFN)    FatpFindExport(base, "KeEnterCriticalRegion");
    FatpLeaveCr   = (FAT_PVOIDFN)    FatpFindExport(base, "KeLeaveCriticalRegion");
    if (FatpEnterCr == NULL || FatpLeaveCr == NULL) {
        FatpEnterCr = FatpLeaveCr = NULL;
    }
    FatpGetTop    = (FAT_PGETTOP)    FatpFindExport(base, "IoGetTopLevelIrp");
    FatpSetTop    = (FAT_PSETTOP)    FatpFindExport(base, "IoSetTopLevelIrp");
    if (FatpGetTop == NULL || FatpSetTop == NULL) {
        FatpGetTop = NULL; FatpSetTop = NULL;
    }
    FatpReqProc   = (FAT_PREQPROC)   FatpFindExport(base, "IoGetRequestorProcess");
    FatpGetVfy    = (FAT_PGETVFY)    FatpFindExport(base, "IoGetDeviceToVerify");
    FatpSetVfy    = (FAT_PSETVFY)    FatpFindExport(base, "IoSetDeviceToVerify");
    if (FatpGetVfy == NULL || FatpSetVfy == NULL) {
        FatpGetVfy = NULL; FatpSetVfy = NULL;
    }
#endif

    FatpCanTrunc = (FAT_PCANTRUNC)FatpFindExport(base, "MmCanFileBeTruncated");

    return (FatpInitRes && FatpAcqExcl && FatpAcqShared &&
            FatpDelRes && FatpRelForThread);
}

BOOLEAN FatCanFileBeTruncated(PSECTION_OBJECT_POINTERS Section, PLARGE_INTEGER NewSize)
{
    return (BOOLEAN)((FatpCanTrunc != NULL) ? FatpCanTrunc(Section, NewSize) : TRUE);
}

#endif /* FAT_NT31 */
