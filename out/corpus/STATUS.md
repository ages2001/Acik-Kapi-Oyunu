# corpus - status (worker `corpus`, branch wk-corpus)

Updated while working; newest state on top. (22 Dec, 18:10 host time)

## Now
* Committed 4af4bcc9 (batches 228-236), master 56fce8d2 and the coordinator's 9cb0ab62 (batch 118) merged in (86adf1d5), building.
* Next: RITEST (raw input, window events, controls, stack guarantee) on NT 3.1; Wine's DBGHELP, OLEACC, UIAUTOMATIONCORE, PROPSYS, MSCMS; then locale functions, activation contexts.

## The user's list of tools and games - files for `apps` and `games`
In /home/claude/dl/<name>, as downloaded from the publisher's own server, archive.org or the publisher's package on chocolatey.org / nuget; SHA-256 and address in catalog/CORPUS.TXT and catalog/corpus.lst.

| program | file |
|---|---|
| CrystalDiskMark 9.0.3 (DiskSpd32.exe inside) | cdm/crystaldiskmark.9.0.3.nupkg (a ZIP) |
| CrystalDiskInfo 9.9.5 portable | cdi/crystaldiskinfo.portable.9.9.5.nupkg |
| AIDA64 Extreme 8.50 (trial) | aida64/aida64extreme850.zip |
| HWiNFO 8.30 portable | hwinfo/hwinfo.portable.8.30.0.nupkg |
| HWMonitor 1.68 | hwmon/hwmonitor_1.68.zip, hwmonitor_1.68.exe (set-up) |
| Speccy 1.32 | speccy/spsetup132.exe |
| HD Tune 2.55 | hdtune/hdtune_255.exe |
| HDDScan 4 / Victoria 5.37 | hddscan/HDDScan.zip, victoria/Victoria537.zip |
| Core Temp 1.21 (32-bit) | coretemp/CoreTemp32.zip |
| Prime95 30.19b20 (32-bit) | prime95/p95v3019b20.win32.zip |
| Cinebench R10, R11.5 | cineben/CINEBENCHR10.zip, CINEBENCHR11.zip |
| CrystalMark 2004R7 | crmark/CrystalMark2004R7.zip |
| FurMark 1.39.4 | furmark/FurMark_1.39.4_Setup.exe |
| AS SSD (.NET) | asssd/asssd.zip |
| Chocolate Doom 3.1.0, 3.0.0; PrBoom+ 2.5.1.4 | doom/ |
| Cave Story, Teeworlds 0.7.5 | cave/dou_1006.zip, teew/ |
| SuperTux 0.6.3, an old one | supertux/ |
| Half-Life: Uplink, Unreal Tournament demo 348, Warcraft III demo | hlup/, utdemo/, wc3demo/ |
| Diablo shareware (CD image), Max Payne demo | diablosw/DIABLOSW.iso, maxpayne/ |
| Need for Speed II SE, High Stakes, Porsche Unleashed demos | nfs/ |
| still coming | NFS Hot Pursuit 2, Plants vs. Zombies, Peggle, Wesnoth 1.12.6, StarCraft shareware, OpenArena 0.8.8, SuperTuxKart 1.1, OpenTTD 16.0 / 12.2, DOSBox, ScummVM, Freedoom, Quake shareware |

**Could not be had from here** (the user can attach them): ATTO Disk Benchmark (behind a form), SiSoftware Sandra Lite (only mirrors), Zuma (only full or altered copies on the net), CrystalMark Retro (sourceforge).

What the tools are bound to at the start and nobody had: `advapi32!SetTraceCallback` (DiskSpd32: "entry point not found" - batch 231 has it now), `kernel32!SetFileValidData` (228), device properties and lists (230), `GetComboBoxInfo` & co. (234).

