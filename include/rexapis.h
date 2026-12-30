/*
 * rexapis.h - canonical list of APIs that REXSHIM.DLL provides
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Kept in sync with src/shim/exports.txt.  REXLDR / REXSETUP use this list for
 * "AutoRedirect": when a profile does not name specific imports, every one of
 * these names that the target actually imports is redirected to REXSHIM.
 */
#ifndef REXAPIS_H
#define REXAPIS_H

static const char *const REX_SHIM_APIS[] = {
    /* batch 11: NT 3.x / 95 RTM (host-checked) */
    "GetSystemTimeAsFileTime", "lstrcpynW", "CreateHardLinkW", "EnumSystemLocalesW", "CryptAcquireContextW", "CryptSignHashW", "GetSecurityInfo", "GetNamedSecurityInfoW", "SetNamedSecurityInfoW", "SetEntriesInAclW", "BuildTrusteeWithSidW", "LogonUserW", "CreateProcessAsUserW",
    "GetVersionExA", "GetVersionExW", "GetEnvironmentStringsA", "GetEnvironmentStringsW", "FreeEnvironmentStringsW",
    "FreeEnvironmentStringsA", "DisableThreadLibraryCalls", "FreeLibraryAndExitThread",
    "GetHandleInformation", "SetHandleInformation", "GetProcessAffinityMask",
    "SetThreadAffinityMask", "GetProcessHeaps", "HeapCompact", "HeapLock", "HeapUnlock",
    "HeapValidate", "HeapWalk", "IsValidLocale", "AreFileApisANSI", "GetSystemTimeAdjustment",
    "GetDateFormatA", "GetTimeFormatA", "SystemTimeToTzSpecificLocalTime", "GetShortPathNameW", "GetShortPathNameA",
    "CreateIoCompletionPort", "PostQueuedCompletionStatus", "GetQueuedCompletionStatus",
    "CancelIo", "CopyFileExW", "GetDiskFreeSpaceExW", "GetDiskFreeSpaceExA", "SHGetDiskFreeSpaceExA", "SHGetDiskFreeSpaceExW", "GetFileAttributesExA",
    "GetFileAttributesExW", "FindFirstFileExW", "GetLongPathNameW", "SignalObjectAndWait",
    "VirtualAllocEx", "VirtualFreeEx", "SetCriticalSectionSpinCount",
    "SetThreadIdealProcessor", "SetThreadExecutionState", "GetSystemPowerStatus",
    "CreateToolhelp32Snapshot", "Process32FirstW", "Process32NextW", "RtlNtStatusToDosError",
    "PathFindFileNameW", "PathRemoveFileSpecW", "PathStripPathW", "PathStripToRootW",
    "PathAppendW", "PathCanonicalizeW", "PathCombineW", "PathCommonPrefixW",
    "PathIsUNCServerShareW", "PathQuoteSpacesW", "PathUnquoteSpacesW",
    "PathUnExpandEnvStringsW", "StrStrIW", "CoTaskMemAlloc", "CoTaskMemFree", "CoInitializeEx",
    "CoInitialize", "CoUninitialize", "OleInitialize", "OleUninitialize", "CoCreateInstance",
    "CoCreateGuid", "StringFromGUID2", "StringFromCLSID", "StringFromIID", "CLSIDFromString",
    "IIDFromString", "PropVariantClear", "PropVariantCopy", "ReleaseStgMedium",
    "SysAllocStringLen", "SysAllocString", "SysFreeString", "SysStringLen", "VariantInit",
    "VariantClear", "WSASocketW", "WSAIoctl", "WSCGetProviderPath", "GradientFill",
    "CreateEnvironmentBlock", "DestroyEnvironmentBlock", "GetSysColorBrush", "LoadImageW",
    "FindWindowExW", "MessageBoxIndirectW", "ShellExecuteExW", "SHGetSpecialFolderLocation",
    "SHGetPathFromIDListW", "SHGetFileInfoW", "SHFileOperationW", "SHChangeNotify",
    "SHBrowseForFolderW", "CryptAcquireContextA", "CryptReleaseContext", "CryptCreateHash",
    "CryptDestroyHash", "CryptDestroyKey", "CryptHashData", "CryptGetHashParam",
    "CryptSetHashParam", "CryptVerifySignatureA", "CryptGenRandom", "ImpersonateLoggedOnUser",
    "DuplicateTokenEx", "SetSecurityInfo", "ImageList_Create", "ImageList_AddMasked",
    "ImageList_Destroy",
    /* batch 12 (shimapi12.c) */
    "LoadIconMetric", "LoadIconWithScaleDown", "SHRestricted",
    "GetLocaleInfoA", "CompareStringA", "LCMapStringA", "GetStringTypeExA", "GetStringTypeA", "GetStringTypeW",
    "lstrcpynA", "IsDBCSLeadByteEx", "ConvertDefaultLocale", "GetUserDefaultUILanguage",
    "GetSystemDefaultUILanguage", "InterlockedExchangeAdd", "GetCPInfoExW", "GetNumberFormatW",
    "GetCompressedFileSizeW", "MoveFileWithProgressW", "FindFirstFileExA",
    "GetPhysicallyInstalledSystemMemory", "GetSystemWindowsDirectoryW", "QueueUserAPC",
    "QueueUserWorkItem", "CreateTimerQueueTimer", "DeleteTimerQueueTimer", "Process32First",
    "Process32Next", "BaseCheckAppcompatCache", "memchr", "strchr", "strcmp", "strcpy",
    "strcspn", "wcslen", "wcscspn", "wcstol", "bsearch", "_vsnprintf", "_vsnwprintf", "sprintf",
    "vDbgPrintExWithPrefix", "RtlDllShutdownInProgress", "RtlIsThreadWithinLoaderCallout",
    "RtlInitializeCriticalSection", "RtlDeleteCriticalSection", "RtlEnterCriticalSection",
    "RtlLeaveCriticalSection", "RtlAssert", "RtlRaiseException", "RtlInitializeBitMap",
    "RtlSetBits", "RtlAreBitsSet", "RtlAreBitsClear", "RtlTimeToSecondsSince1970",
    "RtlSecondsSince1970ToTime", "RtlCreateUnicodeStringFromAsciiz",
    "RtlUnicodeToMultiByteSize", "RtlIntegerToUnicodeString", "RtlUnicodeStringToInteger",
    "InsertMenuItemW", "GetMenuItemInfoW", "SetMenuItemInfoW", "CheckMenuRadioItem",
    "GetMenuDefaultItem", "SetMenuDefaultItem", "TrackPopupMenuEx", "CharPrevExA",
    "ChildWindowFromPointEx", "GetScrollInfo", "SetScrollInfo", "GetScrollBarInfo", "DrawEdge",
    "DrawFrameControl", "DrawStateW", "DrawTextExW", "DrawIconEx", "CopyImage", "FlashWindowEx",
    "GetComboBoxInfo", "RegisterClassExW", "GetClassInfoExW", "GetKeyboardLayout",
    "GetKeyboardLayoutList", "MapVirtualKeyExW", "ToUnicodeEx", "ToAsciiEx", "NotifyWinEvent",
    "SetProcessDefaultLayout", "UpdateLayeredWindow", "GetWindowRgn", "SetWindowRgn",
    "SendInput", "TrackMouseEvent", "MsgWaitForMultipleObjectsEx", "GetMonitorInfoW",
    "SetSystemTimer", "KillSystemTimer", "User32InitializeImmEntryTable", "CreateDIBSection",
    "GetDIBColorTable", "SetDIBColorTable", "GdiAlphaBlend", "AlphaBlend", "TransparentBlt",
    "GetLayout", "GetTextCharsetInfo", "TranslateCharsetInfo", "GdiGetCodePage",
    "GdiGetCharDimensions", "GetCharWidthInfo", "GetGlyphIndicesW", "GetCharWidthI",
    "GetCharABCWidthsI", "AddFontMemResourceEx", "EnumFontFamiliesExW", "GetTransform",
    "SHGetSpecialFolderPathW", "ExtractIconExW", "SHAddToRecentDocs", "SHAppBarMessage",
    "Shell_NotifyIconW", "SHGetDesktopFolder", "SHGetFolderLocation", "SHGetMalloc",
    "CoSetProxyBlanket", "CoLockObjectExternal", "OleLockRunning", "IsAccelerator",
    "OleCreateMenuDescriptor", "OleDestroyMenuDescriptor", "OleTranslateAccelerator",
    "SysAllocStringByteLen", "SysStringByteLen", "VariantCopy", "RegDeleteKeyExW",
    "AddAccessAllowedAceEx", "AddAccessDeniedAceEx", "GetCurrentHwProfileA",
    "GetProcessMemoryInfo", "GetIfEntry", "SetSuspendState", "PropVariantChangeType",
    "PropVariantCompareEx",
    /* batch 13 (shimapi13.c) */
    "AddDllDirectory", "RemoveDllDirectory", "CopyFile2", "GetCurrentThreadStackLimits",
    "GetActiveProcessorCount", "GetErrorMode", "NeedCurrentDirectoryForExePathW",
    "GetComputerNameExW", "PathCchSkipRoot", "PathCchCombineEx", "CreateWaitableTimerExW",
    "SetWaitableTimerEx", "ConvertThreadToFiberEx", "ConvertFiberToThread", "CreateFiberEx",
    "SwitchToFiber", "DeleteFiber", "FindFirstVolumeW", "FindNextVolumeW", "FindVolumeClose",
    "GetVolumePathNamesForVolumeNameW", "PssCaptureSnapshot", "PssFreeSnapshot",
    "PssQuerySnapshot", "UuidCreateSequential", "WSASend", "WSASendTo", "WSARecv",
    "WSARecvFrom", "WSAConnect", "WSASocketA", "WSADuplicateSocketW", "WSAStringToAddressW",
    "if_nametoindex", "if_indextoname", "GetIfTable2Ex", "ConvertInterfaceLuidToNameW",
    "CertOpenSystemStoreW", "CertEnumCertificatesInStore", "CertEnumCRLsInStore",
    "CertFreeCRLContext", "CertAddStoreToCollection", "CertGetEnhancedKeyUsage",
    "ProgIDFromCLSID", "GetErrorInfo", "VariantToString", "GetUserObjectInformationW",
    /* generated "not available" exports (tools/mkstubs.py) */
    "CertCloseStore", "CertDuplicateCertificateContext", "CertFindCertificateInStore",
    "CertFreeCertificateContext", "CertNameToStrA", "CertOpenStore",
    "CryptImportPublicKeyInfo", "CryptMsgClose", "CryptMsgGetParam",
    "EnumerateLoadedModules64", "StackWalk64", "SymFunctionTableAccess64",
    "SymGetLineFromAddr64", "SymGetModuleBase64", "SymGetModuleInfo64", "SymInitialize",
    "SymLoadModule64", "SymSetOptions", "DhcpRequestParams", "DnsQuery_A",
    "HidD_FreePreparsedData", "HidD_GetPreparsedData", "HidP_GetCaps", "ImmAssociateContextEx",
    "ImmGetCompositionFontW", "ImmGetCompositionStringA", "ImmGetCompositionStringW",
    "ImmGetContext", "ImmGetDefaultIMEWnd", "ImmGetDescriptionW", "ImmGetIMEFileNameW",
    "ImmGetOpenStatus", "ImmGetProperty", "ImmNotifyIME", "ImmReleaseContext",
    "ImmSetCandidateWindow", "ImmSetCompositionFontW", "ImmSetCompositionWindow",
    "ImmSetOpenStatus", "GetAdaptersInfo", "GetIpAddrTable", "CoAllowSetForegroundWindow",
    "CoCreateFreeThreadedMarshaler", "CoGetCallerTID", "CoInitializeSecurity",
    "CoRegisterChannelHook", "CreateStreamOnHGlobal", "DoDragDrop", "OleDuplicateData",
    "OleFlushClipboard", "OleGetClipboard", "OleQueryLinkFromData", "OleSetClipboard",
    "RegisterDragDrop", "RevokeDragDrop", "StgCreateStorageEx", "AccessibleObjectFromWindow",
    "LresultFromObject", "ObjectFromLresult", "CreateStdDispatch", "DispGetIDsOfNames",
    "LoadRegTypeLib", "OleCreatePropertyFrame", "SafeArrayCreateVector", "SafeArrayPutElement",
    "VariantChangeType", "GetUserNameExW", "InitSecurityInterfaceW", "LsaConnectUntrusted",
    "LsaDeregisterLogonProcess", "LsaFreeReturnBuffer", "LsaLogonUser", "CM_Get_Device_IDW",
    "SetupDiDestroyDeviceInfoList", "SetupDiEnumDeviceInfo", "SetupDiEnumDeviceInterfaces",
    "SetupDiGetClassDevsW", "SetupDiGetDeviceInterfaceDetailW",
    "SetupDiGetDeviceRegistryPropertyW", "ScriptFreeCache", "ScriptGetCMap", "ScriptShape",
    "HttpAddRequestHeadersW", "HttpOpenRequestA", "HttpOpenRequestW", "HttpQueryInfoA",
    "HttpQueryInfoW", "HttpSendRequestA", "HttpSendRequestW", "InternetCloseHandle",
    "InternetConnectA", "InternetConnectW", "InternetCrackUrlA", "InternetCrackUrlW",
    "InternetGetConnectedStateExW", "InternetOpenA", "InternetOpenW",
    "InternetQueryDataAvailable", "InternetQueryOptionW", "InternetReadFile",
    "InternetSetOptionA", "InternetSetOptionW", "WTHelperProvDataFromStateData",
    "WinVerifyTrust", "WSCEnumProtocols",
    /* batch 10: NT 5 surface for 9x / NT 4 (host-checked) */
    "memcpy", "memmove", "memset", "memcmp", "RtlInitUnicodeString", "RtlInitAnsiString",
    "RtlFreeUnicodeString", "RtlCompareUnicodeString", "RtlEqualUnicodeString",
    "RtlCompareMemory", "RtlGetVersion", "VerSetConditionMask", "VerifyVersionInfoW",
    "VerifyVersionInfoA", "NtQueryInformationProcess", "NtQuerySystemInformation",
    "NtQueryObject", "NtQueryVirtualMemory", "NtReadVirtualMemory", "NtMapViewOfSection",
    "NtUnmapViewOfSection", "NtQuerySection", "NtOpenFile", "NtDeviceIoControlFile", "NtOpenDirectoryObject",
    "NtQueryDirectoryObject", "GlobalMemoryStatusEx", "GetComputerNameExA",
    "GetVolumePathNameW", "Module32FirstW", "Module32NextW", "ProcessIdToSessionId",
    "OpenThread", "ReplaceFileA", "ReplaceFileW", "CreateJobObjectW", "CreateJobObjectA",
    "AssignProcessToJobObject", "SetInformationJobObject", "QueryInformationJobObject",
    "TerminateJobObject", "RegisterWaitForSingleObject", "UnregisterWaitEx", "UnregisterWait",
    "CheckTokenMembership", "IsTokenRestricted", "CreateRestrictedToken",
    "ConvertSidToStringSidW", "ConvertSidToStringSidA", "ConvertStringSidToSidW",
    "ConvertStringSecurityDescriptorToSecurityDescriptorW", "QueryServiceStatusEx",
    "ChangeServiceConfig2W", "ChangeServiceConfig2A", "RegDisablePredefinedCache", "RegisterTraceGuidsW",
    "UnregisterTraceGuids", "TraceEvent", "GetTraceLoggerHandle", "CertGetCertificateChain",
    "CertFreeCertificateChain", "CertFindChainInStore", "CertGetNameStringW",
    "CertGetNameStringA", "CryptAcquireCertificatePrivateKey", "CryptQueryObject",
    "NetApiBufferFree", "NetUserGetInfo", "SHGetFolderPathW", "AssocQueryStringW",
    "AllowSetForegroundWindow", "LockSetForegroundWindow", "ScriptItemize", "ScriptBreak",
    "GetModuleBaseNameW",
    /* batch 9b */
    "GetDateFormatEx", "GetTimeFormatEx", "GetNumberFormatEx", "GetCurrencyFormatEx",
    "ResolveLocaleName", "GetUserPreferredUILanguages", "GetDynamicTimeZoneInformation",
    "GetLogicalProcessorInformation", "GetProcessIdOfThread", "GetQueuedCompletionStatusEx",
    "K32GetPerformanceInfo", "K32QueryWorkingSet", "K32QueryWorkingSetEx",
    "PowerCreateRequest", "PowerSetRequest", "PowerClearRequest", "QueryProcessCycleTime",
    "QueryThreadCycleTime", "RegisterApplicationRestart", "UnregisterApplicationRestart",
    "GetApplicationRestartSettings", "RegisterApplicationRecoveryCallback",
    "WTSGetActiveConsoleSessionId", "NtCancelIoFileEx", "WSCGetProviderInfo", "inet_pton",
    "inet_ntop",
    /* batch 9: Windows 7 surface of Firefox 115 ESR (host-checked) */
    "CancelIoEx", "CancelSynchronousIo", "CompareStringOrdinal",
    "CreateMemoryResourceNotification", "QueryMemoryResourceNotification",
    "InitializeProcThreadAttributeList", "UpdateProcThreadAttribute",
    "DeleteProcThreadAttributeList", "EnumSystemLocalesEx", "GetProductInfo",
    "GetThreadGroupAffinity", "GetThreadId", "IsProcessInJob", "QueryFullProcessImageNameW",
    "QueryUnbiasedInterruptTime", "SetThreadStackGuarantee",
    "WerRegisterRuntimeExceptionModule", "WerUnregisterRuntimeExceptionModule",
    "GetSystemTimePreciseAsFileTime", "SetThreadDescription", "GetThreadDescription",
    "RtlGetLastWin32Error", "RtlSetLastWin32Error", "RtlQueryPerformanceCounter",
    "RtlQueryPerformanceFrequency", "RtlDuplicateUnicodeString", "NtCreateKeyedEvent",
    "NtWaitForKeyedEvent", "NtReleaseKeyedEvent", "CredReadA", "CredReadW", "CredWriteA",
    "CredWriteW", "CredDeleteA", "CredDeleteW", "CredEnumerateW", "CredFree", "EventRegister",
    "EventUnregister", "EventWrite", "EventWriteTransfer", "EventEnabled",
    "EventProviderEnabled", "EventSetInformation", "RegGetValueW", "RegSetKeyValueW",
    "RegDeleteKeyValueW", "RegDeleteTreeW", "RegDeleteTreeA", "RegCreateKeyTransactedW",
    "RegOpenKeyTransactedW", "RegDeleteKeyTransactedW", "CreateTransaction",
    "CommitTransaction", "RollbackTransaction", "CryptBinaryToStringW", "CryptBinaryToStringA",
    "BCryptOpenAlgorithmProvider", "BCryptCloseAlgorithmProvider", "BCryptGenRandom",
    "BCryptCreateHash", "BCryptHashData", "BCryptFinishHash", "BCryptDestroyHash",
    "BCryptHash", "BCryptGetProperty", "SHGetKnownFolderPath", "SHGetKnownFolderIDList",
    "GetCurrentProcessExplicitAppUserModelID", "SetCurrentProcessExplicitAppUserModelID",
    "SHCreateItemFromParsingName", "SHGetPropertyStoreForWindow", "SHGetStockIconInfo",
    "SHOpenWithDialog", "SHQueryUserNotificationState", "SetProcessDPIAware",
    "IsProcessDPIAware", "GetLayeredWindowAttributes", "RegisterTouchWindow",
    "UnregisterTouchWindow", "GetTouchInputInfo", "CloseTouchInputHandle", "GetGestureInfo",
    "CloseGestureInfoHandle", "SetGestureConfig", "GetDisplayConfigBufferSizes",
    "QueryDisplayConfig", "DisplayConfigGetDeviceInfo", "RegisterPowerSettingNotification",
    "UnregisterPowerSettingNotification", "ChangeWindowMessageFilterEx", "CoGetApartmentType",
    "SetOaNoCache", "AvSetMmThreadCharacteristicsA", "AvSetMmThreadCharacteristicsW",
    "AvRevertMmThreadCharacteristics", "AvSetMmThreadPriority", "NotifyIpInterfaceChange",
    "NotifyUnicastIpAddressChange", "NotifyRouteChange2", "CancelMibChangeNotify2",
    "FreeMibTable", "D3D11CreateDevice", "CreateDirect3D11DeviceFromDXGIDevice", "CreateDirect3D11SurfaceFromDXGISurface", "D2D1GetGradientMeshInteriorPointsFromCoonsPatch", "CreateDXGIFactory", "CreateDXGIFactory1",
    "CredUIPromptForWindowsCredentialsW", "PSCreateMemoryPropertyStore", "PropVariantToString",
    "RoActivateInstance", "RoGetActivationFactory", "RoInitialize", "RoUninitialize",
    "WindowsCreateString", "WindowsCreateStringReference", "WindowsDeleteString",
    "WindowsGetStringRawBuffer", "WindowsCompareStringOrdinal", "DwmDefWindowProc", "DwmFlush",
    "DwmGetCompositionTimingInfo", "DwmGetWindowAttribute", "DwmInvalidateIconicBitmaps",
    "DwmSetIconicLivePreviewBitmap", "DwmSetIconicThumbnail", "DwmGetColorizationColor",
    "DwmEnableMMCSS", "BeginPanningFeedback", "EndPanningFeedback", "UpdatePanningFeedback",
    "MiniDumpWriteDump", "RtlAcquireSRWLockExclusive", "RtlAcquireSRWLockShared",
    "RtlReleaseSRWLockExclusive", "RtlReleaseSRWLockShared", "RtlInitializeSRWLock",
    "RtlTryAcquireSRWLockExclusive", "RtlTryAcquireSRWLockShared", "RtlRunOnceInitialize",
    "RtlRunOnceExecuteOnce", "RtlRunOnceBeginInitialize", "RtlRunOnceComplete",
    /* batch 8: absent on 9x / NT 3.x (host-checked) */
    "DnsFree",
    "IsProcessorFeaturePresent",
    "SetProcessAffinityMask",
    "LsaOpenPolicy",
    "LsaClose",
    "LsaAddAccountRights",
    "LsaRemoveAccountRights",
    "LsaNtStatusToWinError",
    "LsaFreeMemory",
    /* batch 7: 95 RTM / NT 3.x tier (host-checked) */
    "InitCommonControlsEx",
    "SafeArrayGetVartype",
    "BSTR_UserSize",
    "BSTR_UserMarshal",
    "BSTR_UserUnmarshal",
    "BSTR_UserFree",
    /* batch 6: Vista/Win7 kernel32 surface (host-checked) */
    "CreateThreadpoolWork",
    "SubmitThreadpoolWork",
    "TrySubmitThreadpoolCallback",
    "WaitForThreadpoolWorkCallbacks",
    "CloseThreadpoolWork",
    "CreateThreadpoolTimer",
    "SetThreadpoolTimer",
    "IsThreadpoolTimerSet",
    "WaitForThreadpoolTimerCallbacks",
    "CloseThreadpoolTimer",
    "CreateThreadpoolWait",
    "SetThreadpoolWait",
    "WaitForThreadpoolWaitCallbacks",
    "CloseThreadpoolWait",
    "FreeLibraryWhenCallbackReturns",
    "SetEventWhenCallbackReturns",
    "ReleaseSemaphoreWhenCallbackReturns",
    "ReleaseMutexWhenCallbackReturns",
    "LeaveCriticalSectionWhenCallbackReturns",
    "CallbackMayRunLong",
    "DisassociateCurrentThreadFromCallback",
    "CreateEventExW",
    "CreateEventExA",
    "CreateSemaphoreExW",
    "CreateMutexExW",
    "InitializeCriticalSectionEx",
    "FlushProcessWriteBuffers",
    "GetFileInformationByHandleEx",
    "SetFileInformationByHandle",
    "CreateSymbolicLinkW",
    "CreateSymbolicLinkA",
    "K32EnumProcessModules",
    "K32EnumProcesses",
    "K32GetModuleFileNameExA",
    "K32GetModuleFileNameExW",
    "K32GetModuleBaseNameA",
    "K32GetModuleBaseNameW",
    "K32GetModuleInformation",
    "K32GetProcessMemoryInfo",
    "K32GetMappedFileNameA",
    "K32GetMappedFileNameW",
    "K32EmptyWorkingSet",
    "K32GetProcessImageFileNameA",
    "K32GetProcessImageFileNameW",
    "SaferiIsExecutableFileType",
    /* batch 4: XP surface missing on Windows 2000 and older (host-checked) */
    "InitializeSListHead",
    "InterlockedPushEntrySList",
    "InterlockedPopEntrySList",
    "InterlockedFlushSList",
    "QueryDepthSList",
    "CreateActCtxW",
    "CreateActCtxA",
    "ActivateActCtx",
    "DeactivateActCtx",
    "ReleaseActCtx",
    "AddRefActCtx",
    "GetCurrentActCtx",
    "AddVectoredExceptionHandler",
    "RemoveVectoredExceptionHandler",
    "RtlCaptureContext",
    "RtlCaptureStackBackTrace",
    "TzSpecificLocalTimeToSystemTime",
    "GetProcessHandleCount",
    "IsWow64Process",
    "HeapQueryInformation",
    "SetDllDirectoryW",
    "SetDllDirectoryA",
    "GetDllDirectoryW",
    "AttachConsole",
    "GetUserGeoID",
    "GetGeoInfoW",
    "GetGeoInfoA",
    "CreateWellKnownSid",
    "SystemFunction036",
    "PrintWindow",
    "GetWindowRgnBox",
    "RegisterRawInputDevices",
    "GetRawInputData",
    "GetRawInputDeviceList",
    "GetRawInputDeviceInfoW",
    "GetRawInputDeviceInfoA",
    "GetRegisteredRawInputDevices",
    "SHParseDisplayName",
    "SHOpenFolderAndSelectItems",
    "CoGetContextToken",
    "CoGetInterceptor",
    "CoGetInterceptorFromTypeInfo",
    "getaddrinfo",
    "freeaddrinfo",
    "getnameinfo",
    "GetAdaptersAddresses",
    "WTSRegisterSessionNotification",
    "WTSUnRegisterSessionNotification",
    "SymFromAddr",
    /* kernel32 */
    "InitializeCriticalSectionAndSpinCount",
    "TryEnterCriticalSection",
    "SwitchToThread",
    "InitializeSRWLock",
    "AcquireSRWLockExclusive",
    "ReleaseSRWLockExclusive",
    "AcquireSRWLockShared",
    "ReleaseSRWLockShared",
    "TryAcquireSRWLockExclusive",
    "TryAcquireSRWLockShared",
    "InitOnceInitialize",
    "InitOnceExecuteOnce",
    "EncodePointer",
    "DecodePointer",
    "FlsAlloc",
    "FlsFree",
    "FlsGetValue",
    "FlsSetValue",
    "GetNativeSystemInfo",
    "GetTickCount64",
    "GetCurrentProcessorNumber",
    "IsDebuggerPresent",
    "HeapSetInformation",
    "SetProcessDEPPolicy",
    "GetProcessId",
    "GetModuleHandleExA",
    "GetLongPathNameA",
    "GetFileSizeEx",
    "SetFilePointerEx",
    /* user32 */
    "MonitorFromWindow",
    "MonitorFromPoint",
    "MonitorFromRect",
    "GetMonitorInfoA",
    "EnumDisplayMonitors",
    /* advapi32 */
    "RegGetValueA",
    /* batch 2: condition variables */
    "InitializeConditionVariable",
    "SleepConditionVariableCS",
    "SleepConditionVariableSRW",
    "WakeConditionVariable",
    "WakeAllConditionVariable",
    /* batch 2: locale-name family */
    "LocaleNameToLCID",
    "LCIDToLocaleName",
    "GetUserDefaultLocaleName",
    "GetLocaleInfoEx",
    "CompareStringEx",
    "LCMapStringEx",
    /* batch 2: process/module helpers */
    "QueryFullProcessImageNameA",
    "SetThreadErrorMode",
    "GetModuleHandleExW",
    "GetModuleFileNameExA",
    "GetModuleBaseNameA",
    /* batch 3: INIT_ONCE manual protocol + final path */
    "InitOnceBeginInitialize",
    "InitOnceComplete",
    "GetFinalPathNameByHandleA",
    "GetFinalPathNameByHandleW",
    /* batch 3: UxTheme additions missing on XP (uxtheme.dll exists, so these
     * redirect per-function via the keeper placeholder) */
    "DrawThemeTextEx",
    "GetThemeTransitionDuration",
    "BeginBufferedAnimation",
    "EndBufferedAnimation",
    "BufferedPaintRenderAnimation",
    "BufferedPaintStopAllAnimations",
    "BufferedPaintInit",
    "BufferedPaintUnInit",
    /* batch 14 (shimapi14.c): delay-load targets */
    "CommandLineToArgvW", "SHGetSpecialFolderPathA", "ILFree", "ILCreateFromPathW",
    "AnimateWindow", "EnumDisplaySettingsW", "EnumDisplaySettingsExW", "GetAncestor",
    "EnumDisplaySettingsA", "EnumDisplaySettingsExA", "ChangeDisplaySettingsA", "ChangeDisplaySettingsW",
    "ChangeDisplaySettingsExA", "ChangeDisplaySettingsExW",
    "GetGUIThreadInfo", "GetLastInputInfo", "InSendMessageEx", "CreateWindowStationW",
    "CloseWindowStation", "CreateDesktopW", "CreateDesktopA", "CreateWindowStationA", "OpenInputDesktop", "RegisterDeviceNotificationW",
    "UnregisterDeviceNotification", "SetWinEventHook", "UnhookWinEvent", "AddFontResourceExW",
    "RemoveFontMemResourceEx", "GetFontUnicodeRanges", "GetTextExtentPointI", "SetLayout",
    "GetICMProfileW", "ChoosePixelFormat", "SetPixelFormat", "SwapBuffers", "PrintDlgExW",
    "GetDefaultPrinterW", "IsOS", "MsiCloseHandle", "MsiOpenDatabaseW", "MsiDatabaseOpenViewW",
    "MsiViewExecute", "MsiViewFetch", "MsiRecordGetStringW", "MsiGetProductInfoW",
    "EnumDisplayDevicesW", "EnumDisplayDevicesA", "GetCursorInfo",
    /* batch 15 (shimapi15.c): Qt 5 / MultiMC */
    "GetConsoleWindow", "GetVolumeNameForVolumeMountPointW", "CheckRemoteDebuggerPresent",
    "IsValidLanguageGroup", "GetCurrencyFormatW", "CharNextExA", "RealGetWindowClassW",
    "RemoveFontResourceExW", "DescribePixelFormat", "GetPixelFormat", "WSAAccept", "WSAHtonl",
    "WSANtohl", "WSAHtons", "WSANtohs", "CoGetMalloc", "OleIsCurrentClipboard",
    "SystemTimeToVariantTime", "WNetGetUniversalNameW", "DnsQuery_W", "DnsRecordListFree",
    "GetNetworkParams", "CertCreateCertificateContext", "CoTaskMemRealloc",
    /* batch 17: DIB section synchronisation - bound only on hosts without
       CreateDIBSection (rexh_dibsync() in rexhost.h) */
    "SelectObject", "DeleteObject", "DeleteDC", "GdiFlush", "GetObjectA", "GetObjectW",
    "GetDIBits", "SetDIBits", "BitBlt", "StretchBlt", "MaskBlt", "PlgBlt", "PatBlt",
    "SetDIBitsToDevice", "StretchDIBits", "TextOutA", "TextOutW", "ExtTextOutA", "ExtTextOutW",
    "LineTo", "Polyline", "PolylineTo", "Polygon", "PolyPolygon", "PolyPolyline", "PolyBezier",
    "PolyBezierTo", "Rectangle", "Ellipse", "RoundRect", "Arc", "Pie", "Chord", "FillRgn",
    "FrameRgn", "PaintRgn", "InvertRgn", "SetPixel", "GetPixel", "ExtFloodFill", "FloodFill",
    "FillPath", "StrokePath", "StrokeAndFillPath", "FillRect", "FrameRect", "InvertRect",
    "DrawFocusRect", "DrawIcon", "DrawTextA", "DrawTextW", "TabbedTextOutA", "TabbedTextOutW",
    "GrayStringA", "GrayStringW", "ScrollDC",
    /* batch 18: text by glyph index */
    "GetGlyphIndicesA", "GetGlyphOutlineW", "GetGlyphOutlineA", "GetFontData",
    /* batch 19: found by the import sweep */
    "InterlockedCompareExchange", "EnumSystemLocalesA", "GetStringTypeExW", "GetBinaryTypeA",
    "GetBinaryTypeW", "IsTextUnicode", "RegisterClassExA", "GetClassInfoExA",
    "CreateIconFromResourceEx", "SetWindowSubclass", "GetWindowSubclass", "RemoveWindowSubclass",
    "DefSubclassProc", "EnumFontFamiliesExA", "GetTextCharset", "CoFileTimeNow",
    "CoGetCurrentProcess", "CLSIDFromProgID", "GetHGlobalFromStream", "WSACreateEvent",
    "WSACloseEvent", "WSASetEvent", "WSAResetEvent", "WSAEventSelect", "WSASendDisconnect",
    "WSADuplicateSocketA", "WSAStringToAddressA", "WSAAddressToStringA", "WSAAddressToStringW",
    "SHCreateDirectoryExA", "SHCreateDirectoryExW", "SHCreateDirectory", "SHGetSettings",
    "ImageNtHeader", "GetModuleInformation", "StrCmpLogicalW", "IsNetworkAlive",
    "IsDestinationReachableA", "IsDestinationReachableW", "GetSystemMetrics", "GetSysColor", "DirectSoundCreate",
    "DirectSoundCreate8", "DirectSoundCaptureCreate", "DirectSoundCaptureCreate8",
    "DirectSoundEnumerateA", "DirectSoundEnumerateW", "DirectSoundCaptureEnumerateA",
    "DirectSoundCaptureEnumerateW", "DirectDrawCreate", "DirectDrawCreateEx",
    "DirectDrawCreateClipper", "DirectDrawEnumerateA", "DirectDrawEnumerateW",
    "DirectDrawEnumerateExA", "DirectDrawEnumerateExW", "DirectInputCreateA", "DirectInputCreateW",
    "DirectInputCreateEx", "DirectInput8Create", "Direct3DCreate9", "Direct3DCreate9Ex", "timeBeginPeriod", "timeEndPeriod", "LoadCursorA", "LoadCursorW", "Direct3DShaderValidatorCreate9", "Direct3DCreate8",
    "lstrlenA", "lstrlenW", "lstrcpyA", "lstrcpyW", "lstrcatA", "lstrcatW", "lstrlen", "lstrcpy", "lstrcat",
    "RegSetValueExA", "RegSetValueExW", "joyGetPosEx", "joyGetDevCapsA", "joyGetDevCapsW",
    "DirectPlayCreate", "DirectPlayEnumerateA", "DirectPlayEnumerateW", "DirectPlayLobbyCreateA", "DirectPlayLobbyCreateW",
    "D3DPERF_BeginEvent", "D3DPERF_EndEvent", "D3DPERF_GetStatus", "D3DPERF_SetMarker",
    /* batch 21: OLE Automation types, shell file operations, OLE dialogs */
    "SafeArrayAllocDescriptor", "SafeArrayAllocDescriptorEx", "SafeArrayAllocData", "SafeArrayCreate",
    "SafeArrayDestroyData", "SafeArrayDestroyDescriptor", "SafeArrayDestroy", "SafeArrayGetDim",
    "SafeArrayGetElemsize", "SafeArrayGetLBound", "SafeArrayGetUBound", "SafeArrayLock",
    "SafeArrayUnlock", "SafeArrayAccessData", "SafeArrayUnaccessData", "SafeArrayPtrOfIndex",
    "SafeArrayGetElement", "SafeArrayRedim", "SafeArrayCopy", "SysReAllocStringLen",
    "SysReAllocString", "VariantCopyInd", "VariantTimeToSystemTime", "VariantChangeTypeEx",
    "SHFileOperationA", "ExtractIconExA", "SHFormatDrive", "OleUIInsertObjectA", "OleUIInsertObjectW",
    "OleUIPasteSpecialA", "OleUIPasteSpecialW", "OleUIEditLinksA", "OleUIEditLinksW",
    "OleUIChangeIconA", "OleUIChangeIconW", "OleUIConvertA", "OleUIConvertW", "OleUIBusyA",
    "OleUIBusyW", "OleUIObjectPropertiesA", "OleUIObjectPropertiesW", "OleUIChangeSourceA",
    "OleUIChangeSourceW", "OleUICanConvertOrActivateAs", "OleUIAddVerbMenuA", "OleUIAddVerbMenuW",
    "OleUIUpdateLinksA", "OleUIUpdateLinksW",
    /* batch 22: DrawText's Windows 95 format bits, WM_NOTIFYFORMAT (rexh_text() in rexhost.h) */
    "DrawTextExA", "SendMessageA", "SendMessageW",
    /* batch 23: SystemParametersInfo queries newer than the host (rexh_spi() in rexhost.h) */
    "SystemParametersInfoA", "SystemParametersInfoW",
    /* batch 24: security descriptors, ACLs and SIDs as data (9x: ADVAPI32's are stubs) */
    "IsValidSid", "GetSidLengthRequired", "GetLengthSid", "InitializeSid", "GetSidIdentifierAuthority",
    "GetSidSubAuthority", "GetSidSubAuthorityCount", "EqualSid", "EqualPrefixSid", "CopySid",
    "AllocateAndInitializeSid", "FreeSid", "InitializeAcl", "IsValidAcl", "GetAclInformation",
    "FindFirstFreeAce", "GetAce", "DeleteAce", "AddAce", "AddAccessAllowedAce",
    "AddAccessDeniedAce", "AddAuditAccessAce", "InitializeSecurityDescriptor",
    "IsValidSecurityDescriptor", "GetSecurityDescriptorLength", "GetSecurityDescriptorControl", "SetSecurityDescriptorControl", "AddAuditAccessAceEx",
    "SetSecurityDescriptorDacl", "SetSecurityDescriptorSacl", "GetSecurityDescriptorDacl",
    "GetSecurityDescriptorSacl", "SetSecurityDescriptorOwner", "SetSecurityDescriptorGroup",
    "GetSecurityDescriptorOwner", "GetSecurityDescriptorGroup", "MakeSelfRelativeSD",
    /* batch 24b: file range locks, GetCharWidth32A (9x stubs) */
    "LockFileEx", "UnlockFileEx", "GetCharWidth32A",
    /* batch 25: DIALOGEX / MENUEX templates on hosts that cannot read them (rexh_res() in rexhost.h) */
    "DialogBoxParamA", "DialogBoxParamW", "CreateDialogParamA", "CreateDialogParamW",
    "DialogBoxIndirectParamA", "DialogBoxIndirectParamW", "CreateDialogIndirectParamA",
    "CreateDialogIndirectParamW", "LoadMenuA", "LoadMenuW", "LoadMenuIndirectA", "LoadMenuIndirectW",    /* batch 12b: CreateDC / CreateIC for "\\\\.\\DISPLAY1" on hosts without multiple monitors (rexh_dispdc()) */
    "CreateDCA", "CreateDCW", "CreateICA", "CreateICW",
    /* batch 11b: psapi under its own names, more shlwapi path helpers (Mypal 78) */
    "PathGetDriveNumberW", "PathGetDriveNumberA", "PathIsRelativeW", "PathIsRelativeA",
    "PathSearchAndQualifyW", "SHStrDupW", "SHStrDupA", "EnumProcessModules", "EnumProcesses",
    "GetModuleFileNameExW", "GetMappedFileNameA", "GetMappedFileNameW", "EmptyWorkingSet",
    "GetProcessImageFileNameA", "GetProcessImageFileNameW", "GetPerformanceInfo", "QueryWorkingSet",
    "QueryWorkingSetEx",
    /* batch 26: device-syntax paths ("\\\\?\\C:\\...") on NT 3.x (rexh_devpath() in rexhost.h) */
    "CreateFileW", "CreateFileA", "CreateDirectoryW", "CreateDirectoryA", "CreateDirectoryExW",
    "RemoveDirectoryW", "RemoveDirectoryA", "DeleteFileW", "DeleteFileA", "GetFileAttributesW",
    "GetFileAttributesA", "SetFileAttributesW", "SetFileAttributesA", "FindFirstFileW", "FindFirstFileA",
    "MoveFileW", "MoveFileA", "MoveFileExW", "MoveFileExA", "CopyFileW", "CopyFileA", "GetFullPathNameW",
    "GetDiskFreeSpaceW", "GetVolumeInformationW", "GetDriveTypeW", "SetCurrentDirectoryW",
    "GetTempFileNameW", "ReadFile", "WriteFile", "ConnectNamedPipe", "CloseHandle",
    /* batch 27: world transforms on Windows 9x, where GDI32 only has stubs for them */
    "SetWorldTransform", "GetWorldTransform", "ModifyWorldTransform",
    /* batch 24b: process / thread times and shutdown order where 9x has stubs */
    "GetProcessTimes", "GetThreadTimes", "SetProcessShutdownParameters", "GetProcessShutdownParameters",
    /* batch 29: Toolhelp on Windows NT 3.1 ... 4.0 (CreateToolhelp32Snapshot, Process32*: above) */
    "Thread32First", "Thread32Next", "Module32First", "Module32Next", "Heap32ListFirst", "Heap32ListNext",
    "Heap32First", "Heap32Next", "Toolhelp32ReadProcessMemory", "K32EnumProcessModulesEx", "EnumProcessModulesEx",
    /* batch 26b: the storage device descriptor before Windows 2000 */
    "DeviceIoControl",
    /* batch 24c: the access-control helpers of NT 4.0 on NT 3.x and 9x (the W / handle forms: above) */
    "SetEntriesInAclA", "GetExplicitEntriesFromAclA", "GetExplicitEntriesFromAclW", "GetNamedSecurityInfoA", "SetNamedSecurityInfoA",
    /* process ids as on Windows NT, for Windows 9x (src/common/rexpid.h) */
    "GetCurrentProcessId", "OpenProcess", "GetWindowThreadProcessId", "TerminateProcess", "GetExitCodeProcess",
    "CryptDuplicateHash",
    /* batch 10: USERENV profile folders */
    "GetUserProfileDirectoryA", "GetUserProfileDirectoryW", "GetProfilesDirectoryA", "GetProfilesDirectoryW",
    /* batch 48: trustee helpers, RegSaveKeyEx */
    "BuildTrusteeWithNameA", "BuildTrusteeWithNameW", "BuildTrusteeWithSidA", "BuildExplicitAccessWithNameA", "BuildExplicitAccessWithNameW", "GetTrusteeNameA", "GetTrusteeNameW", "GetTrusteeFormA", "GetTrusteeFormW", "GetTrusteeTypeA", "GetTrusteeTypeW", "RegSaveKeyExA", "RegSaveKeyExW", "OpenProcessToken", "OpenThreadToken", "LookupPrivilegeValueA", "LookupPrivilegeValueW",
    /* batch 49: in-process COM activation, SHLWAPI/SHELL32/CRYPT32 gaps */
    "CoLoadLibrary", "CoFreeLibrary", "CoFreeUnusedLibraries", "CoFreeUnusedLibrariesEx", "CoFreeAllLibraries", "CoRegisterClassObject", "CoRevokeClassObject", "CoSuspendClassObjects", "CoResumeClassObjects", "CoAddRefServerProcess", "CoReleaseServerProcess", "CoGetTreatAsClass", "CoGetClassObject", "CoCreateInstanceEx", "CoDosDateTimeToFileTime", "CoFileTimeToDosDateTime", "StrToInt64ExW", "StrToInt64ExA", "PathIsUNCW", "PathIsUNCA", "SHGetFileInfoA", "_TrackMouseEvent", "GetTraceEnableFlags", "GetTraceEnableLevel", "CertNameToStrW", "CertNameToStrA",
    /* batch 50: shell item identifier lists, file information, folder browser */
    "ILGetSize", "ILGetNext", "ILFindLastID", "ILRemoveLastID", "ILClone", "ILCloneFirst", "ILCombine", "ILAppendID", "ILIsEqual", "ILIsParent", "ILFindChild", "ILCreateFromPathA", "SHILCreateFromPath", "SHSimpleIDListFromPath", "SHGetPathFromIDListA", "SHGetPathFromIDListEx", "SHCloneSpecialIDList", "SHAlloc", "SHFree", "SHGetFolderPathA", "SHGetFolderPathAndSubDirW", "SHGetFolderPathAndSubDirA", "SHBrowseForFolderA", "ShellExecuteExA",
    /* batch 52: file associations */
    "AssocQueryStringA", "AssocQueryKeyW", "AssocQueryKeyA",
    /* batch 53: WinHTTP transport over WinINet */
    "WinHttpSetStatusCallback", "WinHttpSetCredentials", "WinHttpQueryAuthSchemes", "WinHttpCreateUrl", "WinHttpTimeFromSystemTime", "WinHttpTimeToSystemTime", "WinHttpDetectAutoProxyConfigUrl",
    /* batch 54: Audio Compression Manager with the PCM converter, AVIFile basics */
    "WMCreateEditor", "WMCreateIndexer", "WMCreateProfileManager", "WMCreateWriterFileSink", "WMCreateWriterNetworkSink", "WMCreateWriterPushSink", "WMCreateReader", "WMCreateSyncReader", "WMCreateWriter", "WMIsContentProtected", "acmStreamOpen", "acmStreamClose", "acmStreamSize", "acmStreamPrepareHeader", "acmStreamUnprepareHeader", "acmStreamConvert", "acmStreamReset", "acmStreamMessage", "acmFormatSuggest", "acmFormatTagDetailsA", "acmFormatTagDetailsW", "acmFormatTagEnumA", "acmFormatTagEnumW", "acmFormatDetailsA", "acmFormatDetailsW", "acmFormatEnumA", "acmFormatEnumW", "acmFormatChooseA", "acmFormatChooseW", "acmDriverEnum", "acmDriverDetailsA", "acmDriverDetailsW", "acmDriverOpen", "acmDriverClose", "acmDriverID", "acmDriverPriority", "acmDriverMessage", "acmDriverAddA", "acmDriverAddW", "acmDriverRemove", "acmMetrics", "acmGetVersion", "acmFilterTagDetailsA", "acmFilterTagDetailsW", "acmFilterDetailsA", "acmFilterDetailsW", "acmFilterTagEnumA", "acmFilterTagEnumW", "acmFilterEnumA", "acmFilterEnumW", "acmFilterChooseA", "acmFilterChooseW", "AVIFileInit", "AVIFileExit", "AVIStreamLength", "AVIStreamRelease", "AVIFileRelease",
    /* batch 55: WLDAP32 without an LDAP client, CertFreeCertificateChainEngine */
    "ldap_err2string", "ldap_err2stringA", "ldap_err2stringW", "ldap_init", "ldap_initA", "ldap_initW", "ldap_open", "ldap_openA", "ldap_openW", "ldap_sslinit", "ldap_sslinitA", "ldap_sslinitW", "ldap_bind_s", "ldap_bind_sA", "ldap_bind_sW", "ldap_simple_bind_s", "ldap_simple_bind_sA", "ldap_simple_bind_sW", "ldap_unbind_s", "ldap_unbind", "ldap_search_s", "ldap_search_sA", "ldap_search_sW", "ldap_set_option", "ldap_set_optionW", "ldap_get_option", "ldap_first_entry", "ldap_next_entry", "ldap_get_dn", "ldap_get_dnA", "ldap_get_dnW", "ldap_first_attribute", "ldap_first_attributeA", "ldap_first_attributeW", "ldap_next_attribute", "ldap_next_attributeA", "ldap_next_attributeW", "ldap_get_values_len", "ldap_get_values_lenA", "ldap_get_values_lenW", "ldap_msgfree", "ldap_value_free_len", "ldap_memfree", "ldap_memfreeA", "ldap_memfreeW", "ber_free", "LdapGetLastError", "LdapMapErrorToWin32", "CertFreeCertificateChainEngine",
    /* batch 56: package / app-container queries, GetSystemTimes, AcquireCredentialsHandleA */
    "GetPackageFamilyName", "GetPackageFullName", "GetCurrentPackageFullName", "GetCurrentPackageFamilyName", "GetCurrentPackageId", "GetCurrentApplicationUserModelId", "CreateAppContainerProfile", "DeriveAppContainerSidFromAppContainerName", "DeleteAppContainerProfile", "GetAppContainerFolderPath", "GetSystemTimes", "AcquireCredentialsHandleA",
    /* batch 70: IMM32 input-context locks, SHCreateStreamOnFile */
    "ImmLockIMC", "ImmUnlockIMC", "ImmGetIMCLockCount", "ImmCreateIMCC", "ImmDestroyIMCC", "ImmLockIMCC", "ImmUnlockIMCC", "ImmGetIMCCLockCount", "ImmGetIMCCSize", "ImmReSizeIMCC", "SHCreateStreamOnFileEx", "SHCreateStreamOnFileW", "SHCreateStreamOnFileA",
    /* batch 71: RPCRT4 proxy/stub DLL helpers (NT 3.1, NT 3.5) */
    "NdrDllRegisterProxy", "NdrDllUnregisterProxy", "NdrDllGetClassObject", "NdrDllCanUnloadNow", "NdrOleAllocate", "NdrOleFree", "CStdStubBuffer_QueryInterface", "CStdStubBuffer_AddRef", "CStdStubBuffer_Connect", "CStdStubBuffer_Disconnect", "CStdStubBuffer_Invoke", "CStdStubBuffer_IsIIDSupported", "CStdStubBuffer_CountRefs", "CStdStubBuffer_DebugServerQueryInterface", "CStdStubBuffer_DebugServerRelease", "NdrCStdStubBuffer_Release", "IUnknown_AddRef_Proxy", "IUnknown_Release_Proxy",
    /* batch 72: profile (.INI) files in UTF-16 (NT 3.x, Windows 9x) */
    "GetPrivateProfileStringW", "GetPrivateProfileStringA", "GetPrivateProfileIntW", "GetPrivateProfileIntA", "GetPrivateProfileSectionW", "GetPrivateProfileSectionA", "WritePrivateProfileStringW", "WritePrivateProfileStringA", "WritePrivateProfileSectionW", "WritePrivateProfileSectionA",
    /* batch 73: comparing without regard to case: blanks and control characters (NT 3.1) */
    "CompareStringW", "lstrcmpiW", "lstrcmpiA",
    /* batch 75: InterlockedIncrement / InterlockedDecrement that return the new value (NT 3.x, 95) */
    "InterlockedIncrement", "InterlockedDecrement",
    /* batch 76: keyboard in dialogs that hold dialogs (NT 3.x) */
    "IsDialogMessageA", "IsDialogMessageW", "EndDialog",
    /* batch 77: pictures (IPicture) as DIB sections before Windows XP */
    "OleLoadPicturePath", "OleLoadPicture",
    /* batch 78: Process Explorer / SumatraPDF gaps: ntdll process+thread, ETW open, credui, aclui, urlmon session, 9x W forms */
    "NtSuspendProcess", "NtResumeProcess", "NtOpenThread", "NtSuspendThread", "NtResumeThread", "NtOpenKey", "NtCreateKey", "NtQueryEvent", "NtQueryMutant", "NtQuerySemaphore", "NtQueryInformationThread", "NtSetInformationProcess", "NtOpenSymbolicLinkObject", "NtQuerySymbolicLinkObject", "NtLoadDriver", "NtUnloadDriver", "RtlCreateQueryDebugBuffer", "RtlDestroyQueryDebugBuffer", "RtlQueryProcessDebugInformation", "OpenTraceW", "OpenTraceA", "GetServiceDisplayNameW", "RegUnLoadKeyW", "IsCharUpperW", "ExtractAssociatedIconW", "CoInternetGetSession", "CredUIPromptForCredentialsW", "CredUIPromptForCredentialsA", "EditSecurity", "CreateSecurityPage",
    /* batch 79: SHLWAPI string, path, registry, URL and colour helpers */
    "ColorAdjustLuma", "ColorHLSToRGB", "ColorRGBToHLS", "PathAppendA", "PathCanonicalizeA", "PathCompactPathExA", "PathCompactPathExW", "PathCreateFromUrlW", "PathFindFileNameA", "PathGetArgsA", "PathGetArgsW", "PathIsFileSpecA", "PathIsFileSpecW", "PathIsNetworkPathA", "PathIsNetworkPathW", "PathIsPrefixW", "PathIsSameRootW", "PathIsUNCServerA", "PathIsUNCServerShareA", "PathIsUNCServerW", "PathIsURLA", "PathIsURLW", "PathMakePrettyW", "PathQuoteSpacesA", "PathRelativePathToW", "PathRemoveArgsA", "PathRemoveArgsW", "PathRemoveBlanksA", "PathRemoveBlanksW", "PathStripPathA", "PathStripToRootA", "PathUnquoteSpacesA", "SHAutoComplete", "SHCopyKeyW", "SHDeleteEmptyKeyA", "SHDeleteEmptyKeyW", "SHDeleteKeyW", "SHDeleteValueA", "SHDeleteValueW", "SHEnumKeyExA", "SHEnumKeyExW", "SHEnumValueA", "SHEnumValueW", "SHGetValueA", "SHGetValueW", "SHQueryInfoKeyA", "SHQueryInfoKeyW", "SHQueryValueExA", "SHQueryValueExW", "SHRegGetBoolUSValueA", "SHRegGetBoolUSValueW", "SHRegGetUSValueA", "SHRegGetUSValueW", "SHSetValueA", "SHSetValueW", "StrCSpnIW", "StrCSpnW", "StrCatBuffA", "StrCatBuffW", "StrCatW", "StrChrA", "StrChrIA", "StrChrIW", "StrChrW", "StrCmpIA", "StrCmpIW", "StrCmpNA", "StrCmpNIA", "StrCmpNIW", "StrCmpNW", "StrCmpW", "StrCpyNW", "StrCpyW", "StrDupA", "StrDupW", "StrFormatByteSize64A", "StrFormatByteSizeA", "StrFormatByteSizeW", "StrFormatKBSizeW", "StrPBrkW", "StrRChrA", "StrRChrW", "StrRStrIA", "StrRStrIW", "StrSpnW", "StrToIntExA", "StrToIntExW", "StrTrimA", "StrTrimW", "UrlCreateFromPathW", "UrlEscapeA", "UrlEscapeW", "UrlUnescapeA", "UrlUnescapeW", "wnsprintfA", "wnsprintfW", "wvnsprintfA", "wvnsprintfW",
    /* batch 79:  */
    "IUnknown_QueryService",
    /* batch 13:  */
    "SetDefaultDllDirectories",
    /* batch 78:  */
    "WinStationConnectW", "WinStationShadow", "WinStationGetProcessSid",
    /* batch 80: stack-safe window procedures on NT 3.x */
    "SetWindowLongW", "SetWindowLongA", "SetClassLongW", "SetClassLongA",
    /* batch 80:  */
    "RegisterClassW", "RegisterClassA",
    /* batch 81: stock objects: DEFAULT_GUI_FONT, DC_BRUSH, DC_PEN */
    "GetStockObject", "SelectObject", "SetDCBrushColor", "SetDCPenColor", "GetDCBrushColor", "GetDCPenColor",
    /* batch 81:  */
    "VerQueryValueW", "VerQueryValueA",
    /* batch 82: CP_UTF8 in the code-page queries */
    "IsValidCodePage", "GetCPInfo", "GetCPInfoExA",
    /* batch 83: LOCALE_INVARIANT and linguistic flags on older systems */
    "LCMapStringW",
    /* batch 80:  */
    "GetClassInfoW", "GetClassInfoA",
    /* batch 80:  */
    "DefWindowProcW", "DefWindowProcA",
    /* batch 79:  */
    "StrFromTimeIntervalW", "StrFromTimeIntervalA",
    /* batch 78:  */
    "IsEqualGUID", "InternetAttemptConnect", "InternetErrorDlg",
    /* batch 41:  */
    "LoadIconA", "LoadIconW",
    /* batch 85: BS_MULTILINE check boxes and radio buttons on NT 3.x */
    "RexMultiLineButton",
    /* batch 88: menu item text on NT 3.x */
    "InsertMenuW", "InsertMenuA", "AppendMenuW", "AppendMenuA", "ModifyMenuW", "ModifyMenuA", "InsertMenuItemA", "SetMenuItemInfoA",
    /* batch 88:  */
    "GetMenuStringW", "GetMenuStringA", "GetMenuState", "CheckMenuItem", "EnableMenuItem",
    /* batch 25:  */
    "RexMenuFix",
    /* batch 90: long file names on NT 3.1 FAT */
    "FindNextFileW", "FindNextFileA", "FindClose", "SetCurrentDirectoryA",
    /* batch 90:  */
    "RexLfnPathA",
    /* batch 90:  */
    "GetFileVersionInfoSizeW", "GetFileVersionInfoW", "GetFileVersionInfoSizeA", "GetFileVersionInfoA",
    /* batch 91: window values, WINNLS IME state, PathCleanupSpec */
    "WINNLSEnableIME", "WINNLSGetEnableStatus", "PathCleanupSpec",
    /* batch 93: OLE drop targets take File Manager drops on NT 3.x */
    "RegisterDragDrop", "RevokeDragDrop",
    /* batch 93: dropped files */
    "DragQueryFileW", "DragQueryFileA",
    /* batch 4: IsWow64Process2 */
    "IsWow64Process2",
    /* batch 94: NULL-safe rectangle helpers on NT 3.x */
    "SetRectEmpty", "SetRect", "CopyRect", "IsRectEmpty", "InflateRect", "OffsetRect", "EqualRect", "PtInRect", "IntersectRect", "UnionRect",
    /* batch 95: a program's kernel driver: REXLDR /PREPSYS, REXK.SYS */
    "CreateServiceW", "CreateServiceA", "StartServiceW", "StartServiceA", "OpenServiceW", "OpenServiceA", "ChangeServiceConfigW", "ChangeServiceConfigA",
    /* batch 96: object names: Global\\ / Local\\ before Windows 2000 */
    "CreateMutexA", "CreateMutexW", "OpenMutexA", "OpenMutexW", "CreateEventA", "CreateEventW", "OpenEventA", "OpenEventW", "CreateSemaphoreA", "CreateSemaphoreW", "OpenSemaphoreA", "OpenSemaphoreW", "CreateFileMappingA", "CreateFileMappingW", "OpenFileMappingA", "OpenFileMappingW",
    /* batch 97: processor topology: GetLogicalProcessorInformation(Ex) from CPUID */
    "GetLogicalProcessorInformationEx",
    /* batch 97: processor groups and NUMA nodes: one group, one node */
    "GetActiveProcessorGroupCount", "GetMaximumProcessorGroupCount", "GetMaximumProcessorCount", "GetNumaHighestNodeNumber", "GetNumaNodeProcessorMask", "GetNumaNodeProcessorMaskEx", "GetNumaProcessorNode", "GetNumaProcessorNodeEx", "GetNumaNodeNumberFromHandle", "GetNumaProximityNode", "GetNumaProximityNodeEx", "GetNumaAvailableMemoryNode", "GetNumaAvailableMemoryNodeEx", "SetThreadGroupAffinity",
    /* batch 98: SETUPAPI INF installation for systems without it */
    "InstallHinfSectionW", "InstallHinfSectionA", "SetupPromptReboot",
    /* batch 99: PathIsDirectoryEmpty, NtSignalAndWaitForSingleObject */
    "PathIsDirectoryEmptyW", "PathIsDirectoryEmptyA", "NtSignalAndWaitForSingleObject",
    /* batch 99: PathIsDirectoryEmpty, NtSignalAndWaitForSingleObject */
    "RegisterServiceCtrlHandlerExW", "RegisterServiceCtrlHandlerExA",
    /* batch 99: service dispatch */
    "StartServiceCtrlDispatcherW", "StartServiceCtrlDispatcherA", "RegisterServiceCtrlHandlerW", "RegisterServiceCtrlHandlerA",
    /* batch 99: service status */
    "SetServiceStatus",
    /* batch 100: PSAPI device-driver list */
    "EnumDeviceDrivers", "GetDeviceDriverBaseNameA", "GetDeviceDriverBaseNameW", "GetDeviceDriverFileNameA", "GetDeviceDriverFileNameW", "K32EnumDeviceDrivers", "K32GetDeviceDriverBaseNameA", "K32GetDeviceDriverBaseNameW", "K32GetDeviceDriverFileNameA", "K32GetDeviceDriverFileNameW",
    /* batch 101: WinINet HTTP client over Winsock */
    "InternetOpenA", "InternetOpenW", "InternetConnectA", "InternetConnectW", "HttpOpenRequestA", "HttpOpenRequestW", "HttpAddRequestHeadersA", "HttpAddRequestHeadersW", "HttpSendRequestA", "HttpSendRequestW", "HttpSendRequestExA", "HttpSendRequestExW", "InternetWriteFile", "HttpEndRequestA", "HttpEndRequestW", "InternetReadFile", "InternetReadFileExA", "InternetReadFileExW", "InternetQueryDataAvailable", "HttpQueryInfoA", "HttpQueryInfoW", "InternetCrackUrlA", "InternetCrackUrlW", "InternetOpenUrlA", "InternetOpenUrlW", "InternetCloseHandle", "InternetSetStatusCallbackA", "InternetSetStatusCallbackW", "InternetSetStatusCallback", "InternetSetOptionA", "InternetSetOptionW", "InternetQueryOptionA", "InternetQueryOptionW", "InternetGetConnectedState", "InternetGetConnectedStateExA", "InternetGetConnectedStateExW", "InternetCheckConnectionA", "InternetCheckConnectionW",
    /* batch 95: service deletion */
    "DeleteService",
    /* batch 102: SetupDi and Configuration Manager device lists from PCI */
    "SetupDiGetClassDevsA", "SetupDiGetClassDevsW", "SetupDiGetClassDevsExA", "SetupDiGetClassDevsExW", "SetupDiCreateDeviceInfoList", "SetupDiCreateDeviceInfoListExA", "SetupDiCreateDeviceInfoListExW", "SetupDiDestroyDeviceInfoList", "SetupDiGetDeviceInfoListDetailA", "SetupDiGetDeviceInfoListDetailW", "SetupDiEnumDeviceInfo", "SetupDiOpenDeviceInfoA", "SetupDiOpenDeviceInfoW", "SetupDiGetDeviceInstanceIdA", "SetupDiGetDeviceInstanceIdW", "SetupDiGetDeviceRegistryPropertyA", "SetupDiGetDeviceRegistryPropertyW", "SetupDiOpenDevRegKey", "SetupDiEnumDeviceInterfaces", "SetupDiGetDeviceInterfaceDetailA", "SetupDiGetDeviceInterfaceDetailW", "CM_Get_Parent", "CM_Get_Child", "CM_Get_Sibling", "CM_Get_Device_ID_Size", "CM_Get_Device_IDA", "CM_Get_Device_IDW", "CM_Locate_DevNodeA", "CM_Locate_DevNodeW", "CM_Get_DevNode_Status", "CM_Get_DevNode_Registry_PropertyW",
    /* batch 103: FormatMessage for Win32 HRESULTs */
    "FormatMessageW", "FormatMessageA",
    /* batch 104: ReactOS COMCTL32 fixes */
    "ImageList_ReplaceIcon", "ImageList_Add", "GlobalMemoryStatus",
    "CreateCompatibleBitmap",
    /* batch 105: firmware tables before Vista */
    "EnumSystemFirmwareTables", "GetSystemFirmwareTable",
    /* batch 106: Windows Installer engine needs */
    "MD5Init", "MD5Update", "MD5Final", "BindImage", "ApplyPatchToFileW", "ApplyPatchToFileA", "CreateAssemblyCache", "LZClose", "ApphelpCheckRunAppEx", "SE_DynamicShim", "SdbInitDatabase", "SdbReleaseDatabase",
    /* batch 107: SHELL32 helpers newer than the system's */
    "IsNetDrive",
    /* batch 80: window classes by atom */
    "UnregisterClassW", "UnregisterClassA",
    /* shimapi161.c: named pipes of Windows NT 3.1 */
    "WaitNamedPipeW",
    /* shimapi163.c: files in pieces, small things */
    "WriteFileGather", "ReadFileScatter", "GetProcessWorkingSetSize", "SetProcessWorkingSetSize", "GetCharacterPlacementA", "GetCharacterPlacementW", "GetFontLanguageInfo", "SetICMMode", "SHBindToParent", "WNetGetUniversalNameA", "GetCurrentHwProfileW", "CredUIConfirmCredentialsA", "CredUIConfirmCredentialsW",
    /* shimapi164.c: long file names on NT 3.1 */
    "SearchPathW", "SearchPathA", "OpenFile", "_lopen", "_lcreat", "FindFirstChangeNotificationW", "FindFirstChangeNotificationA", "GetFileSecurityW", "GetFileSecurityA", "SetFileSecurityW", "SetFileSecurityA", "AddFontResourceW", "AddFontResourceA", "RemoveFontResourceW", "RemoveFontResourceA", "CreateScalableFontResourceW", "CreateScalableFontResourceA", "GetEnhMetaFileW", "GetEnhMetaFileA", "CopyEnhMetaFileW", "CopyEnhMetaFileA", "CreateEnhMetaFileW", "CreateEnhMetaFileA", "GetMetaFileW", "GetMetaFileA", "CopyMetaFileW", "CopyMetaFileA", "CreateMetaFileW", "CreateMetaFileA", "WinHelpW", "WinHelpA", "FindExecutableW", "FindExecutableA", "sndPlaySoundW", "sndPlaySoundA", "PlaySoundW", "PlaySoundA", "mmioOpenW", "mmioOpenA", "mciSendStringW", "mciSendStringA", "mciSendCommandW", "mciSendCommandA",
    /* shimapi165.c: page setup, menu item places, private data and others */
    "PageSetupDlgW", "PageSetupDlgA", "GetMenuItemRect", "MenuItemFromPoint", "SHGetImageList", "GetSystemDefaultLocaleName", "EnumLanguageGroupLocalesW", "EnumLanguageGroupLocalesA", "LsaStorePrivateData", "LsaRetrievePrivateData", "WNetAddConnection3W", "WNetAddConnection3A", "WNetGetProviderNameW", "WNetGetProviderNameA", "GetProfileType",
    "SearchPathW", "SearchPathA", "OpenFile", "_lopen", "_lcreat", "FindFirstChangeNotificationW", "FindFirstChangeNotificationA", "GetFileSecurityW", "GetFileSecurityA", "SetFileSecurityW", "SetFileSecurityA", "AddFontResourceW", "AddFontResourceA", "RemoveFontResourceW", "RemoveFontResourceA", "CreateScalableFontResourceW", "CreateScalableFontResourceA", "GetEnhMetaFileW", "GetEnhMetaFileA", "CopyEnhMetaFileW", "CopyEnhMetaFileA", "CreateEnhMetaFileW", "CreateEnhMetaFileA", "GetMetaFileW", "GetMetaFileA", "CopyMetaFileW", "CopyMetaFileA", "CreateMetaFileW", "CreateMetaFileA", "WinHelpW", "WinHelpA", "FindExecutableW", "FindExecutableA", "sndPlaySoundW", "sndPlaySoundA", "PlaySoundW", "PlaySoundA", "mmioOpenW", "mmioOpenA", "mciSendStringW", "mciSendStringA", "mciSendCommandW", "mciSendCommandA",
    /* shimapi162.c: regional formats and calendars */
    "GetNumberFormatA", "GetCurrencyFormatA", "EnumDateFormatsW", "EnumDateFormatsA", "EnumDateFormatsExW", "EnumDateFormatsExA", "EnumTimeFormatsW", "EnumTimeFormatsA", "GetCalendarInfoW", "GetCalendarInfoA", "SetCalendarInfoW", "SetCalendarInfoA", "EnumCalendarInfoW", "EnumCalendarInfoA", "EnumCalendarInfoExW", "EnumCalendarInfoExA", "SetLocaleInfoW", "SetLocaleInfoA", "EnumSystemCodePagesW", "EnumSystemCodePagesA", "EnumSystemLanguageGroupsW", "EnumSystemLanguageGroupsA",
    /* batch 141: SHELL32's functions known by number, change notifications */
    "SHChangeNotifyRegister", "SHChangeNotifyRegisterThread", "SHChangeNotifyDeregister", "SHChangeNotifySuspendResume", "SHChangeNotification_Lock", "SHChangeNotification_Unlock", "IsUserAnAdmin", "ShellMessageBoxA", "ShellMessageBoxW", "DriveType", "RealDriveType", "InvalidateDriveType", "IsLFNDriveA", "IsLFNDriveW", "Win32CreateDirectory", "Win32RemoveDirectory", "Win32DeleteFile", "PathIsExe", "PathQualify", "PathResolve", "PathMakeUniqueName", "PathYetAnotherMakeUniqueName", "PathGetShortPath", "PathBuildRootA", "PathBuildRootW", "PathSetDlgItemPathA", "PathSetDlgItemPathW", "PathFindOnPathA", "PathFindOnPathW", "PathParseIconLocationA", "PathParseIconLocationW", "Shell_MergeMenus", "GUIDFromStringA", "GUIDFromStringW", "ILGlobalClone", "ILGlobalFree", "ILLoadFromStream", "ILSaveToStream", "ILGetDisplayName", "SHUpdateImageA", "SHUpdateImageW", "SHHandleUpdateImage", "SHFlushSFCache",
    /* batch 141: paths shortened to a width */
    "PathCompactPathA", "PathCompactPathW", "DoEnvironmentSubstW",
    /* batch 142: USER32 window, menu, desktop and DPI functions */
    "AddClipboardFormatListener", "AdjustWindowRectExForDpi", "AreDpiAwarenessContextsEqual", "BroadcastSystemMessageA", "BroadcastSystemMessageExA", "BroadcastSystemMessageExW", "BroadcastSystemMessageW", "CalculatePopupWindowPosition", "CascadeWindows", "DrawAnimatedRects", "DrawCaption", "DrawStateA", "EnableNonClientDpiScaling", "EndMenu", "EnumDesktopWindows", "EnumDesktopsA", "EnumDesktopsW", "EnumWindowStationsA", "EnumWindowStationsW", "FindWindowExA", "GetClipboardSequenceNumber", "GetDpiForSystem", "GetDpiForWindow", "GetDpiFromDpiAwarenessContext", "GetIconInfoExA", "GetIconInfoExW", "GetListBoxInfo", "GetMenuBarInfo", "GetMenuContextHelpId", "GetMenuInfo", "GetMenuItemInfoA", "GetPhysicalCursorPos", "GetProcessDefaultLayout", "GetShellWindow", "GetSystemDpiForProcess", "GetSystemMetricsForDpi", "GetThreadDpiAwarenessContext", "GetTitleBarInfo", "GetUpdatedClipboardFormats", "GetUserObjectInformationA", "GetWindowContextHelpId", "GetWindowDpiAwarenessContext", "GetWindowInfo", "GetWindowModuleFileNameA", "GetWindowModuleFileNameW", "IsGUIThread", "IsHungAppWindow", "IsValidDpiAwarenessContext", "LogicalToPhysicalPoint", "LogicalToPhysicalPointForPerMonitorDPI", "MapVirtualKeyExA", "MessageBoxIndirectA", "PaintDesktop", "PhysicalToLogicalPoint", "PhysicalToLogicalPointForPerMonitorDPI", "PrivateExtractIconsA", "PrivateExtractIconsW", "RealChildWindowFromPoint", "RealGetWindowClassA", "RemoveClipboardFormatListener", "SetCoalescableTimer", "SetMenuContextHelpId", "SetMenuInfo", "SetMessageExtraInfo", "SetPhysicalCursorPos", "SetProcessDpiAwarenessContext", "SetThreadDpiAwarenessContext", "SetWindowContextHelpId", "ShowWindowAsync", "ShutdownBlockReasonCreate", "ShutdownBlockReasonDestroy", "ShutdownBlockReasonQuery", "SystemParametersInfoForDpi", "TileWindows", "VkKeyScanExA", "VkKeyScanExW", "WindowFromPhysicalPoint",
    /* batch 143: Windows 95's static control on NT 3.x */
    "RexCtlFix",
    /* batch 181: international host names, IPv6 text, GUID text, certificates in program files */
    "IdnToAscii", "IdnToUnicode", "IdnToNameprepUnicode", "RtlIpv6AddressToStringExA", "RtlIpv6AddressToStringExW", "RtlIpv6AddressToStringA", "RtlIpv6AddressToStringW", "RtlIpv6StringToAddressA", "RtlIpv6StringToAddressW", "RtlIpv6StringToAddressExA", "RtlIpv6StringToAddressExW", "InetPtonW", "InetNtopW", "RtlGUIDFromString", "ImageEnumerateCertificates", "ImageGetCertificateHeader", "ImageGetCertificateData", "ImageAddCertificate", "ImageRemoveCertificate",
    /* batch 181: one character */
    "ChrCmpIW", "ChrCmpIA", "RtlDowncaseUnicodeChar",
    /* batch 108: font names of later systems */
    "EnumFontFamiliesW",
    /* batch 108: font names of later systems, GDI+ halftone palette */
    "GdipCreateHalftonePalette",
    /* batch 109: ExpandEnvironmentStrings with a large buffer before Windows 2000 */
    "ExpandEnvironmentStringsA", "ExpandEnvironmentStringsW",
    /* batch 110: waitable timers, context help ids, UI languages, computer object names */
    "CreateWaitableTimerA", "CreateWaitableTimerW", "CreateWaitableTimerExA", "OpenWaitableTimerA", "OpenWaitableTimerW", "SetWaitableTimer", "CancelWaitableTimer", "SetWindowContextHelpId", "GetWindowContextHelpId", "SetMenuContextHelpId", "GetMenuContextHelpId", "EnumUILanguagesA", "EnumUILanguagesW", "GetComputerObjectNameA", "GetComputerObjectNameW",
    /* batch 111: reading INF files (SETUPAPI) */
    "SetupOpenInfFileA", "SetupOpenInfFileW", "SetupOpenAppendInfFileA", "SetupOpenAppendInfFileW", "SetupCloseInfFile", "SetupFindFirstLineA", "SetupFindFirstLineW", "SetupFindNextLine", "SetupFindNextMatchLineA", "SetupFindNextMatchLineW", "SetupGetLineByIndexA", "SetupGetLineByIndexW", "SetupGetLineCountA", "SetupGetLineCountW", "SetupGetLineTextA", "SetupGetLineTextW", "SetupGetFieldCount", "SetupGetStringFieldA", "SetupGetStringFieldW", "SetupGetIntField", "SetupGetMultiSzFieldA", "SetupGetMultiSzFieldW", "SetupGetBinaryField", "SetupEnumInfSectionsA", "SetupEnumInfSectionsW", "SetupSetDirectoryIdA", "SetupSetDirectoryIdW",
    /* batch 144: CryptoAPI with keys over RSAENH.DLL; IMAGEHLP certificates, SHA-1 / MD4 of ADVAPI32 */
    "CryptContextAddRef", "CryptGetProvParam", "CryptSetProvParam", "CryptEnumProvidersA", "CryptEnumProvidersW", "CryptEnumProviderTypesA", "CryptEnumProviderTypesW", "CryptGetDefaultProviderA", "CryptGetDefaultProviderW", "CryptHashSessionKey", "CryptSignHashA", "CryptVerifySignatureW", "CryptGenKey", "CryptDeriveKey", "CryptImportKey", "CryptExportKey", "CryptGetUserKey", "CryptDuplicateKey", "CryptGetKeyParam", "CryptSetKeyParam", "CryptEncrypt", "CryptDecrypt", "ImageGetCertificateHeader", "ImageGetCertificateData", "ImageEnumerateCertificates", "ImageAddCertificate", "ImageRemoveCertificate", "RtlGUIDFromString", "A_SHAInit", "A_SHAUpdate", "A_SHAFinal", "MD4Init", "MD4Update", "MD4Final",
    /* batch 145: Windows 95's dialog colours on NT 3.x */
    "GetWindowLongA", "GetWindowLongW",
    /* batch 146: icons with an alpha channel before Windows XP */
    "GetIconInfo", "DestroyIcon", "CopyIcon", "CreateIconIndirect",
    /* batch 146: icons as they are: size and alpha */
    "CreateIconFromResource", "ExtractIconA", "ExtractIconW",
    /* batch 22: SendDlgItemMessage as SendMessage */
    "SendDlgItemMessageA", "SendDlgItemMessageW",
    /* batch 148: a character the font lacks from another font */
    "GetTextExtentPoint32W", "GetTextExtentPoint32A", "GetTextExtentPointW", "GetTextExtentPointA", "GetTextExtentExPointW", "GetTextExtentExPointA", "GetCharWidth32W", "GetCharWidthW", "GetCharABCWidthsW",
    /* batch 183: Winsock 2 on Winsock 1.1 */
    "accept", "bind", "closesocket", "connect", "getpeername", "getsockname", "getsockopt", "ioctlsocket", "listen", "recv", "recvfrom", "select", "send", "sendto", "setsockopt", "shutdown", "socket", "WSAAsyncSelect", "WSAStartup", "AcceptEx", "GetAcceptExSockaddrs", "WSAEnumNetworkEvents", "WSAWaitForMultipleEvents", "WSAGetOverlappedResult", "WSARecvDisconnect", "WSAPoll", "WSAEnumProtocolsA", "WSAEnumProtocolsW", "RexSock11",
    /* batch 180: REXNET.DLL (tools/mknetshim.py) */
    "AcceptSecurityContext", "AddCredentialsA", "AddCredentialsW", "AddSecurityPackageA",
    "AddSecurityPackageW", "ApplyControlToken", "AsyncInstallDistributionUnit", "BCryptAddContextFunction",
    "BCryptAddContextFunctionProvider", "BCryptDecrypt", "BCryptDeriveKey", "BCryptDeriveKeyCapi",
    "BCryptDeriveKeyPBKDF2", "BCryptDestroyKey", "BCryptDestroySecret", "BCryptDuplicateHash",
    "BCryptDuplicateKey", "BCryptEncrypt", "BCryptEnumAlgorithms", "BCryptEnumContextFunctions",
    "BCryptExportKey", "BCryptFinalizeKeyPair", "BCryptFreeBuffer", "BCryptGenerateKeyPair",
    "BCryptGenerateSymmetricKey", "BCryptGetFipsAlgorithmMode", "BCryptImportKey", "BCryptImportKeyPair",
    "BCryptKeyDerivation", "BCryptRegisterProvider", "BCryptRemoveContextFunction", "BCryptRemoveContextFunctionProvider",
    "BCryptSecretAgreement", "BCryptSetProperty", "BCryptSignHash", "BCryptUnregisterProvider",
    "BCryptVerifySignature", "BindAsyncMoniker", "CertAddCRLContextToStore", "CertAddCTLContextToStore",
    "CertAddCertificateContextToStore", "CertAddCertificateLinkToStore", "CertAddEncodedCRLToStore", "CertAddEncodedCTLToStore",
    "CertAddEncodedCertificateToStore", "CertAddEncodedCertificateToSystemStoreA", "CertAddEncodedCertificateToSystemStoreW", "CertAddEnhancedKeyUsageIdentifier",
    "CertAddSerializedElementToStore", "CertAlgIdToOID", "CertCompareCertificate", "CertCompareCertificateName",
    "CertCompareIntegerBlob", "CertComparePublicKeyInfo", "CertControlStore", "CertCreateCRLContext",
    "CertCreateCTLContext", "CertCreateCertificateChainEngine", "CertCreateContext", "CertCreateSelfSignCertificate",
    "CertDeleteCRLFromStore", "CertDeleteCTLFromStore", "CertDeleteCertificateFromStore", "CertDllVerifyRevocation",
    "CertDuplicateCRLContext", "CertDuplicateCTLContext", "CertDuplicateCertificateChain", "CertDuplicateStore",
    "CertEnumCRLContextProperties", "CertEnumCTLContextProperties", "CertEnumCTLsInStore", "CertEnumCertificateContextProperties",
    "CertEnumPhysicalStore", "CertEnumSystemStore", "CertFindAttribute", "CertFindCRLInStore",
    "CertFindCTLInStore", "CertFindCertificateInCRL", "CertFindExtension", "CertFindRDNAttr",
    "CertFreeCTLContext", "CertGetCRLContextProperty", "CertGetCRLFromStore", "CertGetCTLContextProperty",
    "CertGetCertificateContextProperty", "CertGetIntendedKeyUsage", "CertGetIssuerCertificateFromStore", "CertGetPublicKeyLength",
    "CertGetStoreProperty", "CertGetSubjectCertificateFromStore", "CertGetValidUsages", "CertIsRDNAttrsInCertificateName",
    "CertIsValidCRLForCertificate", "CertOIDToAlgId", "CertOpenSystemStoreA", "CertRDNValueToStrA",
    "CertRDNValueToStrW", "CertRegisterPhysicalStore", "CertRegisterSystemStore", "CertRemoveEnhancedKeyUsageIdentifier",
    "CertRemoveStoreFromCollection", "CertSaveStore", "CertSerializeCRLStoreElement", "CertSerializeCTLStoreElement",
    "CertSerializeCertificateStoreElement", "CertSetCRLContextProperty", "CertSetCTLContextProperty", "CertSetCertificateContextProperty",
    "CertSetEnhancedKeyUsage", "CertSetStoreProperty", "CertStrToNameA", "CertStrToNameW",
    "CertUnregisterPhysicalStore", "CertUnregisterSystemStore", "CertVerifyCRLRevocation", "CertVerifyCRLTimeValidity",
    "CertVerifyCTLUsage", "CertVerifyCertificateChainPolicy", "CertVerifyRevocation", "CertVerifySubjectCertificateContext",
    "CertVerifyValidityNesting", "CoGetClassObjectFromURL", "CoInternetCombineIUri", "CoInternetCombineUrl",
    "CoInternetCombineUrlEx", "CoInternetCompareUrl", "CoInternetCreateSecurityManager", "CoInternetCreateZoneManager",
    "CoInternetGetSecurityUrl", "CoInternetGetSecurityUrlEx", "CoInternetIsFeatureEnabled", "CoInternetIsFeatureEnabledForUrl",
    "CoInternetIsFeatureZoneElevationEnabled", "CoInternetParseIUri", "CoInternetParseUrl", "CoInternetQueryInfo",
    "CoInternetSetFeatureEnabled", "CommitUrlCacheEntryA", "CommitUrlCacheEntryW", "CompareSecurityIds",
    "CompleteAuthToken", "CopyBindInfo", "CopyStgMedium", "CreateAsyncBindCtx",
    "CreateAsyncBindCtxEx", "CreateFormatEnumerator", "CreateIUriBuilder", "CreateMD5SSOHash",
    "CreateURLMoniker", "CreateURLMonikerEx", "CreateURLMonikerEx2", "CreateUri",
    "CreateUriWithFragment", "CreateUrlCacheContainerA", "CreateUrlCacheContainerW", "CreateUrlCacheEntryA",
    "CreateUrlCacheEntryW", "CreateUrlCacheGroup", "CryptCATAdminAcquireContext2", "CryptCATAdminAddCatalog",
    "CryptCATAdminCalcHashFromFileHandle2", "CryptCATAdminRemoveCatalog", "CryptCATAdminResolveCatalogPath", "CryptCATCDFClose",
    "CryptCATCDFEnumCatAttributes", "CryptCATCDFEnumMembersByCDFTagEx", "CryptCATCDFOpen", "CryptCATClose",
    "CryptCATEnumerateAttr", "CryptCATEnumerateCatAttr", "CryptCATEnumerateMember", "CryptCATGetAttrInfo",
    "CryptCATGetCatAttrInfo", "CryptCATGetMemberInfo", "CryptCATOpen", "CryptCATPersistStore",
    "CryptCATPutAttrInfo", "CryptCATPutCatAttrInfo", "CryptCATPutMemberInfo", "CryptDecodeObject",
    "CryptDecodeObjectEx", "CryptEncodeObject", "CryptEncodeObjectEx", "CryptEncryptMessage",
    "CryptEnumOIDInfo", "CryptExportPublicKeyInfo", "CryptExportPublicKeyInfoEx", "CryptFindCertificateKeyProvInfo",
    "CryptFindLocalizedName", "CryptFindOIDInfo", "CryptFormatObject", "CryptFreeOIDFunctionAddress",
    "CryptGetDefaultOIDDllList", "CryptGetDefaultOIDFunctionAddress", "CryptGetMessageCertificates", "CryptGetMessageSignerCount",
    "CryptGetOIDFunctionAddress", "CryptGetOIDFunctionValue", "CryptGetObjectUrl", "CryptHashCertificate",
    "CryptHashCertificate2", "CryptHashMessage", "CryptHashPublicKeyInfo", "CryptHashToBeSigned",
    "CryptImportPublicKeyInfoEx", "CryptImportPublicKeyInfoEx2", "CryptInitOIDFunctionSet", "CryptInstallOIDFunctionAddress",
    "CryptMemAlloc", "CryptMemFree", "CryptMemRealloc", "CryptMsgControl",
    "CryptMsgDuplicate", "CryptMsgEncodeAndSignCTL", "CryptMsgGetAndVerifySigner", "CryptMsgOpenToDecode",
    "CryptMsgOpenToEncode", "CryptMsgSignCTL", "CryptMsgUpdate", "CryptMsgVerifyCountersignatureEncoded",
    "CryptMsgVerifyCountersignatureEncodedEx", "CryptRegisterDefaultOIDFunction", "CryptRegisterOIDFunction", "CryptRegisterOIDInfo",
    "CryptRetrieveObjectByUrlA", "CryptRetrieveObjectByUrlW", "CryptSIPAddProvider", "CryptSIPCreateIndirectData",
    "CryptSIPGetSignedDataMsg", "CryptSIPLoad", "CryptSIPPutSignedDataMsg", "CryptSIPRemoveProvider",
    "CryptSIPRemoveSignedDataMsg", "CryptSIPRetrieveSubjectGuid", "CryptSIPRetrieveSubjectGuidForCatalogFile", "CryptSIPVerifyIndirectData",
    "CryptSetKeyIdentifierProperty", "CryptSetOIDFunctionValue", "CryptSetProviderA", "CryptSetProviderExA",
    "CryptSetProviderExW", "CryptSetProviderW", "CryptSignAndEncodeCertificate", "CryptSignCertificate",
    "CryptSignMessage", "CryptStringToBinaryA", "CryptUIDlgCertMgr", "CryptUIDlgSelectCertificateA",
    "CryptUIDlgSelectCertificateFromStore", "CryptUIDlgSelectCertificateW", "CryptUIDlgSelectStoreA", "CryptUIDlgSelectStoreW",
    "CryptUIDlgViewCertificateA", "CryptUIDlgViewContext", "CryptUIDlgViewSignerInfoA", "CryptUIWizDigitalSign",
    "CryptUIWizExport", "CryptUIWizImport", "CryptUnregisterDefaultOIDFunction", "CryptUnregisterOIDFunction",
    "CryptUnregisterOIDInfo", "CryptVerifyCertificateSignature", "CryptVerifyCertificateSignatureEx", "CryptVerifyDetachedMessageHash",
    "CryptVerifyDetachedMessageSignature", "CryptVerifyMessageHash", "CryptVerifyMessageSignature", "DecryptMessage",
    "DeleteIE3Cache", "DeleteSecurityContext", "DeleteSecurityPackageA", "DeleteSecurityPackageW",
    "DeleteUrlCacheContainerA", "DeleteUrlCacheContainerW", "DeleteUrlCacheEntry", "DeleteUrlCacheEntryA",
    "DeleteUrlCacheEntryW", "DeleteUrlCacheGroup", "DeleteWpadCacheForNetworks", "DetectAutoProxyUrl",
    "DllRegisterServerEx", "EncryptMessage", "EnumerateSecurityPackagesA", "EnumerateSecurityPackagesW",
    "ExportSecurityContext", "Extract", "FaultInIEFeature", "FindCertsByIssuer",
    "FindCloseUrlCache", "FindFirstUrlCacheContainerA", "FindFirstUrlCacheContainerW", "FindFirstUrlCacheEntryA",
    "FindFirstUrlCacheEntryExA", "FindFirstUrlCacheEntryExW", "FindFirstUrlCacheEntryW", "FindFirstUrlCacheGroup",
    "FindMimeFromData", "FindNextUrlCacheContainerA", "FindNextUrlCacheContainerW", "FindNextUrlCacheEntryA",
    "FindNextUrlCacheEntryExA", "FindNextUrlCacheEntryExW", "FindNextUrlCacheEntryW", "FindNextUrlCacheGroup",
    "FreeContextBuffer", "FreeCredentialsHandle", "FreeUrlCacheSpaceA", "FreeUrlCacheSpaceW",
    "FtpCommandA", "FtpCommandW", "FtpCreateDirectoryA", "FtpCreateDirectoryW",
    "FtpDeleteFileA", "FtpDeleteFileW", "FtpFindFirstFileA", "FtpFindFirstFileW",
    "FtpGetCurrentDirectoryA", "FtpGetCurrentDirectoryW", "FtpGetFileA", "FtpGetFileSize",
    "FtpGetFileW", "FtpOpenFileA", "FtpOpenFileW", "FtpPutFileA",
    "FtpPutFileW", "FtpRemoveDirectoryA", "FtpRemoveDirectoryW", "FtpRenameFileA",
    "FtpRenameFileW", "FtpSetCurrentDirectoryA", "FtpSetCurrentDirectoryW", "GetClassFileOrMime",
    "GetDiskInfoA", "GetIUriPriv", "GetSoftwareUpdateInfo", "GetUrlCacheConfigInfoA",
    "GetUrlCacheConfigInfoW", "GetUrlCacheEntryInfoA", "GetUrlCacheEntryInfoExA", "GetUrlCacheEntryInfoExW",
    "GetUrlCacheEntryInfoW", "GetUrlCacheGroupAttributeA", "GetUrlCacheGroupAttributeW", "GetUserNameExA",
    "GopherCreateLocatorA", "GopherCreateLocatorW", "GopherFindFirstFileA", "GopherFindFirstFileW",
    "GopherGetAttributeA", "GopherGetAttributeW", "GopherGetLocatorTypeA", "GopherGetLocatorTypeW",
    "GopherOpenFileA", "GopherOpenFileW", "HlinkNavigateString", "HlinkSimpleNavigateToMoniker",
    "HlinkSimpleNavigateToString", "I_CertUpdateStore", "ImpersonateSecurityContext", "ImportSecurityContextA",
    "ImportSecurityContextW", "IncrementUrlCacheHeaderData", "InitSecurityInterfaceA", "InitializeSecurityContextA",
    "InitializeSecurityContextW", "InternetAutodial", "InternetAutodialHangup", "InternetCanonicalizeUrlA",
    "InternetCanonicalizeUrlW", "InternetClearAllPerSiteCookieDecisions", "InternetCombineUrlA", "InternetCombineUrlW",
    "InternetConfirmZoneCrossing", "InternetConfirmZoneCrossingA", "InternetConfirmZoneCrossingW", "InternetCreateUrlA",
    "InternetCreateUrlW", "InternetDial", "InternetDialA", "InternetDialW",
    "InternetEnumPerSiteCookieDecisionA", "InternetEnumPerSiteCookieDecisionW", "InternetFindNextFileA", "InternetFindNextFileW",
    "InternetGetConnectedStateEx", "InternetGetCookieA", "InternetGetCookieExA", "InternetGetCookieExW",
    "InternetGetCookieW", "InternetGetLastResponseInfoA", "InternetGetLastResponseInfoW", "InternetGetPerSiteCookieDecisionA",
    "InternetGetPerSiteCookieDecisionW", "InternetGetSecurityInfoByURL", "InternetGetSecurityInfoByURLA", "InternetGetSecurityInfoByURLW",
    "InternetGoOnline", "InternetGoOnlineA", "InternetGoOnlineW", "InternetHangUp",
    "InternetInitializeAutoProxyDll", "InternetLockRequestFile", "InternetQueryFortezzaStatus", "InternetSetCookieA",
    "InternetSetCookieExA", "InternetSetCookieExW", "InternetSetCookieW", "InternetSetFilePointer",
    "InternetSetOptionExA", "InternetSetOptionExW", "InternetSetPerSiteCookieDecisionA", "InternetSetPerSiteCookieDecisionW",
    "InternetShowSecurityInfoByURL", "InternetShowSecurityInfoByURLA", "InternetShowSecurityInfoByURLW", "InternetTimeFromSystemTime",
    "InternetTimeFromSystemTimeA", "InternetTimeFromSystemTimeW", "InternetTimeToSystemTime", "InternetTimeToSystemTimeA",
    "InternetTimeToSystemTimeW", "InternetUnlockRequestFile", "IsAsyncMoniker", "IsCatalogFile",
    "IsDomainLegalCookieDomainW", "IsHostInProxyBypassList", "IsLoggingEnabledA", "IsLoggingEnabledW",
    "IsUrlCacheEntryExpiredA", "IsUrlCacheEntryExpiredW", "IsValidURL", "LoadUrlCacheContent",
    "LsaCallAuthenticationPackage", "LsaEnumerateLogonSessions", "LsaGetLogonSessionData", "LsaLookupAuthenticationPackage",
    "LsaRegisterLogonProcess", "MakeSignature", "MapBrowserEmulationModeToUserAgent", "MkParseDisplayNameEx",
    "ObtainUserAgentString", "PFXExportCertStore", "PFXExportCertStoreEx", "PFXImportCertStore",
    "PFXIsPFXBlob", "PFXVerifyPassword", "ParseX509EncodedCertificateForListBoxEntry", "PrivacyGetZonePreferenceW",
    "PrivacySetZonePreferenceW", "QueryContextAttributesA", "QueryContextAttributesW", "QueryCredentialsAttributesA",
    "QueryCredentialsAttributesW", "QuerySecurityContextToken", "QuerySecurityPackageInfoA", "QuerySecurityPackageInfoW",
    "ReadUrlCacheEntryStream", "RegisterBindStatusCallback", "RegisterFormatEnumerator", "RegisterMediaTypes",
    "RegisterUrlCacheNotification", "ReleaseBindInfo", "ResumeSuspendedDownload", "RetrieveUrlCacheEntryFileA",
    "RetrieveUrlCacheEntryFileW", "RetrieveUrlCacheEntryStreamA", "RetrieveUrlCacheEntryStreamW", "RevertSecurityContext",
    "RevokeBindStatusCallback", "RevokeFormatEnumerator", "RunOnceUrlCache", "SealMessage",
    "SetContextAttributesA", "SetContextAttributesW", "SetUrlCacheConfigInfoA", "SetUrlCacheConfigInfoW",
    "SetUrlCacheEntryGroup", "SetUrlCacheEntryGroupA", "SetUrlCacheEntryGroupW", "SetUrlCacheEntryInfoA",
    "SetUrlCacheEntryInfoW", "SetUrlCacheGroupAttributeA", "SetUrlCacheGroupAttributeW", "ShouldShowIntranetWarningSecband",
    "ShowClientAuthCerts", "TranslateNameA", "TranslateNameW", "URLDownloadToCacheFileA",
    "URLDownloadToCacheFileW", "URLDownloadToFileA", "URLDownloadToFileW", "URLOpenBlockingStreamA",
    "URLOpenBlockingStreamW", "URLOpenPullStreamW", "URLOpenStreamA", "URLOpenStreamW",
    "UnlockUrlCacheEntryFile", "UnlockUrlCacheEntryFileA", "UnlockUrlCacheEntryFileW", "UnlockUrlCacheEntryStream",
    "UnsealMessage", "UrlMkGetSessionOption", "UrlMkSetSessionOption", "VerifySignature",
    "WTHelperCertCheckValidSignature", "WTHelperGetFileHandle", "WTHelperGetFileName", "WTHelperGetKnownUsages",
    "WTHelperGetProvCertFromChain", "WTHelperGetProvPrivateDataFromChain", "WTHelperGetProvSignerFromChain", "WVTAsn1CatMemberInfoDecode",
    "WVTAsn1CatMemberInfoEncode", "WVTAsn1CatNameValueDecode", "WVTAsn1CatNameValueEncode", "WVTAsn1SpcFinancialCriteriaInfoDecode",
    "WVTAsn1SpcFinancialCriteriaInfoEncode", "WVTAsn1SpcIndirectDataContentDecode", "WVTAsn1SpcIndirectDataContentEncode", "WVTAsn1SpcLinkDecode",
    "WVTAsn1SpcLinkEncode", "WVTAsn1SpcPeImageDataDecode", "WVTAsn1SpcPeImageDataEncode", "WVTAsn1SpcSpOpusInfoDecode",
    "WVTAsn1SpcSpOpusInfoEncode", "WinHttpCreateProxyResolver", "WinHttpFreeProxyResult", "WinHttpFreeProxyResultEx",
    "WinHttpFreeProxySettings", "WinHttpGetProxyForUrlEx", "WinHttpGetProxyForUrlEx2", "WinHttpGetProxyResult",
    "WinHttpGetProxyResultEx", "WinHttpGetProxySettingsVersion", "WinHttpReadProxySettings", "WinHttpResetAutoProxy",
    "WinHttpSetDefaultProxyConfiguration", "WinHttpWebSocketClose", "WinHttpWebSocketCompleteUpgrade", "WinHttpWebSocketQueryCloseStatus",
    "WinHttpWebSocketReceive", "WinHttpWebSocketSend", "WinHttpWebSocketShutdown", "WinHttpWriteProxySettings",
    "WinVerifyTrustEx", "WintrustAddActionID", "WintrustAddDefaultForUsage", "WintrustCertificateTrust",
    "WintrustGetRegPolicyFlags", "WintrustLoadFunctionPointers", "WintrustRemoveActionID", "WintrustSetRegPolicyFlags",
    /* end of batch 180 */
    /* batch 26: a temporary name that belongs to a folder */
    "GetTempFileNameA",
    /* batch 184: section names and structures of profile files */
    "GetPrivateProfileSectionNamesA", "GetPrivateProfileSectionNamesW", "GetPrivateProfileStructA", "GetPrivateProfileStructW", "WritePrivateProfileStructA", "WritePrivateProfileStructW",
    /* batch 149: fonts of later systems by their kind */
    "CreateFontIndirectW", "CreateFontIndirectA", "CreateFontW", "CreateFontA",
    /* batch 150: pop-up menus on NT 3.x */
    "TrackPopupMenu", "TrackPopupMenuEx",
    /* batch 113: SETUPAPI's module, LZ32 as KERNEL32, RtlIsTextUnicode */
    "GetExpandedNameA", "GetExpandedNameW", "LZInit", "LZOpenFileA", "LZOpenFileW", "LZCopy", "CopyLZFile", "LZRead", "LZSeek", "LZStart", "LZDone", "RtlIsTextUnicode", "I_ScPnPGetServiceName",
    /* batch 168: the network configuration (INetCfg); where an INF came from */
    "SetupCopyOEMInfA", "SetupCopyOEMInfW", "CMP_WaitNoPendingInstallEvents",
    /* batch 169: what MFC42.DLL and Visual Basic 5 ask for */
    "GetProcessVersion", "OleCreateFontIndirect", "OleCreatePictureIndirect", "OleCreatePropertyFrameIndirect", "OleCreatePropertyFrame", "OleLoadPictureEx", "OleTranslateColor", "OleIconToCursor",
    /* batch 170: what components of Windows 7 ask of the system */
    "GetWriteWatch", "ResetWriteWatch", "GetFileVersionInfoExW", "GetFileVersionInfoExA", "GetFileVersionInfoSizeExW", "GetFileVersionInfoSizeExA", "RegDeleteKeyExA", "EncodeSystemPointer", "DecodeSystemPointer", "GetTimeZoneInformationForYear",
    /* batch 171: what the programs of Office 2007 ask of DLLs the older systems lack */
    "SHCreateFileExtractIconW", "SHCreateShellItem", "SetDefaultPrinterA", "SetDefaultPrinterW", "TTGetEmbeddingType", "TTIsEmbeddingEnabled", "TTIsEmbeddingEnabledForFacename", "TTEnableEmbeddingForFacename",
    "TTEmbedFont", "TTEmbedFontEx", "TTEmbedFontFromFileA", "TTLoadEmbeddedFont", "TTDeleteEmbeddedFont", "TTGetEmbeddedFontInfo", "DsMakeSpnW", "DsMakeSpnA",
    "DsFreeNameResultW", "DsFreeNameResultA", "DsGetDcNameW", "DsGetDcNameA", "DsGetSiteNameW", "DsGetSiteNameA", "NetGetJoinInformation", "RasDialDlgW",
    "RasDialDlgA", "RasPhonebookDlgW", "RasPhonebookDlgA", "RasEntryDlgW", "RasEntryDlgA", "TraceRegisterExW", "TraceRegisterExA", "TraceDeregisterW",
    "TraceDeregisterA", "TraceDeregisterExW", "TraceDeregisterExA", "TraceGetConsoleW", "TraceGetConsoleA", "TracePrintfW", "TracePrintfA", "TracePrintfExW",
    "TracePrintfExA", "TraceVprintfExW", "TraceVprintfExA", "TracePutsExW", "TracePutsExA", "TraceDumpExW", "TraceDumpExA", "SnmpUtilMemAlloc",
    "SnmpUtilMemReAlloc", "SnmpUtilMemFree", "SfcIsFileProtected", "SfcGetNextProtectedFile", "SfcIsKeyProtected", "HidD_GetHidGuid", "HidP_MaxUsageListLength", "ADsOpenObject",
    "ADsGetObject", "ADsSetLastError", "ADsGetLastError", "AllocADsMem", "FreeADsMem", "ReallocADsMem", "AllocADsStr", "FreeADsStr",
    "ReallocADsStr", "ADsBuildVarArrayStr", "ADsBuildVarArrayInt", "DsBindW", "DsBindA", "DsBindWithCredW", "DsBindWithCredA", "DsUnBindW",
    "DsUnBindA", "DsCrackNamesW", "DsCrackNamesA", "DsServerRegisterSpnW", "DsServerRegisterSpnA", "ldap_abandon", "ldap_count_entries", "ldap_result",
    "ldap_get_values", "ldap_get_valuesW", "ldap_value_free", "ldap_value_freeW", "ldap_search_ext", "ldap_search_extW", "ldap_count_values", "ldap_count_valuesW",
    "ldap_result2error", "ldap_connect",
    /* batch 172: what a Windows Installer patch applies to */
    "MsiExtractPatchXMLDataW", "MsiExtractPatchXMLDataA",
    /* batch 166: dates, times, locales and language names where a system has only part of the functions */
    "IsValidLocaleName", "GetDateFormatW", "GetTimeFormatW", "EnumTimeFormatsEx", "GetCalendarInfoEx", "EnumCalendarInfoExEx", "GetNLSVersion", "GetNLSVersionEx", "FindNLSString", "FindNLSStringEx", "VerLanguageNameA", "VerLanguageNameW",
    /* batch 185: wsprintf with the formats of later systems */
    "wsprintfA", "wsprintfW", "wvsprintfA", "wvsprintfW",
    /* batch 26: NULL pointers in GetDiskFreeSpace */
    "GetDiskFreeSpaceA",
    /* batch 114: work items, timer queues, SetLayeredWindowAttributes, small ends of ntdll, shlwapi and tracing */
    "CreateTimerQueue", "DeleteTimerQueue", "DeleteTimerQueueEx", "ChangeTimerQueueTimer", "CancelTimerQueueTimer", "DbgPrintEx", "vDbgPrintEx", "RtlInitializeSListHead", "RtlInterlockedPushEntrySList", "RtlInterlockedPopEntrySList", "RtlInterlockedFlushSList", "RtlQueryDepthSList", "RtlFirstEntrySList", "NtYieldExecution", "ZwYieldExecution", "NtSetSystemInformation", "ZwSetSystemInformation", "DelayLoadFailureHook", "TraceMessage", "TraceMessageVa", "GdiEntry13", "UrlIsW", "UrlIsA", "UrlIsOpaqueW", "UrlIsOpaqueA", "UrlIsNoHistoryW", "UrlIsNoHistoryA", "SetLayeredWindowAttributes",
    /* batch 186: volume information of an open file */
    "GetVolumeInformationByHandleW",
    /* batch 187: texts of buttons, labels and captions with characters the bitmap fonts lack */
    "SetWindowTextW", "SetWindowTextA", "SetDlgItemTextW", "SetDlgItemTextA",
    /* batch 115: a signed .NET program's own header; names of performance counters */
    "MapViewOfFile", "MapViewOfFileEx", "LoadPerfCounterTextStringsW", "LoadPerfCounterTextStringsA", "UnloadPerfCounterTextStringsW", "UnloadPerfCounterTextStringsA",
    /* batch 17: DIB sections on NT 3.1: the rest of the drawing calls, and what moves or clips a DC */
    "SetPixelV", "PolyDraw", "PolyTextOutA", "PolyTextOutW", "ArcTo", "AngleArc", "PlayMetaFile", "PlayEnhMetaFile", "PlayMetaFileRecord", "PlayEnhMetaFileRecord", "GetBitmapBits", "SetBitmapBits", "CreatePatternBrush", "CreateBrushIndirect", "ExtCreatePen", "SetMapMode", "SetWindowOrgEx", "SetViewportOrgEx", "OffsetWindowOrgEx", "OffsetViewportOrgEx", "SetWorldTransform", "ModifyWorldTransform", "SelectClipRgn", "ExtSelectClipRgn", "IntersectClipRect", "ExcludeClipRect", "OffsetClipRgn", "SelectClipPath", "SetMetaRgn", "RestoreDC",
    /* batch 116: RegConnectRegistry of this computer */
    "IsValidDevmodeA", "IsValidDevmodeW", "LoadBitmapA", "LoadBitmapW", "RegConnectRegistryA", "RegConnectRegistryW",
    "SetPixelV", "PolyDraw", "PolyTextOutA", "PolyTextOutW", "ArcTo", "AngleArc", "PlayMetaFile", "PlayEnhMetaFile", "PlayMetaFileRecord", "PlayEnhMetaFileRecord", "GetBitmapBits", "SetBitmapBits", "CreatePatternBrush", "SetMapMode", "SetWindowOrgEx", "SetViewportOrgEx", "OffsetWindowOrgEx", "OffsetViewportOrgEx", "SetWorldTransform", "ModifyWorldTransform", "SelectClipRgn", "ExtSelectClipRgn", "IntersectClipRect", "ExcludeClipRect", "OffsetClipRgn", "SelectClipPath", "SetMetaRgn", "RestoreDC",
    /* batch 153: names without A or W (SHELL32, USER32, AVIFIL32, ... export them for the A form; ReplaceFile is the W form) */
    "DragQueryFile", "ExtractIconEx", "SHBrowseForFolder", "SHFileOperation", "SHGetFileInfo", "SHGetNewLinkInfo", "SHGetPathFromIDList", "ShellExecuteEx", "Shell_NotifyIcon", "BroadcastSystemMessage", "GetAltTabInfo", "GetWindowModuleFileName", "RealGetWindowClass", "lstrcpyn", "ReplaceFile", "PdhOpenQuery", "InstallHinfSection", "AVIBuildFilter", "AVIFileCreateStream", "AVIFileInfo", "AVIFileOpen", "AVISaveV", "AVIStreamInfo", "AVIStreamOpenFromFile", "EditStreamSetInfo", "EditStreamSetName", "GetOpenFileNamePreview", "CreatePropertySheetPage", "ImageList_LoadImage",
    /* batch 154: owner-drawn menus on NT 3.x */
    "SetMenu",
    /* batch 80: WM_PAINT's DC through CallWindowProc on NT 3.x */
    "CallWindowProcW", "CallWindowProcA",
    /* batch 112: RXSETUP.DLL (tools/mkrosdoor.py) */
    "DoesUserHavePrivilege", "IsUserAdmin", "SetupAddInstallSectionToDiskSpaceListA", "SetupAddInstallSectionToDiskSpaceListW",
    "SetupAddSectionToDiskSpaceListA", "SetupAddSectionToDiskSpaceListW", "SetupAddToDiskSpaceListA", "SetupAddToDiskSpaceListW",
    "SetupAddToSourceListA", "SetupAddToSourceListW", "SetupAdjustDiskSpaceListA", "SetupAdjustDiskSpaceListW",
    "SetupBackupErrorA", "SetupBackupErrorW", "SetupCancelTemporarySourceList", "SetupCloseFileQueue",
    "SetupCloseLog", "SetupCommitFileQueue", "SetupCommitFileQueueA", "SetupCommitFileQueueW",
    "SetupConfigureWmiFromInfSectionA", "SetupConfigureWmiFromInfSectionW", "SetupCopyErrorA", "SetupCopyErrorW",
    "SetupCreateDiskSpaceListA", "SetupCreateDiskSpaceListW", "SetupDecompressOrCopyFileA", "SetupDecompressOrCopyFileW",
    "SetupDefaultQueueCallback", "SetupDefaultQueueCallbackA", "SetupDefaultQueueCallbackW", "SetupDeleteErrorA",
    "SetupDeleteErrorW", "SetupDestroyDiskSpaceList", "SetupDiClassGuidsFromNameA", "SetupDiClassGuidsFromNameExA",
    "SetupDiClassGuidsFromNameExW", "SetupDiClassGuidsFromNameW", "SetupDiClassNameFromGuidA", "SetupDiClassNameFromGuidExA",
    "SetupDiClassNameFromGuidExW", "SetupDiClassNameFromGuidW", "SetupDiGetActualSectionToInstallA", "SetupDiGetActualSectionToInstallExA",
    "SetupDiGetActualSectionToInstallExW", "SetupDiGetActualSectionToInstallW", "SetupDiGetClassDescriptionA", "SetupDiGetClassDescriptionExA",
    "SetupDiGetClassDescriptionExW", "SetupDiGetClassDescriptionW", "SetupDiGetINFClassA", "SetupDiGetINFClassW",
    "SetupDiInstallClassA", "SetupDiInstallClassExA", "SetupDiInstallClassExW", "SetupDiInstallClassW",
    "SetupDuplicateDiskSpaceListA", "SetupDuplicateDiskSpaceListW", "SetupFreeSourceListA", "SetupFreeSourceListW",
    "SetupGetBackupInformationA", "SetupGetBackupInformationW", "SetupGetFileCompressionInfoA", "SetupGetFileCompressionInfoExA",
    "SetupGetFileCompressionInfoExW", "SetupGetFileCompressionInfoW", "SetupGetFileQueueCount", "SetupGetFileQueueFlags",
    "SetupGetInfFileListA", "SetupGetInfFileListW", "SetupGetInfInformationA", "SetupGetInfInformationW",
    "SetupGetInfSections", "SetupGetNonInteractiveMode", "SetupGetSourceFileLocationA", "SetupGetSourceFileLocationW",
    "SetupGetSourceFileSizeA", "SetupGetSourceFileSizeW", "SetupGetSourceInfoA", "SetupGetSourceInfoW",
    "SetupGetTargetPathA", "SetupGetTargetPathW", "SetupInitDefaultQueueCallback", "SetupInitDefaultQueueCallbackEx",
    "SetupInitializeFileLogA", "SetupInitializeFileLogW", "SetupInstallFileA", "SetupInstallFileExA",
    "SetupInstallFileExW", "SetupInstallFileW", "SetupInstallFilesFromInfSectionA", "SetupInstallFilesFromInfSectionW",
    "SetupInstallFromInfSectionA", "SetupInstallFromInfSectionW", "SetupInstallServicesFromInfSectionA", "SetupInstallServicesFromInfSectionExA",
    "SetupInstallServicesFromInfSectionExW", "SetupInstallServicesFromInfSectionW", "SetupIterateCabinetA", "SetupIterateCabinetW",
    "SetupLogErrorA", "SetupLogErrorW", "SetupLogFileA", "SetupLogFileW",
    "SetupOpenFileQueue", "SetupOpenLog", "SetupOpenMasterInf", "SetupPrepareQueueForRestoreA",
    "SetupPrepareQueueForRestoreW", "SetupPromptForDiskA", "SetupPromptForDiskW", "SetupQueryDrivesInDiskSpaceListA",
    "SetupQueryDrivesInDiskSpaceListW", "SetupQueryFileLogA", "SetupQueryFileLogW", "SetupQueryInfFileInformationA",
    "SetupQueryInfFileInformationW", "SetupQueryInfOriginalFileInformationA", "SetupQueryInfOriginalFileInformationW", "SetupQueryInfVersionInformationA",
    "SetupQueryInfVersionInformationW", "SetupQuerySourceListA", "SetupQuerySourceListW", "SetupQuerySpaceRequiredOnDriveA",
    "SetupQuerySpaceRequiredOnDriveW", "SetupQueueCopyA", "SetupQueueCopyIndirectA", "SetupQueueCopyIndirectW",
    "SetupQueueCopySectionA", "SetupQueueCopySectionW", "SetupQueueCopyW", "SetupQueueDefaultCopyA",
    "SetupQueueDefaultCopyW", "SetupQueueDeleteA", "SetupQueueDeleteSectionA", "SetupQueueDeleteSectionW",
    "SetupQueueDeleteW", "SetupQueueRenameA", "SetupQueueRenameSectionA", "SetupQueueRenameSectionW",
    "SetupQueueRenameW", "SetupRemoveFileLogEntryA", "SetupRemoveFileLogEntryW", "SetupRemoveFromDiskSpaceListA",
    "SetupRemoveFromDiskSpaceListW", "SetupRemoveFromSourceListA", "SetupRemoveFromSourceListW", "SetupRemoveInstallSectionFromDiskSpaceListA",
    "SetupRemoveInstallSectionFromDiskSpaceListW", "SetupRemoveSectionFromDiskSpaceListA", "SetupRemoveSectionFromDiskSpaceListW", "SetupRenameErrorA",
    "SetupRenameErrorW", "SetupScanFileQueue", "SetupScanFileQueueA", "SetupScanFileQueueW",
    "SetupSetDirectoryIdExA", "SetupSetDirectoryIdExW", "SetupSetFileQueueAlternatePlatformA", "SetupSetFileQueueAlternatePlatformW",
    "SetupSetFileQueueFlags", "SetupSetNonInteractiveMode", "SetupSetPlatformPathOverrideA", "SetupSetPlatformPathOverrideW",
    "SetupSetSourceListA", "SetupSetSourceListW", "SetupTermDefaultQueueCallback", "SetupTerminateFileLog",
    "SetupUninstallNewlyCopiedInfs", "SetupUninstallOEMInfA", "SetupUninstallOEMInfW", "SetupVerifyInfFileA",
    "SetupVerifyInfFileW", "UnicodeToMultiByte", "pSetupAccessRunOnceNodeList", "pSetupAddMiniIconToList",
    "pSetupAddTagToGroupOrderListEntry", "pSetupCaptureAndConvertAnsiArg", "pSetupCenterWindowRelativeToParent", "pSetupConcatenatePaths",
    "pSetupDestroyRunOnceNodeList", "pSetupDoesUserHavePrivilege", "pSetupDuplicateString", "pSetupEnablePrivilege",
    "pSetupFree", "pSetupGuidFromString", "pSetupHandleFailedVerification", "pSetupInstallCatalog",
    "pSetupIsGuidNull", "pSetupIsLocalSystem", "pSetupIsUserAdmin", "pSetupMakeSurePathExists",
    "pSetupMalloc", "pSetupModifyGlobalFlags", "pSetupMultiByteToUnicode", "pSetupOpenAndMapFileForRead",
    "pSetupOutOfMemory", "pSetupQueryMultiSzValueToArray", "pSetupRealloc", "pSetupRegistryDelnode",
    "pSetupRetrieveServiceConfig", "pSetupShouldDeviceBeExcluded", "pSetupStringFromGuid", "pSetupUnicodeToMultiByte",
    "pSetupUnmapAndCloseFile", "pSetupVerifyCatalogFile", "pSetupVerifyQueuedCatalogs", "pSetupWriteLogEntry",
    "pSetupWriteLogError",
    /* end of batch 112 */
    /* batch 188: window properties named by a global atom on NT 3.x */
    "SetPropW", "SetPropA", "GetPropW", "GetPropA", "RemovePropW", "RemovePropA",
    /* batch 189: the clip box of a window that reaches over the edge of the screen, before Vista */
    "GetClipBox",
    /* batch 240: critical sections filled in at compile time, Windows 9x */
    "EnterCriticalSection", "DeleteCriticalSection",
    /* batch 200: waiting on an address, barriers, interrupt times, failing fast */
    "WaitOnAddress", "WakeByAddressSingle", "WakeByAddressAll", "RtlWaitOnAddress", "RtlWakeAddressSingle", "RtlWakeAddressAll", "InitializeSynchronizationBarrier", "EnterSynchronizationBarrier", "DeleteSynchronizationBarrier", "QueryInterruptTime", "QueryInterruptTimePrecise", "QueryUnbiasedInterruptTimePrecise", "RtlQueryUnbiasedInterruptTime", "GetOverlappedResultEx", "CompareObjectHandles", "RaiseFailFastException",
    /* batch 201: the thread pool: pools, groups, I/O objects, ntdll's names */
    "CreateThreadpool", "CloseThreadpool", "SetThreadpoolThreadMaximum", "SetThreadpoolThreadMinimum", "SetThreadpoolStackInformation", "QueryThreadpoolStackInformation", "CreateThreadpoolCleanupGroup", "CloseThreadpoolCleanupGroup", "CloseThreadpoolCleanupGroupMembers", "SetThreadpoolTimerEx", "SetThreadpoolWaitEx", "CreateThreadpoolIo", "StartThreadpoolIo", "CancelThreadpoolIo", "WaitForThreadpoolIoCallbacks", "CloseThreadpoolIo", "BindIoCompletionCallback", "TpAllocPool", "TpReleasePool", "TpSetPoolMaxThreads", "TpSetPoolMinThreads", "TpSetPoolStackInformation", "TpQueryPoolStackInformation", "TpAllocCleanupGroup", "TpReleaseCleanupGroup", "TpReleaseCleanupGroupMembers", "TpAllocWork", "TpPostWork", "TpWaitForWork", "TpReleaseWork", "TpSimpleTryPost", "TpAllocTimer", "TpSetTimer", "TpIsTimerSet", "TpWaitForTimer", "TpReleaseTimer", "TpAllocWait", "TpSetWait", "TpWaitForWait", "TpReleaseWait", "TpAllocIoCompletion", "TpStartAsyncIoOperation", "TpCancelAsyncIoOperation", "TpWaitForIoCompletion", "TpReleaseIoCompletion", "TpCallbackSetEventOnCompletion", "TpCallbackReleaseMutexOnCompletion", "TpCallbackReleaseSemaphoreOnCompletion", "TpCallbackLeaveCriticalSectionOnCompletion", "TpCallbackUnloadDllOnCompletion", "TpCallbackMayRunLong", "TpDisassociateCallback",
    /* batch 202: functions of the kernel a system has but answers otherwise (rexfix.h) */
    "EndPaint", "WaitForMultipleObjects", "WaitForMultipleObjectsEx", "MsgWaitForMultipleObjects",
    /* batch 203: the path functions of Windows 8 (pathcch) */
    "PathAllocCanonicalize", "PathAllocCombine", "PathCchAddBackslash", "PathCchAddBackslashEx", "PathCchAddExtension", "PathCchAppend", "PathCchAppendEx", "PathCchCanonicalize", "PathCchCanonicalizeEx", "PathCchCombine", "PathCchFindExtension", "PathCchIsRoot", "PathCchRemoveBackslash", "PathCchRemoveBackslashEx", "PathCchRemoveExtension", "PathCchRemoveFileSpec", "PathCchRenameExtension", "PathCchStripPrefix", "PathCchStripToRoot", "PathIsUNCEx",
    /* batch 204: the basics of the Windows Runtime: strings, apartments, error objects */
    "WindowsDuplicateString", "WindowsGetStringLen", "WindowsIsStringEmpty", "WindowsStringHasEmbeddedNull", "WindowsConcatString", "WindowsReplaceString", "WindowsSubstring", "WindowsSubstringWithSpecifiedLength", "WindowsTrimStringStart", "WindowsTrimStringEnd", "WindowsPreallocateStringBuffer", "WindowsPromoteStringBuffer", "WindowsDeleteStringBuffer", "WindowsInspectString", "HSTRING_UserSize", "HSTRING_UserMarshal", "HSTRING_UserUnmarshal", "HSTRING_UserFree", "RoRegisterActivationFactories", "RoRevokeActivationFactories", "RoGetApartmentIdentifier", "RoRegisterForApartmentShutdown", "RoUnregisterForApartmentShutdown", "RoGetServerActivatableClasses", "CoIncrementMTAUsage", "CoDecrementMTAUsage", "RoOriginateError", "RoOriginateErrorW", "RoOriginateLanguageException", "RoTransformError", "RoTransformErrorW", "RoCaptureErrorContext", "RoFailFastWithErrorContext", "RoFailFastWithErrorContextInternal2", "RoClearError", "GetRestrictedErrorInfo", "SetRestrictedErrorInfo", "RoGetMatchingRestrictedErrorInfo", "RoReportUnhandledError", "RoReportFailedDelegate", "RoGetErrorReportingFlags", "RoSetErrorReportingFlags", "IsErrorPropagationEnabled", "SetErrorInfo", "CreateErrorInfo",
    /* batch 155: Open and Save dialogs on NT 3.x */
    "GetOpenFileNameW", "GetOpenFileNameA", "GetSaveFileNameW", "GetSaveFileNameA",
    /* batch 156: the Explorer's Open and Save dialogs on NT 3.x */
    "CommDlgExtendedError",
    /* batch 158: dialog units of Windows 95 and plain brushes on NT 3.x */
    "MapDialogRect", "CreateSolidBrush",
    /* batch 261: a true-colour view of displays with few colours */
    "GetDeviceCaps",
    /* batch 261: CreateDIBitmap with colour masks */
    "CreateDIBitmap",
    /* batch 261: EnableScrollBar (src/shim/shimapi80.c) */
    "EnableScrollBar",
    /* batch 190: ICMP echo and TransmitFile */
    "IcmpCreateFile", "IcmpCloseHandle", "IcmpSendEcho", "IcmpSendEcho2", "IcmpSendEcho2Ex", "IcmpParseReplies", "Icmp6CreateFile", "Icmp6SendEcho2", "Icmp6ParseReplies", "TransmitFile",
    /* batch 205: information classes of processes and threads, processors, contexts, monitors' resolution */
    "GetCurrentProcessorNumberEx", "GetProcessGroupAffinity", "GetThreadIdealProcessorEx", "SetThreadIdealProcessorEx", "SetThreadInformation", "GetThreadInformation", "SetProcessInformation", "GetProcessInformation", "GetProcessMitigationPolicy", "SetProcessMitigationPolicy", "SetProcessPriorityBoost", "GetProcessPriorityBoost", "SetThreadPriorityBoost", "GetThreadPriorityBoost", "GetProcessIoCounters", "GetLargePageMinimum", "PrefetchVirtualMemory", "VirtualAllocExNuma", "MapViewOfFileExNuma", "CreateRemoteThreadEx", "GetFirmwareType", "GetTempPath2A", "GetTempPath2W", "WerSetFlags", "WerGetFlags", "GetSystemWow64DirectoryA", "GetSystemWow64DirectoryW", "Wow64DisableWow64FsRedirection", "Wow64RevertWow64FsRedirection", "Wow64EnableWow64FsRedirection", "GetEnabledXStateFeatures", "InitializeContext", "InitializeContext2", "CopyContext", "LocateXStateFeature", "GetXStateFeaturesMask", "SetXStateFeaturesMask", "AppPolicyGetProcessTerminationMethod", "AppPolicyGetThreadInitializationType", "AppPolicyGetShowDeveloperDiagnostic", "AppPolicyGetWindowingModel", "AppPolicyGetLifecycleManagement", "AppPolicyGetMediaFoundationCodecLoading", "AppPolicyGetClrCompat", "AppPolicyGetCreateFileAccess", "GetSystemCpuSetInformation", "GetProcessDefaultCpuSets", "GetThreadSelectedCpuSets", "SetProcessDefaultCpuSets", "SetThreadSelectedCpuSets", "IsTouchWindow", "UpdateLayeredWindowIndirect", "GetAwarenessFromDpiAwarenessContext", "GetDpiForMonitor", "SetProcessDpiAwareness", "GetProcessDpiAwareness", "GetScaleFactorForMonitor", "GetScaleFactorForDevice", "GetDpiForShellUIComponent", "GetFeatureEnabledState", "GetFeatureVariant", "RecordFeatureUsage", "RecordFeatureError", "SubscribeFeatureStateChangeNotification", "UnsubscribeFeatureStateChangeNotification", "ProcessPrng",
    /* batch 206: native file, key and token functions as Windows 7 and later have them; NTDLL of Windows 95 / 98 */
    "NtCreateFile", "NtOpenFile", "NtDeleteFile", "NtCreateNamedPipeFile", "NtQueryAttributesFile", "NtQueryFullAttributesFile", "NtOpenKeyEx", "RtlFormatCurrentUserKeyPath", "NtQueryValueKey", "NtSetValueKey", "NtQueryKey", "NtClose", "NtReadFile", "NtDuplicateObject", "NtQuerySystemTime", "NtDelayExecution", "NtOpenProcessTokenEx", "NtOpenThreadTokenEx", "NtPowerInformation", "NtQueryTimerResolution", "NtSetTimerResolution", "RtlDowncaseUnicodeChar", "RtlDowncaseUnicodeString", "RtlDosPathNameToNtPathName_U_WithStatus", "RtlGetNtVersionNumbers", "RtlVerifyVersionInfo", "RtlNtStatusToDosErrorNoTeb", "RtlGetCurrentPeb", "RtlGetDeviceFamilyInfoEnum", "RtlIsMultiSessionSku", "RtlTryEnterCriticalSection", "RtlInitializeConditionVariable", "RtlWakeConditionVariable", "RtlWakeAllConditionVariable", "RtlSleepConditionVariableCS", "RtlSleepConditionVariableSRW", "RtlAddAccessAllowedAceEx", "RtlAddAccessDeniedAceEx", "IsApiSetImplemented", "ApiSetQueryApiSetPresence",
    /* batch 207: files by handle: all classes of information, opening again, by number, streams, hard links */
    "GetFileInformationByHandleEx", "SetFileInformationByHandle", "CreateFile2", "ReOpenFile", "OpenFileById", "FindFirstStreamW", "FindNextStreamW", "FindFirstFileNameW", "FindNextFileNameW", "CreateHardLinkA", "CreateHardLinkW",
    /* batch 208: functions that only answered a constant: fibre-local storage with callbacks, affinity, thread names, power settings, DWM without composition ... */
    "FlsAlloc", "FlsFree", "FlsGetValue", "FlsSetValue", "IsDebuggerPresent", "GetProcessAffinityMask", "SetProcessAffinityMask", "HeapLock", "HeapUnlock", "HeapValidate", "HeapSetInformation", "SetProcessDEPPolicy", "GetProcessDEPPolicy", "GetSystemTimeAdjustment", "SetThreadDescription", "GetThreadDescription", "WerRegisterRuntimeExceptionModule", "WerUnregisterRuntimeExceptionModule", "RegisterApplicationRestart", "UnregisterApplicationRestart", "RegisterApplicationRecoveryCallback", "GetSystemDefaultUILanguage", "GetUserDefaultUILanguage", "MonitorFromPoint", "MonitorFromRect", "MonitorFromWindow", "CloseTouchInputHandle", "CloseGestureInfoHandle", "UnregisterTouchWindow", "RegisterPowerSettingNotification", "UnregisterPowerSettingNotification", "PowerSettingRegisterNotification", "PowerSettingUnregisterNotification", "PowerRegisterSuspendResumeNotification", "PowerUnregisterSuspendResumeNotification", "RegisterSuspendResumeNotification", "UnregisterSuspendResumeNotification", "DwmSetWindowAttribute", "DwmGetWindowAttribute", "DwmExtendFrameIntoClientArea", "DwmEnableBlurBehindWindow", "DwmFlush", "DwmEnableMMCSS", "DwmGetCompositionTimingInfo", "DwmInvalidateIconicBitmaps", "DwmSetIconicThumbnail", "DwmSetIconicLivePreviewBitmap", "DwmEnableComposition", "DwmRegisterThumbnail", "DwmUnregisterThumbnail", "DwmUpdateThumbnailProperties", "DwmQueryThumbnailSourceSize", "DwmGetTransportAttributes", "DwmModifyPreviousDxFrameDuration", "DwmSetDxFrameDuration", "DwmSetPresentParameters", "DwmIsCompositionEnabled", "DwmGetColorizationColor", "GetThemeSysFont", "GetThemeSysBool", "GetThemeSysInt", "SetCurrentProcessExplicitAppUserModelID", "GetCurrentProcessExplicitAppUserModelID", "SHQueryUserNotificationState",
    /* batch 208:  */
    "HeapCompact",
    /* batch 262: the shell's namespace for NT 3.x */
    "SHBindToObject", "SHGetDataFromIDListA", "SHGetDataFromIDListW", "SHGetRealIDL",
    /* batch 209: C functions MSVCRT.DLL and NTDLL.DLL got after Visual C++ 6 */
    "strnlen", "strcpy_s", "strcat_s", "strncpy_s", "strncat_s", "strtok_s", "_strset_s", "_strnset_s", "wcsnlen", "wcscpy_s", "wcscat_s", "wcsncpy_s", "wcsncat_s", "wcstok_s", "_wcsset_s", "_wcsnset_s", "_strlwr_s", "_strupr_s", "_wcslwr_s", "_wcsupr_s", "vsprintf_s", "sprintf_s", "_vsnprintf_s", "_snprintf_s", "_scprintf", "_vscprintf", "vswprintf_s", "swprintf_s", "_vsnwprintf_s", "_snwprintf_s", "_scwprintf", "_vscwprintf", "vfprintf_s", "fprintf_s", "vprintf_s", "printf_s", "vfwprintf_s", "fwprintf_s", "vwprintf_s", "wprintf_s", "sscanf_s", "swscanf_s", "_itoa_s", "_ltoa_s", "_ultoa_s", "_i64toa_s", "_ui64toa_s", "_itow_s", "_ltow_s", "_ultow_s", "_i64tow_s", "_ui64tow_s", "_strtoi64", "_strtoui64", "_wcstoi64", "_wcstoui64", "_splitpath_s", "_makepath_s", "_wsplitpath_s", "_wmakepath_s", "fopen_s", "freopen_s", "_sopen_s", "_wfopen_s", "_wfreopen_s", "_wsopen_s", "getenv_s", "_dupenv_s", "_wgetenv_s", "_wdupenv_s", "memcpy_s", "memmove_s", "_chsize_s", "wcstombs_s", "mbstowcs_s", "wctomb_s", "___mb_cur_max_func", "qsort_s", "bsearch_s", "_initterm_e", "_get_errno", "_set_errno", "_get_doserrno", "rand_s", "_controlfp_s", "_configthreadlocale", "_aligned_offset_malloc", "_aligned_malloc", "_aligned_free", "_aligned_msize", "_aligned_offset_realloc", "_aligned_realloc", "_aligned_recalloc", "_time64", "_gmtime64_s", "_gmtime64", "_localtime64_s", "_localtime64", "_mktime64", "_mkgmtime64", "_difftime64", "_ftime64", "_ftime64_s", "_wstat64", "_stat64", "_fstat64", "_futime64", "_utime64", "_wutime64", "_wfindfirst64", "_wfindnext64", "_getwch", "_getwche", "_putwch", "_cputws", "_except_handler4_common", "__CxxFrameHandler3", "_ftol2", "_ftol2_sse", "??_U@YAPAXI@Z", "??_V@YAXPAX@Z",
    /* batch 210: the C functions of NTDLL.DLL */
    "_CIcos", "_CIlog", "_CIpow", "_CIsin", "_CIsqrt", "__isascii", "__iscsym", "__iscsymf", "__toascii", "_atoi64", "_errno", "_ftol", "_i64toa", "_i64tow", "_itoa", "_itow", "_lfind", "_ltoa", "_ltow", "_memccpy", "_memicmp", "_setjmp", "_snprintf", "_snscanf_s", "_snwprintf", "_snwscanf_s", "_splitpath", "_strcmpi", "_stricmp", "_strlwr", "_strnicmp", "_strupr", "_swprintf", "_tolower", "_toupper", "_ui64toa", "_ui64tow", "_ultoa", "_ultow", "_vsnprintf", "_vsnwprintf", "_vswprintf", "_wcsicmp", "_wcslwr", "_wcsnicmp", "_wcsupr", "_wtoi", "_wtoi64", "_wtol", "abs", "atan", "atan2", "atoi", "atol", "bsearch", "ceil", "cos", "fabs", "floor", "isalnum", "isalpha", "iscntrl", "isdigit", "isgraph", "islower", "isprint", "ispunct", "isspace", "isupper", "iswalnum", "iswalpha", "iswascii", "iswctype", "iswdigit", "iswgraph", "iswlower", "iswprint", "iswspace", "iswxdigit", "isxdigit", "labs", "log", "longjmp", "mbstowcs", "memchr", "memcmp", "memcpy", "memmove", "memset", "pow", "qsort", "sin", "sprintf", "sqrt", "sscanf", "strcat", "strchr", "strcmp", "strcpy", "strcspn", "strlen", "strncat", "strncmp", "strncpy", "strpbrk", "strrchr", "strspn", "strstr", "strtol", "strtoul", "swprintf", "tan", "tolower", "toupper", "towlower", "towupper", "vsprintf", "wcscat", "wcschr", "wcscmp", "wcscpy", "wcscspn", "wcslen", "wcsncat", "wcsncmp", "wcsncpy", "wcspbrk", "wcsrchr", "wcsspn", "wcsstr", "wcstok", "wcstol", "wcstombs", "wcstoul",
    /* batch 211: registry, security and package functions */
    "RegLoadMUIStringA", "RegLoadMUIStringW", "RegCopyTreeA", "RegCopyTreeW", "RegRenameKey", "RegConnectRegistryExA", "RegConnectRegistryExW", "RegOpenCurrentUser", "RegOpenUserClassesRoot", "RegDisableReflectionKey", "RegEnableReflectionKey", "RegQueryReflectionKey", "InitiateShutdownA", "InitiateShutdownW", "InitiateSystemShutdownExA", "InitiateSystemShutdownExW", "IsWellKnownSid", "EqualDomainSid", "AddMandatoryAce", "BuildSecurityDescriptorA", "BuildSecurityDescriptorW", "GetEffectiveRightsFromAclA", "GetEffectiveRightsFromAclW", "GetAuditedPermissionsFromAclA", "GetAuditedPermissionsFromAclW", "EventActivityIdControl", "EventWriteEx", "EventWriteString", "QueryServiceConfig2A", "QueryServiceConfig2W", "EnumServicesStatusExA", "EnumServicesStatusExW", "LogonUserExW", "LoadPackagedLibrary", "GetCurrentPackageInfo", "GetCurrentPackagePath", "GetPackagePathByFullName", "GetStagedPackagePathByFullName", "GetPackagesByPackageFamily", "FindPackagesByPackageFamily", "OpenPackageInfoByFullName", "ClosePackageInfo", "GetPackageInfo", "GetPackagePath", "GetPackageId", "GetApplicationUserModelId", "PackageFamilyNameFromFullName", "PackageIdFromFullName", "GetSystemWindowsDirectoryA", "GetConsoleProcessList", "SetSearchPathMode",
    /* batch 212: atoms as later Windows answers */
    "AddAtomA", "AddAtomW", "FindAtomA", "FindAtomW", "GlobalAddAtomA", "GlobalAddAtomW", "GlobalFindAtomA", "GlobalFindAtomW", "GetAtomNameA", "GetAtomNameW", "GlobalGetAtomNameA", "GlobalGetAtomNameW",
    /* batch 156: the Explorer's Open and Save dialogs on NT 3.x */
    "CommDlgExtendedError",
    /* batch 213: volumes by name */
    "GetVolumeNameForVolumeMountPointA", "GetVolumePathNameA", "GetVolumePathNamesForVolumeNameA", "FindFirstVolumeA", "FindNextVolumeA", "FindFirstVolumeMountPointA", "FindFirstVolumeMountPointW", "FindNextVolumeMountPointA", "FindNextVolumeMountPointW", "FindVolumeMountPointClose", "SetVolumeMountPointA", "SetVolumeMountPointW", "DeleteVolumeMountPointA", "DeleteVolumeMountPointW", "GetDiskSpaceInformationA", "GetDiskSpaceInformationW", "QueryDosDeviceA", "QueryDosDeviceW", "DefineDosDeviceA", "DefineDosDeviceW", "GetVolumeInformationA", "GetDriveTypeA",
    /* batch 214: time zones, clocks, environment */
    "SystemTimeToTzSpecificLocalTimeEx", "TzSpecificLocalTimeToSystemTimeEx", "SetDynamicTimeZoneInformation", "EnumDynamicTimeZoneInformation", "GetDynamicTimeZoneInformationEffectiveYears", "FileTimeToSystemTime", "QueryIdleProcessorCycleTime", "QueryIdleProcessorCycleTimeEx", "ExpandEnvironmentStringsA", "ExpandEnvironmentStringsW", "SetEnvironmentStringsA", "SetEnvironmentStringsW", "RtlQueryDynamicTimeZoneInformation", "RtlSetDynamicTimeZoneInformation",
    /* batch 215: DLLs of later systems: what can be computed, no such device or service for the rest */
    "AuthzAccessCheck", "AuthzFreeContext", "AuthzFreeHandle", "AuthzFreeResourceManager", "AuthzGetInformationFromContext", "AuthzInitializeContextFromSid", "AuthzInitializeContextFromToken", "AuthzInitializeResourceManager", "BluetoothEnableDiscovery", "BluetoothEnableIncomingConnections", "BluetoothFindDeviceClose", "BluetoothFindFirstDevice", "BluetoothFindFirstRadio", "BluetoothFindNextDevice", "BluetoothFindNextRadio", "BluetoothFindRadioClose", "BluetoothGetDeviceInfo", "BluetoothGetRadioInfo", "BluetoothIsConnectable", "BluetoothIsDiscoverable", "BluetoothIsVersionAvailable", "BluetoothRemoveDevice", "BluetoothSdpGetAttributeValue", "BluetoothSdpGetContainerElementData", "BluetoothSelectDevices", "BluetoothSelectDevicesFree", "CM_Get_Device_Interface_PropertyW", "CM_MapCrToWin32Err", "CM_Register_Notification", "CM_Unregister_Notification", "CapabilitiesRequestAndCapabilitiesReply", "CreateFontPackage", "CreateVssBackupComponentsInternal", "D2D1ComputeMaximumScaleFactor", "D2D1ConvertColorSpace", "D2D1CreateDevice", "D2D1CreateDeviceContext", "D2D1CreateFactory", "D2D1InvertMatrix", "D2D1IsMatrixInvertible", "D2D1MakeRotateMatrix", "D2D1MakeSkewMatrix", "D2D1SinCos", "D2D1Tan", "D2D1Vec3Length", "D3D12CreateDevice", "D3D12CreateRootSignatureDeserializer", "D3D12CreateVersionedRootSignatureDeserializer", "D3D12EnableExperimentalFeatures", "D3D12GetDebugInterface", "D3D12GetInterface", "D3D12SerializeRootSignature", "D3D12SerializeVersionedRootSignature", "DCompositionCreateDevice", "DCompositionCreateDevice2", "DCompositionCreateDevice3", "DCompositionCreateSurfaceHandle", "DXVA2CreateDirect3DDeviceManager9", "DXVA2CreateVideoService", "DXVAHD_CreateDevice", "DebugConnect", "DebugConnectWide", "DebugCreate", "DegaussMonitor", "DestroyPhysicalMonitor", "DestroyPhysicalMonitors", "DevCloseObjectQuery", "DevCreateObjectQuery", "DiInstallDriverA", "DiInstallDriverW", "EvtArchiveExportedLog", "EvtCancel", "EvtClearLog", "EvtClose", "EvtExportLog", "EvtNext", "EvtOpenChannelConfig", "EvtOpenChannelEnum", "EvtOpenLog", "EvtOpenPublisherEnum", "EvtOpenPublisherMetadata", "EvtOpenSession", "EvtQuery", "EvtSubscribe", "FilterConnectCommunicationPort", "FilterGetMessage", "FilterLoad", "FilterReplyMessage", "FilterSendMessage", "FilterUnload", "GetCapabilitiesStringLength", "GetMonitorBrightness", "GetMonitorCapabilities", "GetMonitorColorTemperature", "GetMonitorContrast", "GetMonitorDisplayAreaPosition", "GetMonitorDisplayAreaSize", "GetMonitorRedGreenOrBlueDrive", "GetMonitorRedGreenOrBlueGain", "GetMonitorTechnologyType", "GetNumberOfPhysicalMonitorsFromHMONITOR", "GetPhysicalMonitorsFromHMONITOR", "GetTimingReport", "GetVCPFeatureAndVCPFeatureReply", "KsCreatePin", "MFCreateDXSurfaceBuffer", "MFCreateVideoSampleFromSurface", "MFGetStrideForBitmapInfoHeader", "MFPCreateMediaPlayer", "MergeFontPackage", "MetaDataGetDispenser", "RestoreMonitorFactoryColorDefaults", "RestoreMonitorFactoryDefaults", "RmCancelCurrentTask", "RmEndSession", "RmGetList", "RmJoinSession", "RmRegisterResources", "RmRestart", "RmShutdown", "RmStartSession", "RoIsApiContractMajorVersionPresent", "RoIsApiContractPresent", "SCardReleaseStartedEvent", "SaveCurrentMonitorSettings", "SaveCurrentSettings", "SetMonitorBrightness", "SetMonitorColorTemperature", "SetMonitorContrast", "SetMonitorDisplayAreaPosition", "SetMonitorDisplayAreaSize", "SetMonitorRedGreenOrBlueDrive", "SetMonitorRedGreenOrBlueGain", "SetVCPFeature", "SwDeviceClose", "SwDeviceCreate", "Tbsi_Context_Create", "Tbsi_GetDeviceInfo", "Tbsi_Get_TCG_Log", "Tbsip_Cancel_Commands", "Tbsip_Context_Close", "Tbsip_Submit_Command", "TdhGetEventInformation", "TdhGetPropertySize", "UpdateDriverForPlugAndPlayDevicesA", "UpdateDriverForPlugAndPlayDevicesW", "Windowing_DllGetActivationFactory", "WlanAllocateMemory", "WlanFreeMemory", "capCreateCaptureWindowA", "capCreateCaptureWindowW", "capGetDriverDescriptionA", "capGetDriverDescriptionW", "g_rgSCardRawPci", "g_rgSCardT0Pci", "g_rgSCardT1Pci",
    /* batch 216: questions to the system newer than NT 3.x: classes, heaps, console font */
    "NtQuerySystemInformationEx", "HeapSummary", "RtlWalkHeap", "FoldStringA", "GetCurrentConsoleFontEx", "SetCurrentConsoleFontEx",
    /* batch 217: asynchronous procedure calls before NT 4.0 */
    "QueueUserAPC2", "SleepEx", "WaitForSingleObjectEx", "NtDelayExecution", "NtWaitForSingleObject", "NtWaitForMultipleObjects", "NtTestAlert", "GetOverlappedResult",
    /* batch 218: copying and moving files with progress; the languages of a file */
    "CopyFileExA", "MoveFileWithProgressA", "GetFileMUIInfo",
    /* batch 219: long and short path names, the current folder */
    "GetCurrentDirectoryA", "GetCurrentDirectoryW",
    /* batch 221: environment variables that are missing or empty on Windows NT 3.x */
    "GetEnvironmentVariableA", "GetEnvironmentVariableW", "SetEnvironmentVariableA", "SetEnvironmentVariableW",
    /* batch 222: access rights to processes and threads that came with Windows Vista */
    "NtOpenProcess", "DuplicateHandle", "DebugActiveProcess",
    /* batch 223: what today's Chromium browsers are bound to and nobody had */
    "CreateDXGIFactory2", "CreateFileMapping2", "CreateFileMappingFromApp", "CreateFileMappingNumaA", "CreateFileMappingNumaW", "CreateSyntheticPointerDevice", "DXGIGetDebugInterface1", "DefRawInputProc", "DestroySyntheticPointerDevice", "DisableProcessWindowsGhosting", "DsRoleFreeMemory", "DsRoleGetPrimaryDomainInformation", "EnableMouseInPointer", "EnterCriticalPolicySection", "GetCurrentInputMessageSource", "GetPointerCursorId", "GetPointerDevice", "GetPointerDeviceCursors", "GetPointerDeviceProperties", "GetPointerDeviceRects", "GetPointerDevices", "GetPointerFrameInfo", "GetPointerFrameInfoHistory", "GetPointerFramePenInfo", "GetPointerFramePenInfoHistory", "GetPointerFrameTouchInfo", "GetPointerFrameTouchInfoHistory", "GetPointerInfo", "GetPointerInfoHistory", "GetPointerInputTransform", "GetPointerPenInfo", "GetPointerPenInfoHistory", "GetPointerTouchInfo", "GetPointerTouchInfoHistory", "GetPointerType", "GetWindowDisplayAffinity", "I_RpcOpenClientProcess", "InitPropVariantFromStringVector", "InitializeTouchInjection", "InjectSyntheticPointerInput", "InjectTouchInput", "IsEnclaveTypeSupported", "IsMouseInPointerEnabled", "IsWindowArranged", "LeaveCriticalPolicySection", "MapViewOfFileFromApp", "MessageBoxTimeoutA", "MessageBoxTimeoutW", "NetFreeAadJoinInformation", "NetGetAadJoinInformation", "OpenFileMappingFromApp", "PowerGetActiveScheme", "PowerReadACValue", "PowerReadDCValue", "PowerReadFriendlyName", "PowerRegisterForEffectivePowerModeNotifications", "PowerUnregisterFromEffectivePowerModeNotifications", "PropVariantToStringWithDefault", "PropVariantToStringVectorAlloc", "RegisterGPNotification", "RegisterPointerDeviceNotifications", "RegisterTouchHitTestingWindow", "SetWindowCompositionAttribute", "SetWindowDisplayAffinity", "SkipPointerFrameMessages", "UiaClientsAreListening", "UiaDisconnectAllProviders", "UiaDisconnectProvider", "UiaRaiseAsyncContentLoadedEvent", "UiaRaiseChangesEvent", "UiaRaiseNotificationEvent", "UiaRaiseTextEditTextChangedEvent", "UnregisterGPNotification", "VirtualAllocFromApp", "VirtualProtectFromApp",
    /* batch 224: told when a DLL comes or goes */
    "LdrRegisterDllNotification", "LdrUnregisterDllNotification", "RexDllsChanged",
    /* batch 283: the mixer, on the volumes of the devices (NT 3.1) */
    "mixerGetNumDevs", "mixerGetDevCapsW", "mixerGetDevCapsA", "mixerOpen", "mixerClose", "mixerGetID", "mixerMessage", "mixerGetLineInfoW", "mixerGetLineInfoA", "mixerGetLineControlsW", "mixerGetLineControlsA", "mixerGetControlDetailsW", "mixerGetControlDetailsA", "mixerSetControlDetails",
    /* batch 284: the frame of a dialog, asked for by its style only (NT 3.x) */
    "AdjustWindowRect", "AdjustWindowRectEx",
    /* batch 285: MIDI streams (NT 3.1, 3.5) */
    "midiStreamOpen", "midiStreamClose", "midiStreamOut", "midiStreamRestart", "midiStreamPause", "midiStreamStop", "midiStreamPosition", "midiStreamProperty", "midiOutReset", "midiOutClose",
    /* batch 225: a console's colours, its popups and its program's name */
    "GetConsoleScreenBufferInfoEx", "SetConsoleScreenBufferInfoEx", "GetConsoleInputExeNameA", "GetConsoleInputExeNameW", "SetConsoleInputExeNameA", "SetConsoleInputExeNameW",
    /* batch 226: the folders a program's DLLs come from */
    "GetDllDirectoryA", "LdrAddDllDirectory", "LdrRemoveDllDirectory", "LdrSetDefaultDllDirectories", "LdrSetDllDirectory", "LdrGetDllDirectory", "RexDllDirs",
    /* batch 242: HeapFree of nothing and NTDLL functions on Windows 9x */
    "HeapFree", "RtlInitString", "RtlCompareString", "RtlEqualString", "RtlLengthSid", "NtQuerySystemTime", "NtClose", "NtWaitForSingleObject", "NtDelayExecution", "NtCreateSection", "NtReadFile", "NtWriteFile", "NtFsControlFile", "NtCancelIoFile", "RtlInitializeResource", "RtlDeleteResource", "RtlAcquireResourceExclusive", "RtlAcquireResourceShared", "RtlReleaseResource",
    /* batch 471: the protected storage */
    "PStoreCreateInstance", "PStoreEnumProviders",
    /* batch 173: the Restart Manager */
    "RmStartSession", "RmJoinSession", "RmEndSession", "RmRegisterResources", "RmGetList", "RmShutdown", "RmRestart", "RmCancelCurrentTask", "RmAddFilter", "RmRemoveFilter", "RmGetFilterList",
    /* batch 172: which files of a product patches bring */
    "MsiGetPatchFileListW", "MsiGetPatchFileListA",
    /* batch 174: what the print spooler answers when it fails, Windows NT 3.x */
    "EnumPrinterDriversW", "EnumPrinterDriversA", "EnumPrintersW", "EnumPrintersA", "EnumPortsW", "EnumPortsA", "EnumMonitorsW", "EnumMonitorsA", "EnumPrintProcessorsW", "EnumPrintProcessorsA", "EnumFormsW", "EnumFormsA", "GetPrinterW", "GetPrinterA", "GetPrinterDriverW", "GetPrinterDriverA", "GetPrinterDriverDirectoryW", "GetPrinterDriverDirectoryA", "GetPrintProcessorDirectoryW", "GetPrintProcessorDirectoryA",
    /* batch 191: this computer's part in a domain */
    "DsRoleGetPrimaryDomainInformation", "DsRoleFreeMemory", "NetGetAadJoinInformation", "NetFreeAadJoinInformation",
    /* batch 193: what the Chromium family still lacked */
    "FreeAddrInfoExW", "GetAddrInfoExW", "GetAddrInfoExCancel", "InitPropVariantFromStringVector", "IsWindowArranged", "UiaDisconnectProvider", "EnterCriticalPolicySection", "LeaveCriticalPolicySection",
    "EvtQuery", "EvtCreateRenderContext", "EvtNext", "EvtRender", "EvtClose", "NdfCreateWebIncident", "NdfExecuteDiagnosis", "NdfCloseIncident",
    "Tbsi_GetDeviceInfo", "Tbsi_Context_Create", "Tbsip_Context_Close", "Tbsip_Submit_Command", "PowerGetActiveScheme", "PowerReadACValue", "PowerReadDCValue", "D3D12CreateDevice",
    "DCompositionCreateDevice", "DCompositionCreateDevice2", "DCompositionCreateSurfaceHandle", "WinUsb_Initialize", "WinUsb_Free", "WinUsb_GetAssociatedInterface", "WinUsb_GetOverlappedResult", "WinUsb_ReadPipe",
    "WinUsb_WritePipe", "WinUsb_ResetPipe", "WinUsb_SetCurrentAlternateSetting", "WinUsb_ControlTransfer", "BluetoothFindFirstRadio", "BluetoothFindRadioClose", "BluetoothFindFirstDevice", "BluetoothFindNextDevice",
    "BluetoothFindDeviceClose", "BluetoothGetRadioInfo", "BluetoothIsConnectable", "BluetoothEnableDiscovery", "BluetoothEnableIncomingConnections", "BluetoothSdpGetElementData", "BluetoothSdpGetContainerElementData", "BluetoothSdpGetAttributeValue",
    "JetCreateInstanceW", "JetSetSystemParameterW", "JetInit", "JetTerm", "JetBeginSessionW", "JetAttachDatabase2W", "JetOpenDatabaseW", "JetOpenTableW",
    "JetCloseTable", "JetGetTableColumnInfoW", "JetMove", "JetRetrieveColumn",
    /* batch 194: named pipes with an integrity label, local clients only, first instance */
    "CreateNamedPipeW",
    /* batch 193: DirectWrite bound at load time */
    "DWriteCreateFactory",
    /* batch 195: the list of unloaded DLLs */
    "RtlGetUnloadEventTrace", "RtlGetUnloadEventTraceEx",
    /* batch 196: watching a registry key without a thread to it (Windows 8) */
    "RegNotifyChangeKeyValue",
    /* batch 158: the later flags of SetWindowPos */
    "SetWindowPos", "DeferWindowPos",
    /* batch 214: time zones */
    "RexTimeZones",
    /* batch 227: modules: GetModuleHandleEx, GetModuleFileName, the loader's names, API sets */
    "GetModuleFileNameA", "GetModuleFileNameW", "LdrGetDllHandle", "LdrGetDllHandleEx", "LdrGetDllFullName", "LdrAddRefDll", "ApiSetQueryApiSetPresenceEx",
    /* batch 244: NTDLL on the systems based on DOS */
    "LdrGetProcedureAddress", "LdrLoadDll", "LdrUnloadDll", "NtAccessCheck", "NtAdjustPrivilegesToken", "NtAllocateLocallyUniqueId", "NtAllocateVirtualMemory", "NtClearEvent", "NtCreateEvent", "NtCreateMutant", "NtCreateSemaphore", "NtDeleteValueKey", "NtDuplicateToken", "NtEnumerateKey", "NtEnumerateValueKey", "NtFlushBuffersFile", "NtFlushInstructionCache", "NtFlushKey", "NtFreeVirtualMemory", "NtGetContextThread", "NtGetTickCount", "NtLockFile", "NtLockVirtualMemory", "NtOpenEvent", "NtOpenMutant", "NtOpenProcessToken", "NtOpenSection", "NtOpenSemaphore", "NtOpenThreadToken", "NtPrivilegeCheck", "NtProtectVirtualMemory", "NtPulseEvent", "NtQueryEaFile", "NtQueryInformationToken", "NtQuerySecurityObject", "NtReleaseMutant", "NtReleaseSemaphore", "NtResetEvent", "NtSetContextThread", "NtSetEaFile", "NtSetEvent", "NtSetInformationThread", "NtSetInformationToken", "NtSetSecurityObject", "NtTerminateProcess", "NtTerminateThread", "NtUnlockFile", "NtUnlockVirtualMemory", "NtWriteVirtualMemory", "RtlAbsoluteToSelfRelativeSD", "RtlAcquirePebLock", "RtlAddAccessAllowedAce", "RtlAddAccessDeniedAce", "RtlAdjustPrivilege", "RtlAllocateAndInitializeSid", "RtlAnsiStringToUnicodeSize", "RtlAppendAsciizToString", "RtlAppendStringToString", "RtlAppendUnicodeStringToString", "RtlAppendUnicodeToString", "RtlAreAllAccessesGranted", "RtlAreAnyAccessesGranted", "RtlCharToInteger", "RtlClearAllBits", "RtlClearBits", "RtlCompareMemoryUlong", "RtlConvertSidToUnicodeString", "RtlCopyLuid", "RtlCopySid", "RtlCopyString", "RtlCopyUnicodeString", "RtlCreateAcl", "RtlCreateSecurityDescriptor", "RtlCreateUnicodeString", "RtlCreateUserThread", "RtlDeleteAce", "RtlDetermineDosPathNameType_U", "RtlDoesFileExists_U", "RtlDosPathNameToNtPathName_U", "RtlEqualLuid", "RtlEqualPrefixSid", "RtlEqualSid", "RtlEraseUnicodeString", "RtlExpandEnvironmentStrings", "RtlExpandEnvironmentStrings_U", "RtlFillMemory", "RtlFillMemoryUlong", "RtlFindClearBits", "RtlFindClearBitsAndSet", "RtlFindSetBits", "RtlFindSetBitsAndClear", "RtlFirstFreeAce", "RtlFreeAnsiString", "RtlFreeOemString", "RtlFreeSid", "RtlGetAce", "RtlGetControlSecurityDescriptor", "RtlGetCurrentDirectory_U", "RtlGetDaclSecurityDescriptor", "RtlGetFullPathName_U", "RtlGetGroupSecurityDescriptor", "RtlGetNtGlobalFlags", "RtlGetNtProductType", "RtlGetOwnerSecurityDescriptor", "RtlGetSaclSecurityDescriptor", "RtlIdentifierAuthoritySid", "RtlInitializeSid", "RtlIntegerToChar", "RtlLengthRequiredSid", "RtlLengthSecurityDescriptor", "RtlLocalTimeToSystemTime", "RtlMakeSelfRelativeSD", "RtlMapGenericMask", "RtlMoveMemory", "RtlMultiByteToUnicodeSize", "RtlNumberOfClearBits", "RtlNumberOfSetBits", "RtlOemStringToUnicodeSize", "RtlOemStringToUnicodeString", "RtlOemToUnicodeN", "RtlPcToFileHeader", "RtlPrefixString", "RtlPrefixUnicodeString", "RtlQueryEnvironmentVariable_U", "RtlQueryInformationAcl", "RtlRaiseStatus", "RtlRandom", "RtlReleasePebLock", "RtlSetAllBits", "RtlSetCurrentDirectory_U", "RtlSetDaclSecurityDescriptor", "RtlSetEnvironmentVariable", "RtlSetGroupSecurityDescriptor", "RtlSetOwnerSecurityDescriptor", "RtlSetSaclSecurityDescriptor", "RtlSubAuthorityCountSid", "RtlSubAuthoritySid", "RtlSystemTimeToLocalTime", "RtlTimeFieldsToTime", "RtlTimeToTimeFields", "RtlUnicodeStringToAnsiSize", "RtlUnicodeStringToOemSize", "RtlUnicodeStringToOemString", "RtlUnicodeToOemN", "RtlUniform", "RtlUpcaseUnicodeChar", "RtlUpcaseUnicodeString", "RtlUpcaseUnicodeStringToAnsiString", "RtlUpcaseUnicodeStringToOemString", "RtlUpcaseUnicodeToMultiByteN", "RtlUpcaseUnicodeToOemN", "RtlUpperChar", "RtlUpperString", "RtlValidAcl", "RtlValidSecurityDescriptor", "RtlValidSid", "RtlZeroMemory",
    /* batch 300: thread local storage: index 0 of a system DLL */
    "TlsAlloc", "TlsSetValue",
    "HICON_UserSize", "HICON_UserMarshal", "HICON_UserUnmarshal", "HICON_UserFree", "HDC_UserSize", "HDC_UserMarshal", "HDC_UserUnmarshal",
    "HDC_UserFree", "HRGN_UserSize", "HRGN_UserMarshal", "HRGN_UserUnmarshal", "HRGN_UserFree", "HFONT_UserSize", "HFONT_UserMarshal",
    "HFONT_UserUnmarshal", "HFONT_UserFree", "HMONITOR_UserSize", "HMONITOR_UserMarshal", "HMONITOR_UserUnmarshal", "HMONITOR_UserFree",
    "HWND_UserSize", "HWND_UserMarshal", "HWND_UserUnmarshal", "HWND_UserFree", "HMENU_UserSize", "HMENU_UserMarshal", "HMENU_UserUnmarshal",
    "HMENU_UserFree", "HACCEL_UserSize", "HACCEL_UserMarshal", "HACCEL_UserUnmarshal", "HACCEL_UserFree", "HBRUSH_UserSize", "HBRUSH_UserMarshal",
    "HBRUSH_UserUnmarshal", "HBRUSH_UserFree", "I_RpcExceptionFilter",
    /* batch 229: vectored exception handlers, NTDLL's later functions */
    "NtSecureConnectPort", "ZwSecureConnectPort", "AddVectoredContinueHandler", "RemoveVectoredContinueHandler", "RtlAddVectoredExceptionHandler", "RtlRemoveVectoredExceptionHandler", "RtlAddVectoredContinueHandler", "RtlRemoveVectoredContinueHandler", "InterlockedPushListSList", "InterlockedPushListSListEx", "RtlInterlockedPushListSList", "RtlInterlockedPushListSListEx", "InterlockedCompareExchange64", "DebugBreakProcess", "GetThreadErrorMode", "CheckElevationEnabled", "IsProcessCritical", "SetFileApisToANSI", "SetFileApisToOEM", "GetProcessWorkingSetSizeEx", "SetProcessWorkingSetSizeEx", "GetSystemFileCacheSize", "SetSystemFileCacheSize", "GetCompressedFileSizeA", "GetFirmwareEnvironmentVariableA", "GetFirmwareEnvironmentVariableW", "NtQueueApcThread", "ZwQueueApcThread", "NtQueueApcThreadEx", "NtQueueApcThreadEx2", "RtlHashUnicodeString", "RtlGetThreadErrorMode", "RtlSetThreadErrorMode", "RtlRestoreLastWin32Error", "BaseSetLastNTError", "RtlSetLastWin32ErrorAndNtStatusFromNtStatus", "RtlExitUserThread", "RtlExitUserProcess", "LdrLockLoaderLock", "LdrUnlockLoaderLock", "NtAreMappedFilesTheSame", "NtFlushBuffersFileEx", "NtNotifyChangeMultipleKeys", "NtClearEvent", "NtCreateThreadEx", "CsrGetProcessId", "RtlGetUnloadEventTrace", "RtlGetUnloadEventTraceEx", "DbgUiGetThreadDebugObject", "DbgUiSetThreadDebugObject", "RtlIpv4AddressToStringA", "RtlIpv4AddressToStringW", "RtlIpv4AddressToStringExA", "RtlIpv4AddressToStringExW", "RtlIpv4StringToAddressA", "RtlIpv4StringToAddressW", "RtlIpv4StringToAddressExA", "RtlIpv4StringToAddressExW", "RtlDosPathNameToRelativeNtPathName_U", "RtlDosPathNameToRelativeNtPathName_U_WithStatus", "RtlReleaseRelativeName",
    /* batch 228: files: replacing one, its valid length */
    "SetFileValidData",
    /* batch 11: completion ports: no packet for what is done at once */
    "SetFileCompletionNotificationModes",
    /* batch 230: devices: properties, lists, driver lists, HID */
    "CM_Connect_MachineA", "CM_Connect_MachineW", "CM_Disconnect_Machine", "CM_Free_Log_Conf_Handle", "CM_Free_Res_Des_Handle", "CM_Get_Child_Ex", "CM_Get_DevNode_PropertyW", "CM_Get_DevNode_Property_ExW", "CM_Get_DevNode_Registry_PropertyA", "CM_Get_DevNode_Registry_Property_ExA", "CM_Get_DevNode_Registry_Property_ExW", "CM_Get_DevNode_Status_Ex", "CM_Get_Device_ID_ExA", "CM_Get_Device_ID_ExW", "CM_Get_Device_ID_ListA", "CM_Get_Device_ID_ListW", "CM_Get_Device_ID_List_ExA", "CM_Get_Device_ID_List_ExW", "CM_Get_Device_ID_List_SizeA", "CM_Get_Device_ID_List_SizeW", "CM_Get_Device_ID_List_Size_ExA", "CM_Get_Device_ID_List_Size_ExW", "CM_Get_Device_ID_Size_Ex", "CM_Get_Device_Interface_ListA", "CM_Get_Device_Interface_ListW", "CM_Get_Device_Interface_List_ExA", "CM_Get_Device_Interface_List_ExW", "CM_Get_Device_Interface_List_SizeA", "CM_Get_Device_Interface_List_SizeW", "CM_Get_Device_Interface_List_Size_ExA", "CM_Get_Device_Interface_List_Size_ExW", "CM_Get_First_Log_Conf", "CM_Get_First_Log_Conf_Ex", "CM_Get_Next_Log_Conf", "CM_Get_Next_Res_Des", "CM_Get_Parent_Ex", "CM_Get_Res_Des_Data", "CM_Get_Res_Des_Data_Size", "CM_Get_Sibling_Ex", "CM_Get_Version", "CM_Get_Version_Ex", "CM_Locate_DevNode_ExA", "CM_Locate_DevNode_ExW", "CM_Open_DevNode_Key", "CM_Open_DevNode_Key_Ex", "DiInstallDevice", "DiUninstallDevice", "HidD_FlushQueue", "HidD_FreePreparsedData", "HidD_GetAttributes", "HidD_GetConfiguration", "HidD_GetFeature", "HidD_GetIndexedString", "HidD_GetInputReport", "HidD_GetManufacturerString", "HidD_GetMsGenreDescriptor", "HidD_GetNumInputBuffers", "HidD_GetPhysicalDescriptor", "HidD_GetPreparsedData", "HidD_GetProductString", "HidD_GetSerialNumberString", "HidD_SetConfiguration", "HidD_SetFeature", "HidD_SetNumInputBuffers", "HidD_SetOutputReport", "HidP_GetButtonCaps", "HidP_GetCaps", "HidP_GetData", "HidP_GetExtendedAttributes", "HidP_GetLinkCollectionNodes", "HidP_GetScaledUsageValue", "HidP_GetSpecificButtonCaps", "HidP_GetSpecificValueCaps", "HidP_GetUsageValue", "HidP_GetUsageValueArray", "HidP_GetUsages", "HidP_GetUsagesEx", "HidP_GetValueCaps", "HidP_InitializeReportForID", "HidP_MaxDataListLength", "HidP_SetData", "HidP_SetScaledUsageValue", "HidP_SetUsageValue", "HidP_SetUsageValueArray", "HidP_SetUsages", "HidP_UnsetUsages", "HidP_UsageListDifference", "SetupDiBuildDriverInfoList", "SetupDiCallClassInstaller", "SetupDiChangeState", "SetupDiCreateDeviceInfoA", "SetupDiCreateDeviceInfoW", "SetupDiDeleteDeviceInfo", "SetupDiDeleteDeviceInterfaceData", "SetupDiDestroyDriverInfoList", "SetupDiEnumDriverInfoA", "SetupDiEnumDriverInfoW", "SetupDiGetClassInstallParamsA", "SetupDiGetClassInstallParamsW", "SetupDiGetDeviceInstallParamsA", "SetupDiGetDeviceInstallParamsW", "SetupDiGetDevicePropertyKeys", "SetupDiGetDevicePropertyW", "SetupDiGetDriverInfoDetailA", "SetupDiGetDriverInfoDetailW", "SetupDiGetSelectedDevice", "SetupDiGetSelectedDriverA", "SetupDiGetSelectedDriverW", "SetupDiInstallDevice", "SetupDiOpenDeviceInterfaceA", "SetupDiOpenDeviceInterfaceRegKey", "SetupDiOpenDeviceInterfaceW", "SetupDiRegisterDeviceInfo", "SetupDiRemoveDevice", "SetupDiRestartDevices", "SetupDiSelectBestCompatDrv", "SetupDiSetClassInstallParamsA", "SetupDiSetClassInstallParamsW", "SetupDiSetDeviceInstallParamsA", "SetupDiSetDeviceInstallParamsW", "SetupDiSetDeviceRegistryPropertyA", "SetupDiSetDeviceRegistryPropertyW", "SetupDiSetSelectedDevice", "SetupDiSetSelectedDriverA", "SetupDiSetSelectedDriverW", "SetupDiUnremoveDevice", "SwDevicePropertySet",
    /* batch 444: a message by the system's error box */
    "NtRaiseHardError", "SHFreeNameMappings", "SetShellWindowEx", "SetShellWindow", "SetProgmanWindow", "GetProgmanWindow", "SetTaskmanWindow", "GetTaskmanWindow", "DrawCaptionTempA", "DrawCaptionTempW", "PrivateExtractIconExA", "PrivateExtractIconExW", "WNetUseConnectionA", "WNetUseConnectionW", "FileIconInit", "Shell_GetImageLists", "Shell_GetCachedImageIndex", "Shell_GetCachedImageIndexA", "Shell_GetCachedImageIndexW",
    /* batch 231: tokens, programs as another user, services, encrypted files, levels of trust, trace sessions */
    "CloseEncryptedFileRaw", "OpenEncryptedFileRawA", "OpenEncryptedFileRawW", "ReadEncryptedFileRaw", "WriteEncryptedFileRaw", "CloseTrace", "ControlServiceExA", "ControlServiceExW", "ControlTraceA", "ControlTraceW", "CreatePrivateObjectSecurityEx", "CreatePrivateObjectSecurityWithMultipleInheritance", "CreateProcessAsUserA", "CreateProcessWithLogonW", "CreateProcessWithTokenW", "DecryptFileA", "DecryptFileW", "EnableTrace", "EnableTraceEx", "EnableTraceEx2", "EncryptFileA", "EncryptFileW", "EnumerateTraceGuids", "EnumerateTraceGuidsEx", "FileEncryptionStatusA", "FileEncryptionStatusW", "FlushTraceA", "FlushTraceW", "FreeEncryptionCertificateHashList", "GetSecurityDescriptorRMControl", "GetWindowsAccountDomainSid", "LogonUserA", "LogonUserExA", "LsaLookupNames2", "NotifyChangeEventLog", "ProcessTrace", "QueryAllTracesA", "QueryAllTracesW", "QueryRecoveryAgentsOnEncryptedFile", "QueryTraceA", "QueryTraceW", "QueryUsersOnEncryptedFile", "RegCreateKeyTransactedA", "RegDeleteKeyTransactedA", "RegDeleteKeyValueA", "RegOpenKeyTransactedA", "RegQueryMultipleValuesA", "RegQueryMultipleValuesW", "RegSetKeyValueA", "RegisterTraceGuidsA", "RemoveTraceCallback", "SaferCloseLevel", "SaferComputeTokenFromLevel", "SaferCreateLevel", "SaferGetLevelInformation", "SaferGetPolicyInformation", "SaferIdentifyLevel", "SetSecurityDescriptorRMControl", "SetTraceCallback", "StartTraceA", "StartTraceW", "StopTraceA", "StopTraceW", "SystemFunction040", "SystemFunction041", "TraceEventInstance", "TraceQueryInformation", "TraceSetInformation", "UpdateTraceA", "UpdateTraceW",
    "CloseTrace", "ControlServiceExA", "ControlServiceExW", "ControlTraceA", "ControlTraceW", "CreatePrivateObjectSecurityEx", "CreatePrivateObjectSecurityWithMultipleInheritance", "CreateProcessAsUserA", "CreateProcessWithLogonW", "CreateProcessWithTokenW", "DecryptFileA", "DecryptFileW", "DuplicateEncryptionInfoFile", "EnableTrace", "EnableTraceEx", "EnableTraceEx2", "EncryptFileA", "EncryptFileW", "EnumerateTraceGuids", "EnumerateTraceGuidsEx", "FileEncryptionStatusA", "FileEncryptionStatusW", "FlushTraceA", "FlushTraceW", "FreeEncryptionCertificateHashList", "GetSecurityDescriptorRMControl", "GetWindowsAccountDomainSid", "LogonUserA", "LogonUserExA", "LsaLookupNames2", "NotifyChangeEventLog", "ProcessTrace", "QueryAllTracesA", "QueryAllTracesW", "QueryRecoveryAgentsOnEncryptedFile", "QueryTraceA", "QueryTraceW", "QueryUsersOnEncryptedFile", "RegCreateKeyTransactedA", "RegDeleteKeyTransactedA", "RegDeleteKeyValueA", "RegOpenKeyTransactedA", "RegQueryMultipleValuesA", "RegQueryMultipleValuesW", "RegSetKeyValueA", "RegisterTraceGuidsA", "RemoveTraceCallback", "SaferCloseLevel", "SaferComputeTokenFromLevel", "SaferCreateLevel", "SaferGetLevelInformation", "SaferGetPolicyInformation", "SaferIdentifyLevel", "SetSecurityDescriptorRMControl", "SetTraceCallback", "StartTraceA", "StartTraceW", "StopTraceA", "StopTraceW", "SystemFunction040", "SystemFunction041", "TraceEventInstance", "TraceQueryInformation", "TraceSetInformation", "UpdateTraceA", "UpdateTraceW",
    /* batch 232: NTDLL's Zw names of its Nt functions */
    "ZwAreMappedFilesTheSame", "ZwCancelIoFile", "ZwCancelIoFileEx", "ZwClearEvent", "ZwClose", "ZwCreateFile", "ZwCreateKey", "ZwCreateKeyedEvent", "ZwCreateNamedPipeFile", "ZwCreateSection", "ZwCreateThreadEx", "ZwDelayExecution", "ZwDeleteFile", "ZwDeleteKey", "ZwDeviceIoControlFile", "ZwDuplicateObject", "ZwFlushBuffersFileEx", "ZwFsControlFile", "ZwLoadDriver", "ZwMapViewOfSection", "ZwNotifyChangeMultipleKeys", "ZwOpenDirectoryObject", "ZwOpenFile", "ZwOpenKey", "ZwOpenKeyEx", "ZwOpenProcess", "ZwOpenProcessTokenEx", "ZwOpenSymbolicLinkObject", "ZwOpenThread", "ZwOpenThreadTokenEx", "ZwPowerInformation", "ZwQueryAttributesFile", "ZwQueryDirectoryFile", "ZwQueryDirectoryObject", "ZwQueryEvent", "ZwQueryFullAttributesFile", "ZwQueryInformationFile", "ZwQueryInformationProcess", "ZwQueryInformationThread", "ZwQueryKey", "ZwQueryMutant", "ZwQueryObject", "ZwQuerySection", "ZwQuerySemaphore", "ZwQuerySymbolicLinkObject", "ZwQuerySystemInformation", "ZwQuerySystemInformationEx", "ZwQuerySystemTime", "ZwQueryTimerResolution", "ZwQueryValueKey", "ZwQueryVirtualMemory", "ZwQueryVolumeInformationFile", "ZwQueueApcThreadEx2", "ZwQueueApcThreadEx", "ZwReadFile", "ZwReadVirtualMemory", "ZwReleaseKeyedEvent", "ZwResumeProcess", "ZwResumeThread", "ZwSetInformationFile", "ZwSetInformationProcess", "ZwSetTimerResolution", "ZwSetValueKey", "ZwSignalAndWaitForSingleObject", "ZwSuspendProcess", "ZwSuspendThread", "ZwTestAlert", "ZwUnloadDriver", "ZwUnmapViewOfSection", "ZwWaitForKeyedEvent", "ZwWaitForMultipleObjects", "ZwWaitForSingleObject", "ZwWriteFile",
    /* batch 232: threads' information classes, memory of any process */
    "NtSetInformationThread", "ReadProcessMemory",
    /* batch 233: USER32 and GDI32: desktops by wide names, gamma, screens that turn, small questions */
    "BlockInput", "ChangeWindowMessageFilter", "CreateFontIndirectExA", "CreateFontIndirectExW", "GdiGradientFill", "GetAutoRotationState", "GetDeviceGammaRamp", "GetDisplayAutoRotationPreferences", "GetGuiResources", "GetMouseMovePointsEx", "MB_GetString", "OpenDesktopW", "OpenWindowStationW", "RegisterDeviceNotificationA", "SetDeviceGammaRamp", "SetDisplayAutoRotationPreferences", "SetUserObjectInformationA", "SetUserObjectInformationW",
    /* batch 234: functions that only failed, or only said yes, before */
    "PathUnExpandEnvStringsA",
    /* batch 235: raw input made from the messages of older systems */
    "ClipCursor", "GetClipCursor", "GetRawInputBuffer", "SetCursorPos",
    /* batch 236: events of windows, the shell's hook messages */
    "DeregisterShellHookWindow", "IsWinEventHookInstalled", "RegisterShellHookWindow",
    /* batch 245: disks and drives as devices on the systems based on DOS */
    "SetFilePointer",
    /* batch 197: a performance counter that never goes back */
    "QueryPerformanceCounter", "ExitThread",
    "ParseApplicationUserModelId", "FormatApplicationUserModelId", "VerifyApplicationUserModelId", "VerifyPackageFamilyName", "PackageNameAndPublisherIdFromFamilyName", "PackageFullNameFromId", "PackageFamilyNameFromId",
    /* batch 263: DBGHELP: names from the export tables, the frames of the stack, its version */
    "ImagehlpApiVersion", "ImagehlpApiVersionEx", "SymSetOptions", "SymGetOptions", "SymInitialize", "SymInitializeW", "SymCleanup", "SymRefreshModuleList", "SymSetSearchPath", "SymSetSearchPathW", "SymGetSearchPath", "SymGetSearchPathW", "SymGetSymFromAddr64", "SymGetSymFromAddr", "SymFromAddrW", "SymGetModuleBase64", "SymGetModuleBase", "SymGetModuleInfo64", "SymGetModuleInfoW64", "SymLoadModule64", "SymGetLineFromAddr64", "SymGetLineFromAddr", "SymFunctionTableAccess64", "SymFunctionTableAccess", "StackWalk64",
    /* batch 237: the screen as Windows 7 describes it, stock icons, the newer print dialog */
    "DisplayConfigSetDeviceInfo", "PrintDlgExA", "SetDisplayConfig",
    /* batch 194: a pipe's buffer holds as much as it says */
    "CreatePipe",
    /* batch 14: how often the cursor is shown */
    "ShowCursor",
    /* batch 238: drawing into a buffer, text of a theme, input contexts, sessions, profiles */
    "BeginBufferedPaint", "BufferedPaintClear", "BufferedPaintSetAlpha", "EndBufferedPaint", "GetBufferedPaintBits", "GetBufferedPaintDC", "GetBufferedPaintTargetDC", "GetBufferedPaintTargetRect", "ImmAssociateContextEx", "LoadUserProfileA", "LoadUserProfileW", "OpenThemeDataForDpi", "SetWindowThemeAttribute", "UnloadUserProfile", "WTSEnumerateSessionsA", "WTSEnumerateSessionsExA", "WTSEnumerateSessionsExW", "WTSEnumerateSessionsW", "WTSFreeMemoryExA", "WTSFreeMemoryExW",
    /* batch 239: the shell's items and property stores */
    "IStream_Read", "IStream_Reset", "IStream_Size", "IStream_Write", "SHBindToFolderIDListParent", "SHBindToFolderIDListParentEx", "SHCreateItemFromIDList", "SHCreateItemFromRelativeName", "SHCreateItemInKnownFolder", "SHCreateItemWithParent", "SHCreateShellItemArray", "SHCreateShellItemArrayFromDataObject", "SHCreateShellItemArrayFromIDLists", "SHCreateShellItemArrayFromShellItem", "SHCreateStdEnumFmtEtc", "SHDefExtractIconA", "SHDefExtractIconW", "SHDoDragDrop", "SHEmptyRecycleBinA", "SHEmptyRecycleBinW", "SHGetFolderPathEx", "SHGetIDListFromObject", "SHGetItemFromDataObject", "SHGetItemFromObject", "SHGetKnownFolderItem", "SHGetNameFromIDList", "SHGetPropertyStoreFromIDList", "SHGetPropertyStoreFromParsingName", "SHQueryRecycleBinA", "SHQueryRecycleBinW",
    /* batch 16: file dialogs */
    "SHCreateAssociationRegistration",
    /* batch 58: COM's contexts before Windows 2000, helpers of NTDLL */
    "CoAllowSetForegroundWindow", "CoGetDefaultContext", "CoGetObjectContext", "CoWaitForMultipleHandles", "RtlComputeCrc32", "RtlImageRvaToSection", "RtlImageRvaToVa", "RtlIsCurrentProcess", "SHLoadIndirectString", "StgCreateStorageEx", "StgOpenStorageEx", "_alldiv", "_allmul", "_allrem", "_aulldiv", "_aullrem",
    /* batch 59: small differences of processes */
    "GetStartupInfoA", "GetStartupInfoW", "GetSystemRegistryQuota",
    /* batch 26: files */
    "WaitCommEvent",
    /* batch 239: the shell's items and property stores */
    "InitPropVariantFromFileTime", "PSCoerceToCanonicalValue", "PSGetNameFromPropertyKey", "PSGetPropertyKeyFromName", "PSPropertyKeyFromString", "PSStringFromPropertyKey",
    /* batch 62: programs started with an attribute list */
    "RexAttrAfter", "RexAttrBefore",
    /* batch 265: network cards for programs of Windows Vista and later (in shimapi43.c) */
    "GetIfTable2", "GetIfEntry2", "GetIfEntry2Ex", "GetIpInterfaceTable", "GetUnicastIpAddressEntry",
    /* batch 153: the version of the common controls a program works with (RXCOMCTL.DLL) */
    "RexCcVersion",
    /* batch 64: rights that older systems do not know */
    "NtOpenProcessToken", "NtOpenThreadToken",
    /* batch 63: what later systems tell of a process */
    "RexChildNote",
    /* batch 65: languages and countries (REXNLS.DLL) */
    "FindStringOrdinal", "EnumDateFormatsExEx", "EnumSystemGeoID", "GetGeoInfoEx", "SetUserGeoID", "GetUserDefaultGeoName", "SetUserGeoName", "IsNLSDefinedString", "IsValidNLSVersion", "NormalizeString", "IsNormalizedString", "FoldStringW",
    /* batch 63: what later systems tell of a process */
    "NtCreateDebugObject",
    /* batch 66: who is at the other end of a named pipe */
    "GetNamedPipeClientComputerNameA", "GetNamedPipeClientComputerNameW", "GetNamedPipeClientSessionId", "GetNamedPipeServerSessionId",
    /* batch 65: the same in NTDLL */
    "RtlNormalizeString", "RtlIsNormalizedString", "RtlIdnToAscii", "RtlIdnToUnicode", "RtlIdnToNameprepUnicode", "RtlLocaleNameToLcid", "RtlLcidToLocaleName", "RtlIsValidLocaleName",
    /* batch 63: what later systems tell of a process */
    "RtlGetNativeSystemInformation",
    /* batch 361: the caret's timer message on Windows NT 3.x */
    "PeekMessageW", "PeekMessageA", "GetMessageW", "GetMessageA", "DispatchMessageW", "DispatchMessageA",
    /* batch 452: the message of the right mouse button on Windows NT 3.x */
    "DefMDIChildProcA", "DefMDIChildProcW", "DefFrameProcA", "DefFrameProcW",
    /* batch 247: small answers of 9x */
    "GetLogicalDriveStringsA",
    /* batch 248: NTDLL's empty functions of Windows 9x: heaps, image header, strings, performance counter */
    "RtlCreateHeap", "RtlDestroyHeap", "RtlAllocateHeap", "RtlReAllocateHeap", "RtlFreeHeap", "RtlSizeHeap", "RtlValidateHeap", "RtlImageNtHeader", "RtlMultiByteToUnicodeN", "RtlUnicodeToMultiByteN", "NtQueryPerformanceCounter",
    /* batch 247: small answers of 9x: the user's name without a logon */
    "GetUserNameA",
    /* batch 362: RedrawWindow with a region on Windows NT 3.1 */
    "RedrawWindow",
    /* batch 343: a string of the resources by its address on Windows NT 3.x */
    "LoadStringW",
    /* batch 344: private namespaces before Windows Vista */
    "DestroyWindow", "SetWindowPlacement",                                                            /* batch 345 */
    "GetDpiAwarenessContextForProcess", "SetThreadDpiHostingBehavior", "GetThreadDpiHostingBehavior", "GetWindowDpiHostingBehavior",
    "SetDialogDpiChangeBehavior", "GetDialogDpiChangeBehavior", "SetDialogControlDpiChangeBehavior", "GetDialogControlDpiChangeBehavior",     /* batch 346 */
    "CreateBoundaryDescriptorW", "CreateBoundaryDescriptorA", "AddSIDToBoundaryDescriptor", "AddIntegrityLabelToBoundaryDescriptor", "DeleteBoundaryDescriptor", "CreatePrivateNamespaceW", "CreatePrivateNamespaceA", "OpenPrivateNamespaceW", "OpenPrivateNamespaceA", "ClosePrivateNamespace",
    /* batch 363: the first ShowWindow of a maximized window on Windows NT 3.1 */
    "ShowWindow",
    /* batch 80: GetClassLong on Windows NT 3.x and 4.0 */
    "GetClassLongW", "GetClassLongA",
    /* batch 329: GetDlgItem: numbers of more than 16 bits (-1) on Windows 9x */
    "GetDlgItem",
    /* batch 400: a question asked hundreds of times for one picture (NT 3.x) */
    "GetForegroundWindow",
    /* batch 401: the mouse in a full-screen mode that is not the screen's own */
    "GetCursorPos", "GetMessagePos", "WindowFromPoint", "GetClientRect", "GetWindowRect",
    /* batch 364: SendMessageTimeout without a place for the answer on Windows NT 3.x */
    "SendMessageTimeoutW", "SendMessageTimeoutA",
    /* batch 158: RexBarStyle: a toolbar keeps its width (REXCORE) */
    "RexBarStyle",
    /* batch 402: a key that is down, as later systems say it */
    "GetKeyState",
    /* batch 365: threads that starve on Windows NT 3.x */
    "SetThreadPriority",
    /* batch 403: keyboard layouts by their handles */
    "ActivateKeyboardLayout", "LoadKeyboardLayoutA", "LoadKeyboardLayoutW", "UnloadKeyboardLayout",
    /* batch 217: what is waiting, asked for with kinds the system does not know */
    "GetQueueStatus",
    /* batch 188: a window's properties, seen by all processes (NT 3.x) */
    "EnumPropsA", "EnumPropsW", "EnumPropsExA", "EnumPropsExW",
    /* batch 420: packaged programs: identity, classes, Direct3D 11 */
    "D3D11CreateDeviceAndSwapChain",
    /* batch 405: menu items taken out by identifier (shimapi88.c); CLSID_TaskbarList */
    "DeleteMenu", "RemoveMenu", "SetMenuItemBitmaps",
    /* batch 406: DragDetect waits in the program */
    "DragDetect",
    /* batch 209: C functions with 32-bit times, _putenv_s */
    "_time32", "_mktime32", "_mkgmtime32", "_difftime32", "_gmtime32", "_gmtime32_s", "_localtime32", "_localtime32_s", "_putenv_s", "_wputenv_s",
    /* batch 421: delay-loaded functions by the system, numbers of generic interfaces */
    "ResolveDelayLoadedAPI", "ResolveDelayLoadsFromDll", "QueryOptionalDelayLoadedAPI", "RoGetParameterizedTypeInstanceIID", "RoParameterizedTypeExtraGetTypeSignature", "RoFreeParameterizedTypeExtra", "RoGetBufferMarshaler",
    /* batch 422: Media Foundation: the source reader, byte streams */
    "MFCreateSourceReaderFromURL", "MFCreateSourceReaderFromByteStream", "MFCreateFile", "MFCreateMFByteStreamOnStream", "MFCreateMFByteStreamOnStreamEx",
    /* batch 366: this computer's name for the network, in Unicode */
    "GetHostNameW",
    /* batch 26: the folder for temporary files */
    "GetTempPathW",
    /* batch 334: Windows 2000's and XP's own programs: GetSiteSidFromToken, VDMEnumTaskWOWEx, RunFileDlg, _chkstk */
    "GetSiteSidFromToken", "VDMEnumTaskWOWEx", "VDMTerminateTaskWOW", "RunFileDlg", "_chkstk", "_alloca_probe", "RaiseException", "IsWindowVisible", "_allshl", "_allshr", "_aullshr", "_alldvrm", "_aulldvrm",
    /* batch 335: Windows XP's own programs: SHRegGetValue, PrivCopyFileExW, SHTestToken..., UTILDLL */
    "SHRegGetValueA", "SHRegGetValueW", "PrivCopyFileExW", "SHTestTokenMembership", "SHTestTokenPrivilegeW", "SHGetUserDisplayName", "CachedGetUserFromSid", "CurrentDateTimeString", "NtInitiatePowerAction", "NhGetInterfaceNameFromDeviceGuid",
    /* batch 380: NTDLL for Task Manager of 2000 / XP on Windows 95, 98 and ME */
    "RtlLargeIntegerToChar", "RtlTimeToElapsedTimeFields", "NtShutdownSystem",
    /* batch 382: the window station and the desktop of Windows 9x */
    "GetProcessWindowStation", "SetProcessWindowStation", "CloseDesktop", "SwitchDesktop",
    /* batch 244: NTDLL strings of Windows 9x */
    "RtlAnsiStringToUnicodeString", "RtlUnicodeStringToAnsiString",
    "ResolveDelayLoadedAPI", "ResolveDelayLoadsFromDll", "QueryOptionalDelayLoadedAPI", "RoGetParameterizedTypeInstanceIID", "RoParameterizedTypeExtraGetTypeSignature", "RoFreeParameterizedTypeExtra",
    /* batch 407: WH_KEYBOARD_LL and WH_MOUSE_LL for systems without them */
    "SetWindowsHookExA", "SetWindowsHookExW", "UnhookWindowsHookEx", "CallNextHookEx",
    /* batch 367: a thread that waits for a pipe can be called back */
    "RexSyncCancelUsed",
    /* batch 194: pipe names as libuv writes them */
    "CallNamedPipeW",
    /* batch 369: pseudo consoles (Windows 10) */
    "CreatePseudoConsole", "ResizePseudoConsole", "ClosePseudoConsole", "ReleasePseudoConsole", "RexPtyOf", "RexPtyRun",
    /* batch 370: the end of a process on Windows NT 3.x */
    "ExitProcess",
    /* batch 423: shimapi423.c */
    "GetIntegratedDisplaySize",
    /* batch 424: shimapi424.c */
    "RoParseTypeName", "RoGetMetaDataFile", "RoResolveNamespace",
    /* batch 347: image lists of the common controls 6 */
    "ImageList_ReadEx", "ImageList_WriteEx", "HIMAGELIST_QueryInterface",
    /* batch 12: MSIMG32's TransparentBlt goes to it */
    "GdiTransparentBlt",
    /* batch 408: long names in VERSION.DLL's installer functions and for registry files (NT 3.1) */
    "VerInstallFileA", "VerInstallFileW", "VerFindFileA", "VerFindFileW", "RegLoadKeyA", "RegLoadKeyW", "RegSaveKeyA", "RegSaveKeyW",
    /* batch 430: an event source before the event log is there (NT 3.x) */
    "RegisterEventSourceW", "RegisterEventSourceA", "DeregisterEventSource", "ReportEventW", "ReportEventA",
    /* batch 333: bitmaps of 32 bits on Windows 9x */
    "CreateBitmap", "CreateBitmapIndirect",
    /* batch 27: GM_ADVANCED on Windows 95 / 98 / ME */
    "SetGraphicsMode", "GetGraphicsMode",
    /* batch 428: names of packages */
    "ParseApplicationUserModelId", "FormatApplicationUserModelId", "VerifyApplicationUserModelId", "VerifyPackageFamilyName", "PackageNameAndPublisherIdFromFamilyName", "PackageFullNameFromId", "PackageFamilyNameFromId",
    /* batch 120: DirectSound of DirectX 8 */
    "DSoundGetDeviceID", "DirectSoundFullDuplexCreate",
    /* batch 383: multimedia timers that set an event */
    "timeSetEvent",
    /* batch 440: compound files newer than the system's OLE32 */
    "StgOpenStorage", "StgOpenStorageOnILockBytes",
    /* batch 388: the web browser control of programs of today */
    "LoadRegTypeLib",
    /* batch 389: FDICopy without a path, for the CABINET.DLL of older systems */
    "FDICopy",
    /* batch 390: resources that are too large for the image */
    "LoadResource",
    /* batch 391: GetRandomRgn counted from the corner of the screen on 9x */
    "GetRandomRgn",
    /* batch 391: a module's memory is MEM_IMAGE on 9x too */
    "VirtualQuery", "VirtualQueryEx",
    /* batch 98: INF installation */
    "RexInfReady",
    /* batch 510: sockets inside the computer without TCP/IP */
    "gethostbyname", "gethostbyaddr", "gethostname", "getservbyname", "getservbyport", "getprotobyname", "getprotobynumber",
    /* batch 511: anycast addresses */
    "GetAnycastIpAddressTable",
    /* batch 511: network masks */
    "ConvertLengthToIpv4Mask", "ConvertIpv4MaskToLength",
    /* batch 27: GetMapMode beside a world transform on 9x */
    "GetMapMode",
    /* batch 450: VerifyConsoleIoHandle (Windows 95 has none) */
    "VerifyConsoleIoHandle",
    /* batch 451: file names with two separators in a row on Windows 9x */
    "GetFullPathNameA",
    /* batch 27: GetMapMode beside a world transform on 9x */
    "GetMapMode",
    /* batch 513: UTF-8 as the code page of a console's output */
    "SetConsoleOutputCP", "GetConsoleOutputCP", "WriteConsoleA",
    /* batch 460: a program does not put its files in the place of Windows' own */
    "RexOsFile",
    /* batch 300: index 0 of the thread local storage */
    "TlsGetValue", "TlsFree",
    /* batch 51: the targets of the system's shell links */
    "RexLinkWatch",
    /* batch 461: a Gecko program's child process gets its pipe on the way */
    "RexLineBefore", "RexLineAfter",
    /* batch 462: names of NTDLL of Windows XP to 7 */
    "NtSetEventBoostPriority", "ZwSetEventBoostPriority", "NtIsProcessInJob", "ZwIsProcessInJob", "NtCancelSynchronousIoFile", "ZwCancelSynchronousIoFile", "NtCompareObjects", "ZwCompareObjects", "RtlInitUnicodeStringEx", "RtlInitAnsiStringEx", "RtlUnicodeToUTF8N", "RtlUTF8ToUnicodeN", "RtlQueryEnvironmentVariable", "RtlFlsAlloc", "RtlFlsFree", "RtlFlsGetValue", "RtlFlsSetValue", "RtlIsProcessorFeaturePresent", "RtlInitializeCriticalSectionEx", "RtlIsCriticalSectionLocked", "RtlIsCriticalSectionLockedByThread", "RtlSetUnhandledExceptionFilter", "RtlGetSystemTimePrecise", "RtlRandomEx", "RtlCopyMemory", "RtlSetHeapInformation", "RtlQueryHeapInformation", "RtlActivateActivationContext", "RtlDeactivateActivationContext", "RtlGetActiveActivationContext", "RtlWow64EnableFsRedirection", "RtlWow64EnableFsRedirectionEx", "WinSqmIsOptedIn", "RtlEncodePointer", "RtlDecodePointer", "RtlEncodeSystemPointer", "RtlDecodeSystemPointer", "NtFlushProcessWriteBuffers", "ZwFlushProcessWriteBuffers", "NtGetCurrentProcessorNumber", "ZwGetCurrentProcessorNumber", "RtlGetCurrentProcessorNumberEx", "RtlInterlockedCompareExchange64", "RtlGetProductInfo", "RtlAddRefActivationContext", "RtlReleaseActivationContext", "EtwEventRegister", "EtwEventUnregister", "EtwEventWrite", "EtwEventWriteEx", "EtwEventWriteString", "EtwEventWriteTransfer", "EtwEventEnabled", "EtwEventProviderEnabled", "EtwEventActivityIdControl", "EtwEventSetInformation", "EtwRegisterTraceGuidsA", "EtwRegisterTraceGuidsW", "EtwUnregisterTraceGuids", "EtwGetTraceLoggerHandle", "EtwGetTraceEnableLevel", "EtwGetTraceEnableFlags", "EtwLogTraceEvent", "EtwTraceMessage", "EtwTraceMessageVa",
    /* batch 494: type libraries of one user */
    "RegisterTypeLibForUser", "UnRegisterTypeLibForUser", "OaEnablePerUserTLibRegistration",
    "ApphelpCheckShellObject", "RatingEnabledQuery", "GetMarkOfTheWeb", "WNetRestoreConnectionA", "WNetRestoreConnectionW", "WNetRestoreConnection2W", "WNetGetProviderTypeW", "WNetFormatNetworkNameW", "MultinetGetConnectionPerformanceW", "MultinetGetErrorTextW",
    "CreateColorSpaceW", "QueryFontAssocStatus", "SetLayoutWidth", "SetMagicColors", "GetCursorFrameInfo", "AlignRects", "SetSysColorsTemp", "DrawMenuBarTemp", "InstallApplication", "CommandLineFromMsiDescriptor", "WmiOpenBlock", "WmiCloseBlock", "WmiReceiveNotificationsW", "WNetGetConnection3W", "I_NetNameValidate", "EnumPwrSchemes", "GetActivePwrScheme", "SetActivePwrScheme", "ReadGlobalPwrPolicy", "WriteGlobalPwrPolicy", "CreateBatMeter", "DestroyBatMeter", "UpdateBatMeter", "BatMeterCapabilities", "PowerCapabilities", "CryptUIDlgViewSignerInfoW", "WinStationRegisterConsoleNotification", "WinStationUnRegisterConsoleNotification", "WinStationSetInformationW",
    /* batch 462: names of NTDLL that came with Windows XP to 7 */
    "NtRenameKey",
    /* batch 494: type libraries of one user */
    "CreateTypeLib",
    /* batch 463: levels of integrity on Windows 2000 and XP, held by restricted tokens */
    "SetTokenInformation", "DuplicateToken", "SetThreadToken",
    /* batch 42: directory changes */
    "ReadDirectoryChangesW",
    /* batch 41: LoadImage, icon directories */
    "LoadImageA", "LookupIconIdFromDirectoryEx",
    /* batch 40: job objects */
    "GetProcessId", "CreateJobObjectW", "CreateJobObjectA", "OpenJobObjectA", "OpenJobObjectW", "AssignProcessToJobObject", "TerminateJobObject", "IsProcessInJob", "SetInformationJobObject", "QueryInformationJobObject",
    /* batch 46: notification area; batch 45: Media Foundation platform */
    "OpenProcessToken", "OpenThreadToken", "AdjustTokenPrivileges", "LookupPrivilegeValueA", "LookupPrivilegeValueW", "LookupPrivilegeNameA", "LookupPrivilegeNameW", "GetTokenInformation",
    /* batch 61: libuv's NTDLL file functions on 9x */
    "NtQueryVolumeInformationFile", "NtQueryDirectoryFile",
    "PathCombineA", "PathRemoveFileSpecA", "StrStrA", "StrStrIA", "StrStrW", "StrToIntA", "StrToIntW", "SHDeleteKeyA", "SHCopyKeyA", "BuildExplicitAccessWithNameA", "BuildExplicitAccessWithNameW",
    "Shell_NotifyIconW", "Shell_NotifyIconA", "Shell_NotifyIconGetRect", "MFStartup", "MFShutdown", "MFCreateAttributes", "MFCreateMediaType", "MFCreateSample", "MFCreateMemoryBuffer", "MFCreateAlignedMemoryBuffer", "MFTEnumEx", "MFEnumDeviceSources", "MFInitMediaTypeFromWaveFormatEx", "MFCreateWaveFormatExFromMFMediaType",
    /* batch 44: MMCSS */
    "AvSetMmThreadCharacteristicsW", "AvSetMmThreadCharacteristicsA", "AvRevertMmThreadCharacteristics", "AvSetMmThreadPriority",
    /* batch 43: IP Helper over the TCP/IP settings, change notification, NLA */
    "GetAdaptersInfo", "GetPerAdapterInfo", "GetIpAddrTable", "GetIfTable", "GetNumberOfInterfaces", "GetIpForwardTable", "GetBestRoute", "GetBestInterface", "GetBestInterfaceEx", "GetInterfaceInfo", "GetAdapterIndex", "ConvertInterfaceIndexToLuid", "ConvertInterfaceLuidToIndex", "ConvertInterfaceLuidToNameA", "ConvertInterfaceLuidToNameW", "ConvertInterfaceNameToLuidA", "ConvertInterfaceNameToLuidW", "GetUnicastIpAddressTable", "GetIpInterfaceEntry", "GetBestRoute2", "NotifyAddrChange", "NotifyRouteChange", "CancelIPChangeNotify", "NotifyIpInterfaceChange", "NotifyUnicastIpAddressChange", "NotifyRouteChange2", "CancelMibChangeNotify2", "if_indextoname", "if_nametoindex", "GetIfEntry", "GetNetworkParams", "WSALookupServiceBeginA", "WSALookupServiceBeginW", "WSALookupServiceNextA", "WSALookupServiceNextW", "WSALookupServiceEnd",
    /* batch 39: data protection */
    "CryptProtectData", "CryptUnprotectData", "CryptProtectMemory", "CryptUnprotectMemory",
    /* batch 38: SDDL */
    "ConvertStringSidToSidW", "ConvertStringSidToSidA", "ConvertSidToStringSidW", "ConvertSidToStringSidA", "ConvertStringSecurityDescriptorToSecurityDescriptorW", "ConvertStringSecurityDescriptorToSecurityDescriptorA", "ConvertSecurityDescriptorToStringSecurityDescriptorW", "ConvertSecurityDescriptorToStringSecurityDescriptorA",
    /* batch 37: the rest of the delay-loaded DLLs */
    "DiscardVirtualMemory", "OfferVirtualMemory", "ReclaimVirtualMemory", "ActivateAudioInterfaceAsync", "UiaGetReservedNotSupportedValue", "UiaGetReservedMixedAttributeValue", "UiaReturnRawElementProvider", "UiaHostProviderFromHwnd", "UiaRaiseAutomationEvent", "UiaRaiseAutomationPropertyChangedEvent", "UiaRaiseStructureChangedEvent", "UiaDisconnectAllProviders", "WTSQuerySessionInformationW", "WTSQuerySessionInformationA", "WTSFreeMemory", "UnDecorateSymbolName", "PdhOpenQueryW", "PdhOpenQueryA", "PdhAddCounterW", "PdhAddEnglishCounterW", "PdhAddCounterA", "PdhAddEnglishCounterA", "PdhCollectQueryData", "PdhGetFormattedCounterValue", "PdhRemoveCounter", "PdhCloseQuery", "InitPropVariantFromCLSID", "VariantCompare", "AcquireCredentialsHandleW", "DhcpCApiInitialize", "RoGetAgileReference", "CryptUIDlgViewCertificateW", "MFStartup", "MFShutdown", "MFGetSystemTime", "MFFrameRateToAverageTimePerFrame", "CryptCATAdminEnumCatalogFromHash", "MFCreateAttributes", "MFCreateMediaType", "MFCreateSample", "MFCreateEventQueue", "MFCreateMemoryBuffer", "MFCreateAlignedMemoryBuffer", "MFCreateAsyncResult", "MFCreateMediaBufferWrapper", "MFCreatePresentationDescriptor", "MFCreateWaveFormatExFromMFMediaType", "MFInitMediaTypeFromWaveFormatEx", "MFSerializeAttributesToStream", "MFCreateDXGIDeviceManager", "MFLockDXGIDeviceManager", "MFUnlockDXGIDeviceManager", "MFCreateStreamDescriptor", "MFCreateDXGISurfaceBuffer", "MFCreateMediaEvent", "MFTEnumEx", "MFEnumDeviceSources", "MFCreateDeviceSource", "MFCreateSourceReaderFromMediaSource", "CryptCATAdminAcquireContext", "CryptCATAdminReleaseContext", "CryptCATAdminReleaseCatalogContext", "CryptCATAdminCalcHashFromFileHandle", "CryptCATCatalogInfoFromContext",
    /* batch 36: SHLWAPI path helpers, QISearch, memory streams */
    "PathFindExtensionW", "PathFindExtensionA", "PathRemoveExtensionW", "PathRemoveExtensionA", "PathAddExtensionW", "PathAddExtensionA", "PathRenameExtensionW", "PathRenameExtensionA", "PathMatchSpecW", "PathMatchSpecExW", "PathMatchSpecA", "PathMatchSpecExA", "PathFileExistsW", "PathFileExistsA", "PathIsDirectoryW", "PathIsDirectoryA", "PathAddBackslashW", "PathAddBackslashA", "PathIsRootW", "PathIsRootA", "PathRemoveBackslashW", "PathRemoveBackslashA", "PathSkipRootW", "PathSkipRootA", "PathFindNextComponentW", "PathFindNextComponentA", "QISearch", "CreateStreamOnHGlobal", "GetHGlobalFromStream", "SHCreateMemStream",
    /* batch 35: POWRPROF, WinHTTP proxy settings */
    "CallNtPowerInformation", "PowerDeterminePlatformRole", "PowerDeterminePlatformRoleEx", "GetPwrCapabilities", "IsPwrSuspendAllowed", "IsPwrHibernateAllowed", "IsPwrShutdownAllowed", "PowerRegisterSuspendResumeNotification", "PowerUnregisterSuspendResumeNotification", "PowerSettingRegisterNotification", "PowerSettingUnregisterNotification", "WinHttpGetIEProxyConfigForCurrentUser", "WinHttpGetDefaultProxyConfiguration", "WinHttpOpen", "WinHttpCloseHandle", "WinHttpSetTimeouts", "WinHttpSetOption", "WinHttpQueryOption", "WinHttpCheckPlatform", "WinHttpGetProxyForUrl", "WinHttpConnect", "WinHttpCrackUrl", "WinHttpOpenRequest", "WinHttpAddRequestHeaders", "WinHttpSendRequest", "WinHttpReceiveResponse", "WinHttpQueryHeaders", "WinHttpReadData", "WinHttpWriteData", "WinHttpQueryDataAvailable",
    /* batch 34: the task dialog */
    "TaskDialog", "TaskDialogIndirect",
    /* batch 33: later LCTYPEs, preferred UI language lists */
    "GetLocaleInfoW", "GetSystemPreferredUILanguages", "GetProcessPreferredUILanguages", "SetProcessPreferredUILanguages",
    "GetThreadPreferredUILanguages", "SetThreadPreferredUILanguages", "GetThreadUILanguage", "SetThreadUILanguage",
    /* batch 13: user-mode fibers */
    "IsThreadAFiber", "ConvertThreadToFiber", "CreateFiber",
    /* batch 32: directory handles on Windows 9x */
    "GetFileInformationByHandle", "GetFileTime", "SetFileTime", "GetFileSize",
    /* batch 31: Electron / Chromium */
    "GetAddrInfoW", "FreeAddrInfoW", "GetNameInfoW", "RtlGetLastNtStatus", "RtlImageDirectoryEntryToData", "NtQueryInformationFile", "NtSetInformationFile", "NtWriteFile", "NtDeleteKey", "CertVerifyTimeValidity",
    /* batch 30: named pipes on Windows 9x */
    "CreateNamedPipeA", "DisconnectNamedPipe", "PeekNamedPipe", "WaitNamedPipeA", "SetNamedPipeHandleState", "GetNamedPipeHandleStateA", "GetNamedPipeInfo",
    "TransactNamedPipe", "CallNamedPipeA", "FlushFileBuffers", "GetFileType", "GetOverlappedResult", "GetNamedPipeClientProcessId", "GetNamedPipeServerProcessId",
    /* batch 455: descriptions of the shell's properties */
    "PSGetPropertyDescription", "PSGetPropertyDescriptionByName", "PSGetPropertyDescriptionListFromString"
};
#define REX_SHIM_API_COUNT (int)(sizeof(REX_SHIM_APIS)/sizeof(REX_SHIM_APIS[0]))

#include "rexdlls.h"      /* REX_MISSING_DLLS, REX_ALT_DLLS */

#endif /* REXAPIS_H */
