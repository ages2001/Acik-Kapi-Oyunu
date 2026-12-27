/*
 * mfplat_fwd.c - MFPLAT.DLL's work queue functions, which are RTWORKQ.DLL's
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine exports them as forwarders ("MFCancelWorkItem = rtworkq.RtwqCancelWorkItem").
 * Windows NT 3.1's loader does not follow those: here they are jumps.
 */
#define FWD(name, target) __asm__(".globl _" name "\n_" name ":\n\tjmp *__imp__" target "\n")

FWD("MFAddPeriodicCallback@12", "RtwqAddPeriodicCallback@12");
FWD("MFAllocateSerialWorkQueue@8", "RtwqAllocateSerialWorkQueue@8");
FWD("MFAllocateWorkQueueEx@8", "RtwqAllocateWorkQueue@8");
FWD("MFBeginRegisterWorkQueueWithMMCSSEx@24", "RtwqBeginRegisterWorkQueueWithMMCSS@24");
FWD("MFBeginUnregisterWorkQueueWithMMCSS@12", "RtwqBeginUnregisterWorkQueueWithMMCSS@12");
FWD("MFCancelWorkItem@8", "RtwqCancelWorkItem@8");
FWD("MFCreateAsyncResult@16", "RtwqCreateAsyncResult@16");
FWD("MFEndRegisterWorkQueueWithMMCSS@8", "RtwqEndRegisterWorkQueueWithMMCSS@8");
FWD("MFEndUnregisterWorkQueueWithMMCSS@4", "RtwqEndUnregisterWorkQueueWithMMCSS@4");
FWD("MFGetWorkQueueMMCSSClass@12", "RtwqGetWorkQueueMMCSSClass@12");
FWD("MFGetWorkQueueMMCSSTaskId@8", "RtwqGetWorkQueueMMCSSTaskId@8");
FWD("MFGetWorkQueueMMCSSPriority@8", "RtwqGetWorkQueueMMCSSPriority@8");
FWD("MFJoinWorkQueue@12", "RtwqJoinWorkQueue@12");
FWD("MFLockPlatform@0", "RtwqLockPlatform@0");
FWD("MFLockSharedWorkQueue@16", "RtwqLockSharedWorkQueue@16");
FWD("MFLockWorkQueue@4", "RtwqLockWorkQueue@4");
FWD("MFPutWaitingWorkItem@16", "RtwqPutWaitingWorkItem@16");
FWD("MFRegisterPlatformWithMMCSS@12", "RtwqRegisterPlatformWithMMCSS@12");
FWD("MFRemovePeriodicCallback@4", "RtwqRemovePeriodicCallback@4");
FWD("MFScheduleWorkItemEx@16", "RtwqScheduleWorkItem@16");
FWD("MFUnregisterPlatformFromMMCSS@0", "RtwqUnregisterPlatformFromMMCSS@0");
FWD("MFUnjoinWorkQueue@8", "RtwqUnjoinWorkQueue@8");
FWD("MFUnlockPlatform@0", "RtwqUnlockPlatform@0");
FWD("MFUnlockWorkQueue@4", "RtwqUnlockWorkQueue@4");