## Found on the way (for everybody)
* **Open Watcom's `_try`**: the function saves EBX, ESI, EDI for its caller only if it changes them itself; after an exception inside a called function they keep that one's values. `#pragma aux name = __parm [] __modify [__ebx __esi __edi];` called first inside the `_try` cures it (shimapi122.c). In inline assembler `call Name` of an imported function jumps into the import table: `call dword ptr Name`.
* **Functions old Windows export under today's name with other arguments** (every export's "ret n" compared with today's import libraries; NT 3.1, 3.51, 4.0, 95): NT 3.1 OpenDesktopA (name, rights), OpenWindowStationA, CreateDesktopA, CreateWindowStationA; NT 3.1-4.0 GetCursorInfo (20 bytes!), EnumDisplayDevices (8 bytes on 3.x, 12 on 4.0), NtCreateTimer, NtSetTimer, NtAllocateUuids, NtAddAtom / NtFindAtom (4.0); IMAGEHLP of 3.51: all Sym* without a process handle. `rexfix.h` tells them apart by the same number at run time (REX_ARGS).
* An open that touches no data (`CreateFile(name, 0, 0, ...)`) meets a sharing violation on NT 3.1 when somebody has the file open: REXSHIM lets such an open share everything, as later systems count it.
* The first thread of a program on NT 3.x starts without any exception frame: a program died "without a word" (REXCORE gives it one now). Vectored exception handlers are called now.
* A list of handles to wait for with a pseudo handle in it waits for ever on NT 3.1.
* `rex_` functions that only failed or only said "yes": 344 by a scan of the sources with the number of programs behind each (raw input 35, SetThreadStackGuarantee 46, QueryServiceStatusEx 19, ...). The big ones left are DBGHELP, GetGeoInfo / GetUserGeoID 42, activation contexts 26, SHAutoComplete 34, PrintDlgEx 24, SHGetStockIconInfo 26, QueryDisplayConfig 28.

## Wine 11's kernel32 tests on NT 3.1 (failures: start of the day -> now)
atom 22 -> 3, codepage 111 -> 99, drive 6 -> 0, environ 137 -> 3, time 415 -> 19, version stopped -> 1, directory 0, toolhelp 0, timer 0; **file stopped -> 214 of 571,534**, **thread stopped -> 42 of 1024**, **virtual stopped -> 1810 of 12,337** (1700 of them: rights NT 3.1 does not enforce on mapped views, pages written that are only known as "all"), pipe 36, module 92, path 98,000 of 202,603 (one check in a loop), change 72, locale 1570; sync runs to the slim locks.
Own probes there: VEHTEST 43 / 0, APTEST 50 / 0, NATEST 191 / 0, NFTEST 330 / 0, VZTEST 278 / 1, TPTEST 149 / 0, FHTEST 122 / 0, CFTEST 118 / 0, DVTEST 80 / 1 (corrected since).

## The three browsers the user asked for (Chrome, Chromium, Supermium; 32-bit)
Chrome 159.0.8154.112 (chrome-for-testing), Chromium snapshot 1780040 and Supermium 150 R350 are in the corpus (scanned from the original archives, SHA-256 in catalog/CORPUS.TXT). C = Chrome, M = Chromium, S = Supermium. What they need after the batches 206-226 (mine) and 192/193 (net):

* **at load, nobody has it**:
  * 95, 98: `ntdll!LdrGetProcedureAddress` (S), `ntdll!LdrLoadDll` (S), `ntdll!NtAllocateVirtualMemory` (CMS), `ntdll!RtlGetCallersAddress` (S), `ntdll!RtlMoveMemory` (S), `ntdll!RtlPcToFileHeader` (S)
  * all: `cfgmgr32!SwDevicePropertySet` (M), `newdev!DiUninstallDevice` (M)
* **at load, only the answer "not available"**:
  * NT 3.1, NT 3.5, NT 3.51, NT 4.0, 95, 98: `advapi32!CloseTrace` (CM), `advapi32!ControlTraceW` (CM), `advapi32!EnableTrace` (CM), `advapi32!ProcessTrace` (CM), `advapi32!StartTraceW` (CM), `dbghelp!StackWalk64` (CM), `dbghelp!SymCleanup` (CM), `dbghelp!SymFunctionTableAccess64` (CM), `dbghelp!SymGetLineFromAddr64` (CM), `dbghelp!SymGetModuleBase64` (CM), `dbghelp!SymGetModuleInfo64` (CM), `dbghelp!SymInitialize` (CM), `dbghelp!SymSetOptions` (CM)
  * all: `advapi32!CreateProcessWithTokenW` (CMS), `advapi32!TraceSetInformation` (CM), `dbghelp!SymGetSearchPathW` (CM), `dbghelp!SymSetSearchPathW` (CM), `dbghelp!SymSrvGetFileIndexInfo` (CM), `kernel32!SetFileCompletionNotificationModes` (CM), `shell32!SHCreateAssociationRegistration` (CMS)
  * NT 3.1, NT 3.5, 95: `setupapi!CM_Get_Device_ID_ListW` (CMS), `setupapi!CM_Get_Device_ID_List_SizeW` (CMS), `setupapi!CM_Open_DevNode_Key` (CMS)
  * NT 3.1, NT 3.5, NT 3.51, 95: `ws2_32!WSAEnumNameSpaceProvidersW` (CM), `ws2_32!WSASetServiceW` (CM), `ws2_32!WSCEnumProtocols` (CM)
  * NT 3.5: `ole32!CoGetCallContext` (CM), `ole32!CoInitializeSecurity` (CMS)
  * NT 3.5, NT 4.0, 98, 2000: `ole32!CoRegisterInitializeSpy` (CMS), `ole32!CoRevokeInitializeSpy` (CMS)
  * 95, 98: `kernel32!GetConsoleDisplayMode` (CM)
* **delay-loaded, nobody has it**: none
* **delay-loaded, only the answer "not available"**:
  * NT 3.1, NT 3.5, NT 3.51, NT 4.0, 95: `hid!HidD_FreePreparsedData` (CMS), `hid!HidD_GetAttributes` (CMS), `hid!HidD_GetPreparsedData` (CMS), `hid!HidD_GetProductString` (CMS), `hid!HidD_GetSerialNumberString` (CMS), `hid!HidP_GetButtonCaps` (CMS), `hid!HidP_GetCaps` (CMS), `hid!HidP_GetLinkCollectionNodes` (CM), `hid!HidP_GetScaledUsageValue` (CMS), `hid!HidP_GetUsageValue` (CMS), `hid!HidP_GetUsagesEx` (CMS), `hid!HidP_GetValueCaps` (CMS), `iphlpapi!IpReleaseAddress` (CMS), `iphlpapi!IpRenewAddress` (CMS), `oleacc!AccessibleChildren` (CMS), `oleacc!AccessibleObjectFromEvent` (M), `oleacc!AccessibleObjectFromWindow` (CMS), `oleacc!CreateStdAccessibleObject` (CMS), `oleacc!LresultFromObject` (CMS), `oleacc!WindowFromAccessibleObject` (CMS), `setupapi!SetupDiOpenDeviceInterfaceW` (CMS), `user32!GetGuiResources` (CMS)
  * all: `advapi32!AddConditionalAce` (CMS), `iphlpapi!GetIfTable2` (CMS), `ncrypt!NCryptCreateClaim` (CM), `ncrypt!NCryptIsAlgSupported` (CMS), `propsys!PSGetPropertyKeyFromName` (CMS), `setupapi!CM_Get_DevNode_PropertyW` (CMS), `setupapi!SetupDiGetDevicePropertyW` (CMS), `user32!GetAutoRotationState` (M), `user32!SetDisplayConfig` (M)
  * NT 3.1, NT 3.5, 95: `setupapi!SetupDiBuildDriverInfoList` (M), `setupapi!SetupDiCallClassInstaller` (M), `setupapi!SetupDiCreateDeviceInfoW` (M), `setupapi!SetupDiEnumDriverInfoW` (M), `setupapi!SetupDiSetDeviceRegistryPropertyW` (M)
  * NT 3.1, NT 3.5, NT 3.51, NT 4.0, 95, 98: `advapi32!ImpersonateAnonymousToken` (CMS), `advapi32!RegOverridePredefKey` (M), `dhcpcsvc!DhcpRequestParams` (CMS)
  * NT 3.5: `ole32!CoCreateFreeThreadedMarshaler` (CMS), `ole32!CoGetInterfaceAndReleaseStream` (CMS), `ole32!CoMarshalInterThreadInterfaceInStream` (CMS)
  * NT 3.51, NT 4.0, 95: `imm32!ImmAssociateContextEx` (S)
  * NT 3.5, NT 4.0, 98: `ole32!CoAllowSetForegroundWindow` (CMS)
* **looked up, nobody has it**:
  * all: `combase!DllGetActivationFactory` (CMS), `coremessaging!CreateDispatcherQueueController` (CMS), `d3d11!CreateDirect3D11DeviceFromDXGIDevice` (CMS), `d3d11!D3D11On12CreateDevice` (CMS), `dbghelp!StackWalkEx` (CM), `dbghelp!SymAddrIncludeInlineTrace` (CM), `dbghelp!SymFromInlineContextW` (CM), `dbghelp!SymGetLineFromInlineContextW` (CM), `dbghelp!SymQueryInlineTrace` (CM), `gameinput!GameInputCreate` (CMS), `gdi32!D3DKMTEnumAdapters2` (CMS), `gdi32!D3DKMTQueryAdapterInfo` (CMS), `iphlpapi!GetNetworkConnectivityHint` (CMS), `kernel32!InterlockedCompareExchange64` (M), `kernel32!WerpInitiateRemoteRecovery` (S), `kernel32!__C_specific_handler` (M), `kernelbase!AppContainerRegisterSid` (CMS), `kernelbase!AppContainerUnregisterSid` (CMS), `kernelbase!CreateAppContainerToken` (CMS), `kernelbase!MapViewOfFile3` (CMS), `kernelbase!ResetState` (M), `kernelbase!UnmapViewOfFile2` (CMS), `kernelbase!VirtualAlloc2` (CMS), `mfplat!MFTEnum2` (CMS), `mfsensorgroup!MFCreateSensorActivityMonitor` (CMS), `ntdll!NtAlpcConnectPort` (CMS), `ntdll!NtWow64QueryInformationProcess64` (CMS), `ntdll!NtWow64ReadVirtualMemory64` (CMS), `ntdll!RtlGetUnloadEventTraceEx` (S), `prntvpt!PTCloseProvider` (CMS), `prntvpt!PTConvertDevModeToPrintTicket` (CMS), `prntvpt!PTConvertPrintTicketToDevMode` (CMS), `prntvpt!PTGetPrintCapabilities` (CMS), `prntvpt!PTMergeAndValidatePrintTicket` (CMS), `prntvpt!PTOpenProvider` (CMS), `prntvpt!PTReleaseMemory` (CMS), `webauthn!WebAuthNDeletePlatformCredential` (CMS), `webauthn!WebAuthNFreeAssertion` (CMS), `webauthn!WebAuthNFreeCredentialAttestation` (CMS), `webauthn!WebAuthNGetApiVersionNumber` (CMS), `wofutil!WofIsExternalFile` (CM), `wofutil!WofSetFileDataLocation` (CM)
  * all but XP: `msctf!SetInputScope` (MS), `msctf!SetInputScopes` (S), `ntdll!CsrGetProcessId` (S), `ntdll!DbgUiConvertStateChangeStructure` (S), `ntdll!DbgUiGetThreadDebugObject` (S), `ntdll!DbgUiIssueRemoteBreakin` (S), `ntdll!DbgUiSetThreadDebugObject` (S), `ntdll!NtCreateDebugObject` (S), `ntdll!NtDebugActiveProcess` (S), `ntdll!NtDebugContinue` (S), `ntdll!NtRemoveProcessDebug` (S), `ntdll!NtSetInformationDebugObject` (S), `ntdll!NtWaitForDebugEvent` (S), `ntdll!RtlGetUnloadEventTrace` (S), `verifier!VerifierEnumerateResource` (S)
  * 95, 98: `ntdll!LdrUnloadDll` (S), `ntdll!NtFreeVirtualMemory` (CMS), `ntdll!NtOpenProcessToken` (CMS), `ntdll!NtOpenThreadToken` (CMS), `ntdll!NtProtectVirtualMemory` (CMS), `ntdll!NtQueryInformationToken` (S), `ntdll!NtSetInformationThread` (CMS), `ntdll!NtSystemDebugControl` (S), `ntdll!RtlCreateProcessParameters` (S), `ntdll!RtlCreateUserProcess` (S), `ntdll!RtlDestroyProcessParameters` (S), `ntdll!RtlDosPathNameToNtPathName_U` (S), `ntdll!RtlFindMessage` (S), `winspool!DeviceMode` (S)
  * NT 3.1, NT 3.5, NT 3.51, NT 4.0, 2000, XP: `kernel32!RegCreateKeyExW` (S), `kernel32!RegEnumKeyExW` (S), `kernel32!RegOpenKeyExW` (S), `kernel32!RegQueryInfoKeyW` (S), `kernel32!RegQueryValueExW` (S)
  * NT 3.1, NT 3.5, 95, 98: `gdi32!GdiDllInitialize` (CMS)
  * NT 3.1, NT 3.5, 95, XP: `setupapi!FileExists` (M)
  * NT 3.1, NT 3.5, NT 3.51, 95, 98, 2000, XP: `user32!PrivateKDBreakPoint` (S)
* **looked up, only the answer "not available"**:
  * all: `d3d9!Direct3DCreate9Ex` (S), `d3dcompiler_43!D3DCompile` (CMS), `d3dcompiler_43!D3DDisassemble` (CMS), `dbghelp!EnumerateLoadedModulesW64` (CM), `dbghelp!SymInitializeW` (CM), `qwave!QOSAddSocketToFlow` (MS), `qwave!QOSCloseHandle` (MS), `qwave!QOSCreateHandle` (MS), `qwave!QOSRemoveSocketFromFlow` (MS), `qwave!QOSSetFlow` (MS), `webauthn!WebAuthNAuthenticatorGetAssertion` (CMS), `webauthn!WebAuthNAuthenticatorMakeCredential` (CMS), `webauthn!WebAuthNCancelCurrentOperation` (CMS), `webauthn!WebAuthNGetErrorName` (CMS), `webauthn!WebAuthNIsUserVerifyingPlatformAuthenticatorAvailable` (CMS), `xinput1_4!XInputGetCapabilities` (CMS), `xinput1_4!XInputGetState` (CMS), `xinput1_4!XInputSetState` (CMS)
  * all but XP: `kernel32!DebugActiveProcessStop` (S), `kernel32!DebugBreakProcess` (S), `kernel32!DebugSetProcessKillOnExit` (S), `wlanapi!WlanCloseHandle` (CMS), `wlanapi!WlanConnect` (CMS), `wlanapi!WlanDeleteProfile` (CMS), `wlanapi!WlanDisconnect` (CMS), `wlanapi!WlanEnumInterfaces` (CMS), `wlanapi!WlanGetAvailableNetworkList` (CMS), `wlanapi!WlanGetNetworkBssList` (CMS), `wlanapi!WlanGetProfile` (CMS), `wlanapi!WlanOpenHandle` (CMS), `wlanapi!WlanQueryInterface` (CMS), `wlanapi!WlanRegisterNotification` (CMS), `wlanapi!WlanSaveTemporaryProfile` (CMS), `wlanapi!WlanScan` (CMS), `wlanapi!WlanSetInterface` (CMS), `wlanapi!WlanSetProfile` (CMS)
  * NT 3.1, NT 3.5, NT 3.51, NT 4.0, 95, 98: `advapi32!GetEventLogInformation` (S), `dbghelp!SymGetOptions` (CM), `dbghelp!SymGetSearchPath` (CM), `dbghelp!SymGetSymFromAddr64` (CM), `dbghelp!SymLoadModule64` (CM), `userenv!RefreshPolicy` (CMS)

Reading it: **bound at load, none of the three has a gap on NT 3.1, 3.5, 3.51, 4.0, 2000 and XP any more**, except two device-installation functions only Chromium's own test tool is bound to; Supermium wants five loader functions of NTDLL that 95 and 98 lack (next batch). "Looked up" functions that nobody has are ones a program asks for and does without (GetProcAddress gives NULL, as on Windows 7). Which of the "not available" ones get a real body next: DBGHELP (Wine's, being built), OLEACC (the same), the device functions of SETUPAPI / HID, ETW.

## Numbers
| | |
|---|---|
| programs scanned | 117 of 335 on the list; the fetch goes on with the browsers first |
| batches written | 200-226, about 1000 functions; 213-226 not committed yet (building and testing right now) |
| own test programs on NT 3.1 | TPTEST 149 checks / 0 wrong, NATEST 191 / 0, FHTEST 122 / 0, CFTEST 118 / 0, NFTEST 330 / 3 and APTEST 50 / 3 (corrected since, running again) |
| Wine 11's kernel32 tests on NT 3.1 (failures at the start of the day -> last run) | atom 22 -> 3, codepage 111 -> 99, drive 6 -> 0, environ 137 -> 36, time 415 -> 10, version stopped -> 1, directory 0, toolhelp 0, timer 0; file, path, pipe, process, locale, module, loader, change, heap: read and being worked on |
| tested on 95 / 98 / NT 4.0 / 2000 / XP | nothing yet |

After batch 221, 32-bit, 113 programs ("complete": every function they are bound to at the start is there - not that they run):

| system | programs complete | functions needed that REX has | only "not available" | nobody has | at the first ranking of these programs |
|---|---|---|---|---|---|
| NT 3.1 | 83 of 113 | 5659 | 756 | 1089 | 1423 nobody (109 programs, after 208) |
| NT 3.5 | 77 | 4878 | 744 | 1099 | 1430 |
| NT 3.51 | 87 | 3968 | 728 | 1069 | 1399 |
| NT 4.0 | 83 | 3990 | 669 | 1056 | 1386 |
| 95 | 64 | 5496 | 734 | 1223 | 1560 |
| 98 | 64 | 4084 | 636 | 1203 | 1528 |
| 2000 | 87 | 3175 | 450 | 1005 | 1207 |
| XP | 90 | 2815 | 303 | 940 | 1119 |

## Items
1. Committed: scanner, list, data; batches 200-212.
2. Written since: 213 volumes, 214 time zones, clock, environment strings, 215 DLLs programs are bound to (Restart Manager, access checks, monitors, Direct2D's arithmetic ...), 216 system information, console font, 217 calls queued for a thread (QueueUserAPC on NT 3.x), 218 copying with a report, 219 path names, 220 native folder and file questions, 221 environment variables, 222 access rights, 223 Chrome's, 224 LdrRegisterDllNotification, 225 console colours, 226 DLL folders (AddDllDirectory, LOAD_LIBRARY_SEARCH_...).  NT 3.1's FAT keeps the letters of 8.3 names now ("json" stays "json": Python looks for that).
3. Next: commit and take in master; Wine's DBGHELP, OLEACC, XMLLITE, MLANG, MSCMS, MSDMO into runtime/rosrt; locale functions (the largest group of failures); shell items, XInput, buffered painting, normalisation.

## For the coordinator
* Facts measured on NT 3.1 today: GetEnvironmentVariable of a missing variable gives 0 and leaves the last error unchanged (no ERROR_ENVVAR_NOT_FOUND), SetEnvironmentVariable(name, "") removes the variable; NtNotifyChangeDirectoryFile gives STATUS_NOTIFY_ENUM_DIR and never fills the buffer; no time zone keys in the registry; OpenProcess refuses unknown access bits.

## Before any work
First ranking (8 browsers and mail programs: Firefox 78 / 115 / 153 / 162, Thunderbird 115 / 153, SeaMonkey 2.53, ...), 32-bit, before any work:

| system | programs that find every function they are bound to at the start | functions needed that REX has | only as "not available" | nobody has |
|---|---|---|---|---|
| NT 3.1 | 5 of 8 | 1533 | 118 | 313 |
| NT 3.5 | 5 | 1364 | 128 | 303 |
| NT 3.51 | 5 | 1088 | 114 | 302 |
| NT 4.0 | 5 | 1049 | 114 | 297 |
| 95 | 5 | 1568 | 113 | 345 |
| 98 | 4 | 1199 | 100 | 345 |
| 2000 | 5 | 812 | 78 | 289 |
| XP | 5 | 695 | 64 | 273 |

(Counted from the systems' own export tables, tools/osexp. "Finds every function" says that it loads, not that it runs.)
The numbers of missing functions will grow with the number of programs; the browsers alone are not a fair picture yet.

Top of the list on every system: `WaitOnAddress` / `WakeByAddressSingle` / `WakeByAddressAll` (Rust's standard library, Go, .NET, Visual C++ 2019 and later: programs built with
them do not start without), `GetDpiForMonitor` (shcore), the package functions (`AppPolicyGet...`), `RoOriginateError...` and the Windows Runtime strings, cleanup groups and pools of the thread pool,
`PathCch...`, pointer input. On Windows 95 / 98 also ntdll's file functions (`NtClose`, `NtReadFile`, `NtDuplicateObject`).

