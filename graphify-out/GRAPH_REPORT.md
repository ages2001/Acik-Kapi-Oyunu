# Graph Report - RetroExtender  (2026-12-18)

## Corpus Check
- 210 files · ~568,730 words
- Verdict: corpus is large enough that graph structure adds value.
- Unclassified: 56 file(s) not represented in the graph (top: .INI 33, .ICO 8, .rc 6)
- WARNING: 56 of 274 files seen (20%) have no supported extractor and are missing from this graph entirely. It may look complete while representing only part of the codebase.

## Summary
- 10563 nodes · 30923 edges · 209 communities (183 shown, 26 thin omitted)
- Extraction: 96% EXTRACTED · 4% INFERRED · 0% AMBIGUOUS · INFERRED: 1345 edges (avg confidence: 0.85)
- Token cost: 0 input · 0 output

## Graph Freshness
- Built from commit: `ecb2e335`
- Run `git rev-parse HEAD` and compare to check if the graph is stale.
- Run `graphify update .` after code changes (no API cost).

## Community Hubs (Navigation)
- BOOL
- DWORD
- HRESULT
- shimgen2.c
- PVOID
- LONG
- shimapi16.c
- shimapi45.c
- shimapi53.c
- shimapi2.c
- shimapi24.c
- windows
- shimapi54.c
- shimapi50.c
- rexuni6.c
- shimapi51.c
- shimapi25.c
- rexuni3.c
- shimapi17.c
- shimapi29.c
- shimapi.c
- shimapi21.c
- shimapi13.c
- rexuni2.c
- shimapi6.c
- shimapi49.c
- shimapi30.c
- shimapi37.c
- shimapi14.c
- rexpe.c
- rexuni4.c
- shimapi9.c
- shimapi43.c
- WINAPI
- rexsetup.c
- shimapi36.c
- shimapi48.c
- rexuni.c
- WinMain
- shimapi34.c
- shimapi15.c
- shimgen.c
- shimapi5.c
- shimapi11.c
- shimapi12.c
- shimapi27.c
- rexprop.c
- WINAPI
- shimapi26.c
- shimapi70.c
- rexcore.c
- HANDLE
- shimapi18.c
- rexdwcrt.c
- BOOLEAN
- LPCWSTR
- shimapi20.c
- shimapi71.c
- shimapi19.c
- shimapi38.c
- shimapi22.c
- shimapi35.c
- memset
- WINAPI
- host11
- UINT
- shimapi32.c
- HRESULT
- HDC
- LONG
- os
- DWORD
- LPCWSTR
- DWORD
- PVOID
- WINAPI
- DWORD
- rexhost.h
- shimapi61.c
- LPCSTR
- shimapi44.c
- shimapi31.c
- shimapi42.c
- rexshort.c
- HDC
- shimapi41.c
- LPCWSTR
- shimapi56.c
- shimapi4.c
- guestram.py
- mkicons.py
- WinMain
- shimapi23.c
- UINT
- aw7
- host19
- rexuni7.c
- DWORD
- WINAPI
- HRESULT
- dlgtest.c
- memcpy
- shimapi39.c
- DWORD
- UINT
- shimapi8.c
- subprocess
- debug.h
- shtest.c
- shimapi3.c
- GUID
- shimapi47.c
- struct
- vmtest.py
- shimapi10.c
- HANDLE
- pitest.c
- DWORD
- mkappico.py
- wc2a7
- rex.h
- LPCWSTR
- actest.c
- lvtest.c
- rexdw_trace
- rex_SHGetFolderPathW
- A44_CL
- A44_EPV
- LPCWSTR
- PVOID
- DWORD
- shimapi55.c
- dibbench.c
- RetroExtender tools
- rexdwft.c
- LPCWSTR
- vistest.c
- main
- shimapi7.c
- rexc_CreateWindowExW
- keyed
- rex_SHCreateDirectoryExW
- Changelog
- HWND
- ps_GetValue
- rex_RtlCompareUnicodeString
- rexdw.c
- rexsynct.c
- rexu_GetGlyphOutlineW
- Windows NT 3.1: what REX does differently there
- rex_GetDateFormatA
- rexhash.h
- rex_WSAAddressToStringA
- LONG
- tltest.c
- dktest.c
- NETINFO.cs
- DirectWrite on Windows versions that have none (REXDW.DLL)
- rdtest.c
- RetroExtender (REX)
- rex_CoCreateInstance
- mkflash.py
- UINT
- winlist.c
- README.md
- rex_CryptAcquireContextW
- rex_GetAddrInfoW
- BOOL
- Worked example: packaging real 7-Zip 24.09 with RetroExtender
- RetroExtender runtime packs
- rex_CLSIDFromString
- rex_EnumFontFamiliesExA
- rex_DwmDefWindowProc
- DllMainCRTStartup
- rex_GetWindowRgnBox
- RetroExtender Compatibility Matrix
- Example: Electron applications
- Example: Firefox 115 ESR on Windows 2000 / XP
- Worked example: Adobe Flash Player 32 and 10 through RetroExtender
- Worked example: real Notepad++ 8.6.9 with RetroExtender
- RetroExtender profile format (`.RXP`)
- Testing RetroExtender in QEMU
- rex_ChangeServiceConfig2W
- mkrxa.py
- [0.2.0] - 2026-11-10
- unixlib.h
- rexdw_dbgstr_guid
- rex_CreateProcessAsUserW
- rex_UpdateProcThreadAttribute
- rex_CreateTransaction
- shimhost.h
- ntdetisa.py
- rexg_ImmGetContext
- fetchpacks.sh
- mkdwrite.sh
- rexb_WSAJoinLeaf
- rexg_SetupDiGetClassDevsW
- rexg_ImmGetDefaultIMEWnd
- rexg_LresultFromObject
- mkrelease.sh

## God Nodes (most connected - your core abstractions)
1. `memcpy()` - 259 edges
2. `memset()` - 254 edges
3. `WinMain()` - 49 edges
4. `memcmp()` - 47 edges
5. `host19()` - 45 edges
6. `strlen()` - 43 edges
7. `host43()` - 41 edges
8. `host11()` - 37 edges
9. `wa7()` - 34 edges
10. `wa()` - 31 edges

## Surprising Connections (you probably didn't know these)
- `The TLS problem` --references--> `rexpe_patch_ex2()`  [INFERRED]
  docs/EXAMPLE-FF115.md → src/core/rexpe.c
- `Added` --references--> `rexpe_export_names()`  [INFERRED]
  CHANGELOG.md → src/core/rexpe.c
- `Pack descriptor (implemented)` --references--> `apply_packs()`  [INFERRED]
  docs/RUNTIME-PACKS.md → src/setup/rexsetup.c
- `Added` --references--> `RexHostVersion()`  [INFERRED]
  CHANGELOG.md → src/core/rexcore.c
- `The image loader` --references--> `rexpe_set_iatrel()`  [INFERRED]
  docs/NT31-NOTES.md → src/core/rexpe.c

## Import Cycles
- None detected.

## Communities (209 total, 26 thin omitted)

### Community 0 - "BOOL"
Cohesion: 0.00
Nodes (994): rexb_AcceptEx(), rexb_AccessCheckByType(), rexb_AccessCheckByTypeAndAuditAlarmA(), rexb_AccessCheckByTypeResultListAndAuditAlarmByHandleA(), rexb_AccessCheckByTypeResultListAndAuditAlarmByHandleW(), rexb_AccessCheckByTypeResultListAndAuditAlarmW(), rexb_AddAccessAllowedObjectAce(), rexb_AddAccessDeniedObjectAce() (+986 more)

### Community 1 - "DWORD"
Cohesion: 0.00
Nodes (993): rexb_AccessCheckByTypeAndAuditAlarmW(), rexb_AccessCheckByTypeResultList(), rexb_AccessCheckByTypeResultListAndAuditAlarmA(), rexb_AddClipboardFormatListener(), rexb_AddIPAddress(), rexb_AddMandatoryAce(), rexb_AddPrinterDriverExA(), rexb_AddSecureMemoryCacheCallback() (+985 more)

### Community 2 - "HRESULT"
Cohesion: 0.00
Nodes (727): rexb_AccessibleObjectFromEvent(), rexb_AccessibleObjectFromPoint(), rexb_ApplicationRecoveryInProgress(), rexb_AssocCreateForClasses(), rexb_AssocGetDetailsOfPropKey(), rexb_AsyncInstallDistributionUnit(), rexb_AVIBuildFilterA(), rexb_AVIBuildFilterW() (+719 more)

### Community 3 - "shimgen2.c"
Cohesion: 0.00
Nodes (716): rexb_AccessibleChildren(), rexb_AddFontResourceExA(), rexb_ApplySnapshotVhdSet(), rexb_AttachVirtualDisk(), rexb_AVIFileOpenW(), rexb_AVIFileWriteData(), rexb_AVIStreamReadData(), rexb_BreakMirrorVirtualDisk() (+708 more)

### Community 4 - "PVOID"
Cohesion: 0.01
Nodes (313): rexb_AVIStreamGetFrame(), rexb_AVIStreamGetFrameOpen(), rexb_AvSetMmMaxThreadCharacteristicsA(), rexb_AvSetMmMaxThreadCharacteristicsW(), rexb_BeginBufferedPaint(), rexb_CertAlgIdToOID(), rexb_CertCreateContext(), rexb_CertCreateCRLContext() (+305 more)

### Community 5 - "LONG"
Cohesion: 0.01
Nodes (307): rexb_AcceptSecurityContext(), rexb_AddCredentialsA(), rexb_AddCredentialsW(), rexb_AddSecurityPackageA(), rexb_AddSecurityPackageW(), rexb_ApplyControlToken(), rexb_BCryptAddContextFunction(), rexb_BCryptConfigureContext() (+299 more)

### Community 6 - "shimapi16.c"
Cohesion: 0.05
Nodes (109): aar_AddRef(), aar_Clear(), aar_QI(), aar_QueryAppIsDefault(), aar_QueryAppIsDefaultAll(), aar_QueryCurrentDefault(), aar_Release(), aar_SetAppAsDefault() (+101 more)

### Community 7 - "shimapi45.c"
Cohesion: 0.05
Nodes (97): memcmp(), addref45(), at_AddRef(), at_Compare(), at_CompareItem(), at_CopyAllItems(), at_DeleteAllItems(), at_DeleteItem() (+89 more)

### Community 8 - "shimapi53.c"
Cohesion: 0.05
Nodes (81): How it differs from Wine's build, strcat(), strcpy(), strlen(), add_path(), add_registered(), be16(), be32() (+73 more)

### Community 9 - "shimapi2.c"
Cohesion: 0.05
Nodes (76): rexl_casp(), cv_sleep(), cv_user_lock(), cv_user_unlock(), l2n_cb(), lcid_name_a(), once_begin(), once_cas() (+68 more)

### Community 10 - "shimapi24.c"
Cohesion: 0.07
Nodes (77): ace24(), adv24(), end24(), fail24(), get_entries(), getacl24(), getsid24(), is9x24() (+69 more)

### Community 11 - "windows"
Cohesion: 0.03
Nodes (46): list(), main(), stream(), ws(), dumpw(), main(), one(), main() (+38 more)

### Community 12 - "shimapi54.c"
Cohesion: 0.06
Nodes (74): cbk54(), choose54(), choose54run(), convert54(), drvdet54(), fdname54(), fmt54(), fmtdet54() (+66 more)

### Community 13 - "shimapi50.c"
Cohesion: 0.07
Nodes (77): a2w50(), alloc50(), attr50(), browse50(), callback50(), cb50(), dlg50(), draw50() (+69 more)

### Community 14 - "rexuni6.c"
Cohesion: 0.06
Nodes (62): aw6(), elw_cb(), rexu_BuildTrusteeWithSidW(), rexu_CallNamedPipeW(), rexu_ChangeServiceConfigW(), rexu_CloseServiceHandle(), rexu_CreateNamedPipeW(), rexu_CreateProcessAsUserW() (+54 more)

### Community 15 - "shimapi51.c"
Cohesion: 0.06
Nodes (81): a2w51(), a_add(), a_getargs(), a_getdesc(), a_getdir(), a_gethot(), a_geticon(), a_getidl() (+73 more)

### Community 16 - "shimapi25.c"
Cohesion: 0.06
Nodes (63): al25(), buildmenu25(), cc25(), ccload25(), ccname25(), classic25(), dialog25(), face25() (+55 more)

### Community 17 - "rexuni3.c"
Cohesion: 0.07
Nodes (60): aw(), lf_w2a(), move_a(), p32(), rexu_CompareStringW(), rexu_CopyFileExW(), rexu_CreateEventW(), rexu_CreateFileMappingW() (+52 more)

### Community 18 - "shimapi17.c"
Cohesion: 0.06
Nodes (61): rexsh_dispdc_override(), by_bm(), by_dc(), conv17(), free17(), getobj17(), hdr17(), hdr32_17() (+53 more)

### Community 19 - "shimapi29.c"
Cohesion: 0.08
Nodes (67): rexpid_flip(), rexpid_on(), base_of(), collect_heaps(), collect_mods(), collect_procs(), dos_to_device(), heap_fill() (+59 more)

### Community 20 - "shimapi.c"
Cohesion: 0.05
Nodes (53): host40(), jcreate(), jfind(), jflags(), jkill(), jlock(), jpost(), jreap() (+45 more)

### Community 21 - "shimapi21.c"
Cohesion: 0.07
Nodes (62): rex_VariantCopy(), ask21(), del_tree21(), exists21(), fop21(), fresh21(), host21(), isdir21() (+54 more)

### Community 22 - "shimapi13.c"
Cohesion: 0.07
Nodes (61): fb_cur(), fb_exit(), fb_init(), fb_mark(), fb_new(), fb_own(), fb_seh(), fb_tib() (+53 more)

### Community 23 - "rexuni2.c"
Cohesion: 0.07
Nodes (48): a2w(), is_intres(), low_resid(), msg_w2a_send(), rexu_CallWindowProcW(), rexu_CharLowerW(), rexu_CharNextW(), rexu_CharPrevW() (+40 more)

### Community 24 - "shimapi6.c"
Cohesion: 0.07
Nodes (60): arm_thread(), due_ms(), map_query(), nt_fail(), proc6(), ps_image_a(), ps_mapped_a(), ps_modname_a() (+52 more)

### Community 25 - "shimapi49.c"
Cohesion: 0.07
Nodes (48): addref49(), clsid49(), der49(), guid49(), hexv49(), host49(), inproc49(), keep49() (+40 more)

### Community 26 - "shimapi30.c"
Cohesion: 0.12
Nodes (63): rexl_proc(), alive30(), async30(), complete30(), error30(), ev30(), finish30(), first30() (+55 more)

### Community 27 - "shimapi37.c"
Cohesion: 0.06
Nodes (45): addctr37(), cpu_times37(), ft37(), host37(), pc37(), pq37(), rex_AcquireCredentialsHandleW(), rex_CryptCATAdminEnumCatalogFromHash() (+37 more)

### Community 28 - "shimapi14.c"
Cohesion: 0.07
Nodes (53): chg14(), cur_mode14(), cur_mode14a(), host14(), is_nt14(), p14(), rex_AddFontResourceExW(), rex_AnimateWindow() (+45 more)

### Community 29 - "rexpe.c"
Cohesion: 0.07
Nodes (64): [0.1.0] - 2026-11-10, Added, Known gaps / next, Detection, profiles, install, RetroExtender architecture, The import-table rewrite (`src/core/rexpe.c`), The load-time problem, The runtime (`src/core/rexcore.c`) (+56 more)

### Community 30 - "rexuni4.c"
Cohesion: 0.08
Nodes (46): aw4(), intres(), lf_a2w(), lf_w2a4(), mii_has_text(), mii_w2a(), resname(), rexu_AppendMenuW() (+38 more)

### Community 31 - "shimapi9.c"
Cohesion: 0.06
Nodes (62): rex_BeginPanningFeedback(), rex_ChangeWindowMessageFilterEx(), rex_CreateDXGIFactory(), rex_CreateDXGIFactory1(), rex_CreateMemoryResourceNotification(), rex_CredFree(), rex_D3D11CreateDevice(), rex_DeleteProcThreadAttributeList() (+54 more)

### Community 32 - "shimapi43.c"
Cohesion: 0.12
Nodes (56): begin43(), byidx43(), byluid43(), famok43(), host43(), isv4_43(), lkown43(), lock43() (+48 more)

### Community 33 - "WINAPI"
Cohesion: 0.04
Nodes (53): host12(), p12(), rex_AddAccessAllowedAceEx(), rex_AddAccessDeniedAceEx(), rex_CoSetProxyBlanket(), rex_DeleteTimerQueueTimer(), rex_GdiGetCodePage(), rex_GetCharWidthInfo() (+45 more)

### Community 34 - "rexsetup.c"
Cohesion: 0.08
Nodes (57): rexh_subsys_max(), rexl_strnicmp(), rex_basename(), rex_dirname(), rex_ends_with(), rex_path_join(), rex_replace_ext(), rex_stricmp() (+49 more)

### Community 35 - "shimapi36.c"
Cohesion: 0.08
Nodes (51): a2w36(), attrs36(), lw36(), match36(), ms_AddRef(), ms_Clone(), ms_Commit(), ms_CopyTo() (+43 more)

### Community 36 - "shimapi48.c"
Cohesion: 0.07
Nodes (37): adv48(), explicit_name(), later_priv48(), rex_BuildExplicitAccessWithNameA(), rex_BuildExplicitAccessWithNameW(), rex_BuildTrusteeWithNameA(), rex_BuildTrusteeWithNameW(), rex_BuildTrusteeWithSidA() (+29 more)

### Community 37 - "rexuni.c"
Cohesion: 0.09
Nodes (41): a2w(), DllMain(), fd_a2w(), is_ntcv(), ntcv_installdate(), outw_path(), rexu_CopyFileW(), rexu_CreateDirectoryW() (+33 more)

### Community 38 - "WinMain"
Cohesion: 0.07
Nodes (42): rex_ci_eq(), rex_dup(), rex_ini, rex_ini_free(), rex_ini_get(), rex_ini_get_bool(), rex_ini_get_long(), rex_ini_load() (+34 more)

### Community 39 - "shimapi34.c"
Cohesion: 0.08
Nodes (33): btntext34(), build34(), cancancel34(), cb34(), center34(), click34(), commons34(), ctl34() (+25 more)

### Community 40 - "shimapi15.c"
Cohesion: 0.08
Nodes (36): host15(), m15_alloc(), m15_did(), m15_free(), m15_min(), m15_qi(), m15_realloc(), m15_ref() (+28 more)

### Community 41 - "shimgen.c"
Cohesion: 0.06
Nodes (60): rexg_CertCloseStore(), rexg_CertDuplicateCertificateContext(), rexg_CertFindCertificateInStore(), rexg_CertFreeCertificateContext(), rexg_CertOpenStore(), rexg_CM_Get_Device_IDW(), rexg_CryptImportPublicKeyInfo(), rexg_CryptMsgClose() (+52 more)

### Community 42 - "shimapi5.c"
Cohesion: 0.10
Nodes (41): rex_CloseThemeData(), rex_DrawThemeBackground(), rex_DrawThemeBackgroundEx(), rex_DrawThemeEdge(), rex_DrawThemeIcon(), rex_DrawThemeParentBackground(), rex_DrawThemeParentBackgroundEx(), rex_DrawThemeText() (+33 more)

### Community 43 - "shimapi11.c"
Cohesion: 0.10
Nodes (43): hnt_learn(), hnt_query(), hnt_replace(), ht9_entry(), ht9_fits(), ht9_learn(), pend11(), plock11() (+35 more)

### Community 44 - "shimapi12.c"
Cohesion: 0.07
Nodes (36): fmt12(), im_alloc(), im_did(), im_free(), im_min(), im_qi(), im_realloc(), im_ref() (+28 more)

### Community 45 - "shimapi27.c"
Cohesion: 0.09
Nodes (31): rexsh_apt_init(), rexsh_start_init(), alive27(), find27(), fix27(), fonts27(), get27(), host27() (+23 more)

### Community 46 - "rexprop.c"
Cohesion: 0.09
Nodes (23): calloc(), CF_AddRef(), CF_CreateInstance(), CF_LockServer(), CF_QI(), CF_Release(), DllCanUnloadNow(), DllGetClassObject() (+15 more)

### Community 47 - "WINAPI"
Cohesion: 0.06
Nodes (30): rex_AreFileApisANSI(), rex_DisableThreadLibraryCalls(), rex_FreeEnvironmentStringsA(), rex_FreeEnvironmentStringsW(), rex_FreeLibraryAndExitThread(), rex_GetDiskFreeSpaceExA(), rex_GetDiskFreeSpaceExW(), rex_GetFileAttributesExA() (+22 more)

### Community 48 - "shimapi26.c"
Cohesion: 0.11
Nodes (36): old26(), pre26a(), pre26w(), rex_CopyFileA(), rex_CopyFileW(), rex_CreateDirectoryA(), rex_CreateDirectoryExW(), rex_CreateDirectoryW() (+28 more)

### Community 49 - "shimapi70.c"
Cohesion: 0.12
Nodes (30): host70(), open70(), rex_ImmCreateIMCC(), rex_ImmDestroyIMCC(), rex_ImmGetIMCCLockCount(), rex_ImmGetIMCCSize(), rex_ImmGetIMCLockCount(), rex_ImmLockIMC() (+22 more)

### Community 50 - "rexcore.c"
Cohesion: 0.09
Nodes (30): apply_spoof_osviA(), base_osvi_a(), crash_init(), DllMain(), ex_tail(), fill_peb(), hang_init(), hang_note_thread() (+22 more)

### Community 51 - "HANDLE"
Cohesion: 0.06
Nodes (33): exec_state(), folder_path(), proc9(), rex_AvRevertMmThreadCharacteristics(), rex_AvSetMmThreadPriority(), rex_CancelIoEx(), rex_CancelSynchronousIo(), rex_CloseGestureInfoHandle() (+25 more)

### Community 52 - "shimapi18.c"
Cohesion: 0.15
Nodes (22): cmap12(), cmap4(), eto_glyphs(), font18(), g2u18(), load18(), lock18(), map18() (+14 more)

### Community 53 - "rexdwcrt.c"
Cohesion: 0.08
Nodes (28): digit_of(), fmt_fixed(), fmt_put(), fold(), qsort(), rexdw_swprintf(), rexdw_vsnprintf(), sift() (+20 more)

### Community 54 - "BOOLEAN"
Cohesion: 0.05
Nodes (42): rexb_AuditComputeEffectivePolicyBySid(), rexb_AuditComputeEffectivePolicyByToken(), rexb_AuditEnumerateCategories(), rexb_AuditEnumeratePerUserPolicy(), rexb_AuditEnumerateSubCategories(), rexb_AuditLookupCategoryGuidFromCategoryId(), rexb_AuditLookupCategoryIdFromCategoryGuid(), rexb_AuditLookupCategoryNameA() (+34 more)

### Community 55 - "LPCWSTR"
Cohesion: 0.08
Nodes (29): alg_from_name(), audiotask9(), del_tree(), is_nt(), lcid9(), mmcss9(), rex_AvSetMmThreadCharacteristicsA(), rex_AvSetMmThreadCharacteristicsW() (+21 more)

### Community 56 - "shimapi20.c"
Cohesion: 0.18
Nodes (32): area20(), bar20(), box20(), caption20(), check20(), checkbox20(), cross20(), diag20() (+24 more)

### Community 57 - "shimapi71.c"
Cohesion: 0.14
Nodes (24): clsid71(), delkey71(), guidstr71(), host71(), rex_CStdStubBuffer_AddRef(), rex_CStdStubBuffer_Connect(), rex_CStdStubBuffer_CountRefs(), rex_CStdStubBuffer_DebugServerQueryInterface() (+16 more)

### Community 58 - "shimapi19.c"
Cohesion: 0.12
Nodes (31): nt3minor19(), rex_CoFileTimeNow(), rex_D3DPERF_EndEvent(), rex_D3DPERF_GetStatus(), rex_DirectDrawCreate(), rex_DirectDrawCreateClipper(), rex_DirectDrawCreateEx(), rex_DirectDrawEnumerateA() (+23 more)

### Community 59 - "shimapi38.c"
Cohesion: 0.16
Nodes (22): a2w38(), acl38(), host38(), is38(), mksid38(), put38(), rex_ConvertSecurityDescriptorToStringSecurityDescriptorA(), rex_ConvertSecurityDescriptorToStringSecurityDescriptorW() (+14 more)

### Community 60 - "shimapi22.c"
Cohesion: 0.16
Nodes (22): atext22(), cut22(), emu22(), endell22(), ex22(), fit22(), format22(), free22() (+14 more)

### Community 61 - "shimapi35.c"
Cohesion: 0.13
Nodes (24): battery35(), cpuid1_edx35(), cpuid_ok35(), gdup35(), host35(), mhz35(), part35(), power35() (+16 more)

### Community 62 - "memset"
Cohesion: 0.16
Nodes (30): rexl_strcpyn(), memset(), a2w43(), add43(), best43(), byname43(), classful43(), fixedinfo43() (+22 more)

### Community 63 - "WINAPI"
Cohesion: 0.14
Nodes (26): rex_CertFindChainInStore(), rex_CertFreeCertificateChain(), rex_CertGetCertificateChain(), rex_CertGetNameStringA(), rex_CertGetNameStringW(), rex_CreateRestrictedToken(), rex_CryptQueryObject(), rex_GetTraceLoggerHandle() (+18 more)

### Community 64 - "host11"
Cohesion: 0.09
Nodes (30): host11(), is_nt11(), p11(), rex_CancelIo(), rex_CoCreateGuid(), rex_CoInitialize(), rex_CoInitializeEx(), rex_CoTaskMemAlloc() (+22 more)

### Community 65 - "UINT"
Cohesion: 0.09
Nodes (24): find12(), mflags12(), rex_CheckMenuRadioItem(), rex_ChildWindowFromPointEx(), rex_CoLockObjectExternal(), rex_FlashWindowEx(), rex_GetComboBoxInfo(), rex_GetMenuDefaultItem() (+16 more)

### Community 66 - "shimapi32.c"
Cohesion: 0.15
Nodes (22): dosof32(), find32(), forget32(), give32(), is9x32(), known32(), note32(), ntname32() (+14 more)

### Community 67 - "HRESULT"
Cohesion: 0.09
Nodes (30): ac_GetBufferSize(), ac_GetBufferSizeLimits(), ac_GetCurrentPadding(), ac_GetDevicePeriod(), ac_GetStreamLatency(), ac_IsOffloadCapable(), ac_Reset(), ac_SetClientProperties() (+22 more)

### Community 68 - "HDC"
Cohesion: 0.13
Nodes (24): fe12(), grab12(), grab_scaled12(), impl12_DrawEdge(), impl12_DrawFrameControl(), impl12_DrawStateW(), impl12_DrawTextExW(), impl12_GdiAlphaBlend() (+16 more)

### Community 69 - "LONG"
Cohesion: 0.20
Nodes (20): adv_fn(), nt3_host(), pre_xp(), reg_create(), reg_ekey(), reg_eval(), reg_qinfo(), reg_qval() (+12 more)

### Community 70 - "os"
Cohesion: 0.14
Nodes (13): main(), main(), scan(), cmd(), main(), names(), stubs(), check() (+5 more)

### Community 71 - "DWORD"
Cohesion: 0.12
Nodes (21): hang_dump(), hang_one(), hang_thread(), hang_thread9x(), modof(), my_GetVersion(), old_nt(), rexc_CoCreateInstance() (+13 more)

### Community 72 - "LPCWSTR"
Cohesion: 0.11
Nodes (20): dm7(), rexu_BuildCommDCBW(), rexu_CopyEnhMetaFileW(), rexu_CopyMetaFileW(), rexu_CreateDCW(), rexu_CreateEnhMetaFileW(), rexu_CreateICW(), rexu_EnumDisplaySettingsW() (+12 more)

### Community 73 - "DWORD"
Cohesion: 0.13
Nodes (26): b2s(), b2s_api(), cfail(), chash(), cprov(), hexv(), pton4(), pton6() (+18 more)

### Community 74 - "PVOID"
Cohesion: 0.15
Nodes (23): rxh_block(), rxh_final(), rxh_init(), rxh_size(), rxh_update(), hmac_pad(), rex_BCryptCloseAlgorithmProvider(), rex_BCryptCreateHash() (+15 more)

### Community 75 - "WINAPI"
Cohesion: 0.13
Nodes (21): rexu_CharLowerBuffW(), rexu_CharUpperBuffW(), rexu_CreateFontW(), rexu_DdeCreateStringHandleW(), rexu_DdeInitializeW(), rexu_DdeQueryStringW(), rexu_FoldStringW(), rexu_GetClipboardFormatNameW() (+13 more)

### Community 76 - "DWORD"
Cohesion: 0.11
Nodes (22): a2w12(), al12(), disp12a(), free12(), rex_CharPrevExA(), rex_CompareStringA(), rex_ConvertDefaultLocale(), rex_CreateDCA() (+14 more)

### Community 77 - "rexhost.h"
Cohesion: 0.13
Nodes (28): Added, rexh_9x_ports(), rexh_9x_stub(), rexh_devpath(), rexh_dibsync(), rexh_dispdc(), rexh_glyphs(), rexh_has_dll() (+20 more)

### Community 78 - "shimapi61.c"
Cohesion: 0.14
Nodes (14): a2w61(), done61(), dq_free61(), fixed61(), host61(), lock61(), put61(), put_li61() (+6 more)

### Community 79 - "LPCSTR"
Cohesion: 0.16
Nodes (25): child_exe_a(), follow_child_w(), follow_dll_a(), follow_on(), follow_pre_dll_a(), follow_prep_a(), follow_shell_a(), follow_shell_w() (+17 more)

### Community 80 - "shimapi44.c"
Cohesion: 0.17
Nodes (26): ac_AddRef(), ac_GetService(), ac_Release(), as_AddRef(), as_Release(), cc_AddRef(), cc_Release(), ck_AddRef() (+18 more)

### Community 81 - "shimapi31.c"
Cohesion: 0.16
Nodes (12): finish31(), ft2li31(), host31(), rex_CertVerifyTimeValidity(), rex_GetNameInfoW(), rex_NtDeleteKey(), rex_NtQueryInformationFile(), rex_NtSetInformationFile() (+4 more)

### Community 82 - "shimapi42.c"
Cohesion: 0.17
Nodes (17): cmp42(), complete42(), crapc42(), diff42(), find42(), freelist42(), list42(), rec42() (+9 more)

### Community 83 - "rexshort.c"
Cohesion: 0.10
Nodes (14): dde_cb(), dde_exec(), rex_desktop_dir(), rex_make_lnk(), rex_progman_additem(), rex_progman_begin(), rex_progman_delgroup(), rex_progman_end() (+6 more)

### Community 84 - "HDC"
Cohesion: 0.12
Nodes (14): rexu_DefFrameProcW(), rexu_DefMDIChildProcW(), rexu_DrawStateW(), rexu_EnumFontFamiliesW(), rexu_GetCharWidthW(), rexu_GetKeyNameTextW(), rexu_GetTextExtentExPointW(), rexu_GetTextExtentPointW() (+6 more)

### Community 85 - "shimapi41.c"
Cohesion: 0.20
Nodes (13): bmpfile41(), build41(), host41(), icofile41(), icores41(), load41(), pick41(), readfile41() (+5 more)

### Community 86 - "LPCWSTR"
Cohesion: 0.18
Nodes (24): memmove(), aw11(), pa11(), pathname11(), rex_GetFileAttributesExW(), rex_GetLongPathNameW(), rex_GetShortPathNameW(), rex_lstrcpynW() (+16 more)

### Community 87 - "shimapi56.c"
Cohesion: 0.18
Nodes (13): host56(), rex_AcquireCredentialsHandleA(), rex_CreateAppContainerProfile(), rex_DeleteAppContainerProfile(), rex_DeriveAppContainerSidFromAppContainerName(), rex_GetAppContainerFolderPath(), rex_GetCurrentApplicationUserModelId(), rex_GetCurrentPackageFamilyName() (+5 more)

### Community 88 - "shimapi4.c"
Cohesion: 0.15
Nodes (17): proc(), rex_AddVectoredExceptionHandler(), rex_getnameinfo(), rex_InterlockedFlushSList(), rex_InterlockedPopEntrySList(), rex_InterlockedPushEntrySList(), rex_QueryDepthSList(), rex_RemoveVectoredExceptionHandler() (+9 more)

### Community 89 - "guestram.py"
Cohesion: 0.12
Nodes (7): load_sym(), main(), Mods, qmp(), cmd(), Ram, main()

### Community 90 - "mkicons.py"
Cohesion: 0.08
Nodes (19): runs-on, steps, jobs, cross-build, name, on, pull_request, push (+11 more)

### Community 91 - "WinMain"
Cohesion: 0.12
Nodes (12): strrchr(), ascii(), clear(), differ(), grab(), WinMain(), add(), cases() (+4 more)

### Community 92 - "shimapi23.c"
Cohesion: 0.19
Nodes (15): answer23(), big23(), enum23(), get23(), host23(), rex_SystemParametersInfoA(), rex_SystemParametersInfoW(), scalable23() (+7 more)

### Community 93 - "UINT"
Cohesion: 0.08
Nodes (24): rexb_joyConfigChanged(), rexb_joyGetPosEx(), rexb_midiConnect(), rexb_midiDisconnect(), rexb_midiStreamClose(), rexb_midiStreamOpen(), rexb_midiStreamOut(), rexb_midiStreamPause() (+16 more)

### Community 94 - "aw7"
Cohesion: 0.13
Nodes (14): aw7(), fe7(), feex7(), lfa2w(), lfw2a(), rexu_DragQueryFileW(), rexu_EnumFontFamiliesExW(), rexu_FindExecutableW() (+6 more)

### Community 95 - "host19"
Cohesion: 0.16
Nodes (17): host19(), p19(), rex_CoGetCurrentProcess(), rex_GetModuleInformation(), rex_GetWindowSubclass(), rex_ImageNtHeader(), rex_RemoveWindowSubclass(), rex_SetWindowSubclass() (+9 more)

### Community 96 - "rexuni7.c"
Cohesion: 0.17
Nodes (14): rexu_BeginUpdateResourceW(), rexu_CharToOemBuffW(), rexu_EndUpdateResourceW(), rexu_EnumResourceLanguagesW(), rexu_EnumResourceNamesW(), rexu_EnumResourceTypesW(), rexu_GlobalAddAtomW(), rexu_GlobalFindAtomW() (+6 more)

### Community 97 - "DWORD"
Cohesion: 0.22
Nodes (15): is9x26(), pos26(), rex_CloseHandle(), rex_ConnectNamedPipe(), rex_DeviceIoControl(), rex_ReadFile(), rex_WriteFile(), rw9x() (+7 more)

### Community 98 - "WINAPI"
Cohesion: 0.12
Nodes (15): rex_ActivateActCtx(), rex_AddRefActCtx(), rex_CoGetContextToken(), rex_CoGetInterceptor(), rex_CoGetInterceptorFromTypeInfo(), rex_CreateActCtxA(), rex_CreateActCtxW(), rex_DeactivateActCtx() (+7 more)

### Community 99 - "HRESULT"
Cohesion: 0.08
Nodes (23): rexg_AccessibleObjectFromWindow(), rexg_CoAllowSetForegroundWindow(), rexg_CoCreateFreeThreadedMarshaler(), rexg_CoGetCallerTID(), rexg_CoInitializeSecurity(), rexg_CoRegisterChannelHook(), rexg_CreateStdDispatch(), rexg_DispGetIDsOfNames() (+15 more)

### Community 100 - "dlgtest.c"
Cohesion: 0.19
Nodes (12): al(), dlgex(), dlgold(), dp(), dump(), kid(), menuex(), menuold() (+4 more)

### Community 101 - "memcpy"
Cohesion: 0.19
Nodes (16): memcpy(), callrow43(), complete43(), fire43(), fwrow2_43(), gaa43(), ifirow43(), ifrow43() (+8 more)

### Community 102 - "shimapi39.c"
Cohesion: 0.25
Nodes (12): ctr39(), hmac39(), host39(), keyfile39(), keys39(), mem39(), memkey39(), random39() (+4 more)

### Community 103 - "DWORD"
Cohesion: 0.12
Nodes (15): cmp10(), rex_AllowSetForegroundWindow(), rex_CryptAcquireCertificatePrivateKey(), rex_GetVolumePathNameW(), rex_NetUserGetInfo(), rex_ProcessIdToSessionId(), rex_QueryServiceStatusEx(), rex_RegisterTraceGuidsW() (+7 more)

### Community 104 - "UINT"
Cohesion: 0.15
Nodes (19): co_Item(), dev_make44(), devid44(), dv_GetId(), en_AddRef(), en_EnumAudioEndpoints(), en_GetDefaultAudioEndpoint(), en_GetDevice() (+11 more)

### Community 105 - "shimapi8.c"
Cohesion: 0.17
Nodes (12): has_cpuid(), os_saves_xmm(), rex_cpuid(), rex_DnsFree(), rex_IsProcessorFeaturePresent(), rex_LsaAddAccountRights(), rex_LsaClose(), rex_LsaFreeMemory() (+4 more)

### Community 106 - "subprocess"
Cohesion: 0.19
Nodes (10): expected(), implemented(), main(), main(), prototypes(), rule(), stdcall_sizes(), generate() (+2 more)

### Community 107 - "debug.h"
Cohesion: 0.15
Nodes (15): debugstr_a(), debugstr_an(), debugstr_fourcc(), debugstr_w(), debugstr_wn(), wine_dbgstr_a(), wine_dbgstr_longlong(), wine_dbgstr_point() (+7 more)

### Community 108 - "shtest.c"
Cohesion: 0.17
Nodes (11): bcb(), f_create(), f_lock(), fn(), folder(), info(), main(), o_add() (+3 more)

### Community 109 - "shimapi3.c"
Cohesion: 0.18
Nodes (11): rex_BeginBufferedAnimation(), rex_BufferedPaintInit(), rex_BufferedPaintRenderAnimation(), rex_BufferedPaintStopAllAnimations(), rex_BufferedPaintUnInit(), rex_DrawThemeTextEx(), rex_DwmExtendFrameIntoClientArea(), rex_DwmIsCompositionEnabled() (+3 more)

### Community 110 - "GUID"
Cohesion: 0.17
Nodes (21): ac_QI(), as_QI(), cc_QI(), ck_QI(), cl_make44(), cl_qi(), dv_Activate(), dv_QI() (+13 more)

### Community 111 - "shimapi47.c"
Cohesion: 0.21
Nodes (13): copy50(), find50(), rex_PathCombineA(), rex_PathRemoveFileSpecA(), rex_SHCopyKeyA(), rex_SHDeleteKeyA(), rex_StrStrA(), rex_StrStrIA() (+5 more)

### Community 112 - "struct"
Cohesion: 0.19
Nodes (11): Bits, bits_rect(), build(), cstr(), edit_text(), matrix(), push(), rect_shape() (+3 more)

### Community 113 - "vmtest.py"
Cohesion: 0.19
Nodes (8): main(), shot(), main(), Mt, part_offset(), Qmp, screen_sig(), sig_close()

### Community 114 - "shimapi10.c"
Cohesion: 0.12
Nodes (12): rex_CheckTokenMembership(), rex_GlobalMemoryStatusEx(), rex_LockSetForegroundWindow(), rex_memcmp(), rex_memcpy(), rex_memmove(), rex_memset(), rex_RtlGetVersion() (+4 more)

### Community 115 - "HANDLE"
Cohesion: 0.10
Nodes (20): rexb_CreateFile2(), rexb_CreateFileTransactedA(), rexb_CreateFileTransactedW(), rexb_FindFirstFileNameTransactedW(), rexb_FindFirstFileNameW(), rexb_FindFirstFileTransactedA(), rexb_FindFirstFileTransactedW(), rexb_FindFirstPrinterChangeNotification() (+12 more)

### Community 116 - "pitest.c"
Cohesion: 0.24
Nodes (13): bind_all(), child_main(), E(), echo_thread(), fn(), main(), okerr(), ov_read() (+5 more)

### Community 117 - "DWORD"
Cohesion: 0.17
Nodes (15): ac_GetCurrentSharedModeEnginePeriod(), ac_GetMixFormat(), ac_GetSharedModeEnginePeriod(), ac_Initialize(), ac_InitializeSharedAudioStream(), ac_IsFormatSupported(), ck_GetCharacteristics(), devfmt44() (+7 more)

### Community 118 - "mkappico.py"
Cohesion: 0.15
Nodes (8): JINFO, add_red_x(), best_image(), main(), main_icon_ico(), plain_icon(), write_16c(), write_ico()

### Community 119 - "wc2a7"
Cohesion: 0.13
Nodes (12): a2wc7(), rexu_CopyAcceleratorTableW(), rexu_CreateAcceleratorTableW(), rexu_GetCharABCWidthsFloatW(), rexu_GetCharABCWidthsW(), rexu_GetClassInfoExW(), rexu_IsCharAlphaNumericW(), rexu_IsCharAlphaW() (+4 more)

### Community 120 - "rex.h"
Cohesion: 0.16
Nodes (11): rex_shell_t, rex_tier_t, rexl_cas(), rexl_cs_once_(), rexl_disable_thread_calls(), rexl_get_version_ex(), rex_detect_shell(), rex_detect_tier() (+3 more)

### Community 121 - "LPCWSTR"
Cohesion: 0.14
Nodes (15): child_args_w(), conv_init(), env_fix(), has_dir_w(), nt3x(), rexc_CreateProcessW(), rexc_GetEnvironmentVariableA(), rexc_GetEnvironmentVariableW() (+7 more)

### Community 122 - "actest.c"
Cohesion: 0.16
Nodes (8): dcb(), fcb(), fn(), main(), dumpw(), main(), prep(), report()

### Community 123 - "lvtest.c"
Cohesion: 0.16
Nodes (7): inked(), mklist(), probe(), pump(), report(), WinMain(), wp()

### Community 124 - "rexdw_trace"
Cohesion: 0.17
Nodes (7): rexdw_trace(), t_Get_Glyph(), t_Load_Glyph(), t_New_Memory_Face(), t_New_Size(), t_Outline_Get_Bitmap(), t_Set_Pixel_Sizes()

### Community 125 - "rex_SHGetFolderPathW"
Cohesion: 0.22
Nodes (13): h10(), p10(), profile10(), profret10A(), profret10W(), rex_GetComputerNameExA(), rex_GetProfilesDirectoryA(), rex_GetProfilesDirectoryW() (+5 more)

### Community 126 - "A44_CL"
Cohesion: 0.18
Nodes (13): ac_Stop(), capture_block44(), ck_GetDevicePosition(), ck_GetFrequency(), ck_GetPosition(), cl_halt(), clamp16(), conv_in44() (+5 more)

### Community 127 - "A44_EPV"
Cohesion: 0.17
Nodes (17): db44(), ev_AddRef(), ev_apply(), ev_GetChDb(), ev_GetChScalar(), ev_GetMasterDb(), ev_GetMasterScalar(), ev_GetRange() (+9 more)

### Community 128 - "LPCWSTR"
Cohesion: 0.17
Nodes (12): disp12w(), icon12(), impl12_DrawIconEx(), resize12(), rex_CopyImage(), rex_CreateDCW(), rex_CreateICW(), rex_ExtractIconExW() (+4 more)

### Community 129 - "PVOID"
Cohesion: 0.14
Nodes (8): impl11_GradientFill(), rex_BuildTrusteeWithSidW(), rex_CopyFileExW(), rex_GradientFill(), rex_HeapWalk(), rex_ImageList_AddMasked(), rex_ImageList_Destroy(), rex_WSAIoctl()

### Community 130 - "DWORD"
Cohesion: 0.15
Nodes (10): rex_AttachConsole(), rex_CreateWellKnownSid(), rex_GetDllDirectoryW(), rex_GetGeoInfoA(), rex_GetGeoInfoW(), rex_GetUserGeoID(), rex_SHOpenFolderAndSelectItems(), rex_TzSpecificLocalTimeToSystemTime() (+2 more)

### Community 131 - "shimapi55.c"
Cohesion: 0.20
Nodes (12): host55(), rex_ber_free(), rex_CertFreeCertificateChainEngine(), rex_ldap_err2stringA(), rex_ldap_err2stringW(), rex_ldap_memfree(), rex_ldap_memfreeW(), rex_ldap_msgfree() (+4 more)

### Community 132 - "dibbench.c"
Cohesion: 0.15
Nodes (7): clear(), hdr(), probe(), rowcol(), rowof(), WinMain(), wp()

### Community 133 - "RetroExtender tools"
Cohesion: 0.13
Nodes (14): checkconv.py — calling conventions, Guest probes (build/build.sh test), mkords.py — ordinals of DLLs the host lacks, mkpkg.py / mkflash.py / mkappico.py — packages, mkstubs.py — generated "not available" exports, mkswf.py — Flash validation movie, mkuitab.py — glyph metrics of the frame controls, ntdetisa.py — the ISA bus first, for NT 3.1 Setup (+6 more)

### Community 134 - "rexdwft.c"
Cohesion: 0.16
Nodes (5): FT_Done_Memory(), FT_Stream_Open(), rexdw_ft_alloc(), rexdw_ft_free(), rexdw_ft_realloc()

### Community 135 - "LPCWSTR"
Cohesion: 0.13
Nodes (9): rex_CLSIDFromProgID(), rex_D3DPERF_BeginEvent(), rex_D3DPERF_SetMarker(), rex_GetStringTypeExW(), rex_IsDestinationReachableW(), rex_SHCreateDirectory(), rex_StrCmpLogicalW(), up19() (+1 more)

### Community 136 - "vistest.c"
Cohesion: 0.16
Nodes (5): note(), pump(), WinMain(), worker(), wp()

### Community 137 - "main"
Cohesion: 0.26
Nodes (10): main(), blank(), f_box(), f_check(), f_close(), f_dot(), f_max(), f_restore() (+2 more)

### Community 138 - "shimapi7.c"
Cohesion: 0.32
Nodes (8): bstr_bytes(), proc7(), rex_BSTR_UserFree(), rex_BSTR_UserMarshal(), rex_BSTR_UserSize(), rex_BSTR_UserUnmarshal(), rex_InitCommonControlsEx(), rex_SafeArrayGetVartype()

### Community 139 - "rexc_CreateWindowExW"
Cohesion: 0.26
Nodes (9): class_menu(), no_msgonly(), rexc_CreateWindowExA(), rexc_CreateWindowExW(), rexc_ShellExecuteA(), rexc_ShellExecuteExW(), rexc_ShellExecuteW(), shell_real() (+1 more)

### Community 140 - "keyed"
Cohesion: 0.19
Nodes (9): keyed(), klock(), ms_from_timeout(), now9(), rex_GetSystemTimePreciseAsFileTime(), rex_NtReleaseKeyedEvent(), rex_NtWaitForKeyedEvent(), rex_RtlQueryPerformanceCounter() (+1 more)

### Community 141 - "rex_SHCreateDirectoryExW"
Cohesion: 0.20
Nodes (9): bintype19(), mkdirs19(), rex_CreateIconFromResourceEx(), rex_GetBinaryTypeA(), rex_GetBinaryTypeW(), rex_IsDestinationReachableA(), rex_IsNetworkAlive(), rex_SHCreateDirectoryExA() (+1 more)

### Community 142 - "Changelog"
Cohesion: 0.15
Nodes (12): [0.3.0] - 2026-11-10, [0.4.0] - 2026-11-12, Added, Added, Changed, Changelog, Fixed, Fixed (+4 more)

### Community 143 - "HWND"
Cohesion: 0.36
Nodes (6): call_orig19(), master19(), next19(), rex_DefSubclassProc(), rex_Direct3DCreate8(), rex_Direct3DCreate9()

### Community 144 - "ps_GetValue"
Cohesion: 0.21
Nodes (9): name44(), ps_AddRef(), ps_Commit(), ps_GetAt(), ps_GetCount(), ps_GetValue(), ps_QI(), ps_Release() (+1 more)

### Community 145 - "rex_RtlCompareUnicodeString"
Cohesion: 0.21
Nodes (7): rex_RtlCompareUnicodeString(), rex_RtlEqualUnicodeString(), rex_RtlFreeUnicodeString(), rex_RtlInitUnicodeString(), rex_ScriptBreak(), rex_ScriptItemize(), up10()

### Community 146 - "rexdw.c"
Cohesion: 0.18
Nodes (5): rexdw_backend_call(), rexdw_dbg_printf(), rexdw_dlsym(), rexdw_log(), rexdw_seh()

### Community 147 - "rexsynct.c"
Cohesion: 0.24
Nodes (7): cons(), oncefn(), oncer(), pinger(), ponger(), prod(), rw()

### Community 148 - "rexu_GetGlyphOutlineW"
Cohesion: 0.17
Nodes (6): keq7(), rexu_GetGlyphOutlineW(), rexu_GetObjectW(), rexu_GetOutlineTextMetricsW(), rexu_UpdateResourceW(), rexu_VerQueryValueW()

### Community 149 - "Windows NT 3.1: what REX does differently there"
Cohesion: 0.18
Nodes (11): File names with the `\\?\` prefix, Hardware: memory and SSE2, Long file names: NTFS, and `PAYLOAD.RXA`, Missing system DLLs and old common controls, Networking, Program Manager, The image loader, The screen is "DISPLAY" (+3 more)

### Community 150 - "rex_GetDateFormatA"
Cohesion: 0.24
Nodes (6): l11_cb(), rex_GetDateFormatA(), rex_GetTimeFormatA(), rex_IsValidLocale(), rex_SystemTimeToTzSpecificLocalTime(), two()

### Community 151 - "rexhash.h"
Cohesion: 0.44
Nodes (8): rxh_be32(), rxh_be64(), rxh_block_fn(), rxh_le32(), rxh_md5_block(), rxh_sha1_block(), rxh_sha256_block(), rxh_sha512_block()

### Community 152 - "rex_WSAAddressToStringA"
Cohesion: 0.27
Nodes (6): addr2str19(), rex_IsTextUnicode(), rex_RegisterClassExA(), rex_WSAAddressToStringA(), rex_WSAAddressToStringW(), rex_WSAStringToAddressA()

### Community 153 - "LONG"
Cohesion: 0.18
Nodes (10): rexg_DnsQuery_A(), rexg_HidD_FreePreparsedData(), rexg_HidD_GetPreparsedData(), rexg_HidP_GetCaps(), rexg_LsaConnectUntrusted(), rexg_LsaDeregisterLogonProcess(), rexg_LsaFreeReturnBuffer(), rexg_LsaLogonUser() (+2 more)

### Community 154 - "tltest.c"
Cohesion: 0.31
Nodes (5): hexdump(), main(), raw(), rawpbi(), waiter()

### Community 155 - "dktest.c"
Cohesion: 0.29
Nodes (4): dioc(), dump(), main(), nt_disk()

### Community 157 - "DirectWrite on Windows versions that have none (REXDW.DLL)"
Cohesion: 0.22
Nodes (7): Building, Checking it, DirectWrite on Windows versions that have none (REXDW.DLL), How a program gets it, Status, Tracing, What it is

### Community 158 - "rdtest.c"
Cohesion: 0.39
Nodes (4): arm(), dump(), main(), wait_one()

### Community 159 - "RetroExtender (REX)"
Cohesion: 0.22
Nodes (9): Components & tiers, Credits & references, How it works, Install experience (per the host shell), Quick start, Repository layout, RetroExtender (REX), Status (+1 more)

### Community 160 - "rex_CoCreateInstance"
Cohesion: 0.31
Nodes (4): rex_CoCreateInstance(), rex_StringFromCLSID(), rex_StringFromGUID2(), rex_StringFromIID()

### Community 161 - "mkflash.py"
Cohesion: 0.33
Nodes (3): build(), unpack_fkp(), main()

### Community 162 - "UINT"
Cohesion: 0.39
Nodes (6): rex_GetRawInputData(), rex_GetRawInputDeviceInfoA(), rex_GetRawInputDeviceInfoW(), rex_GetRawInputDeviceList(), rex_GetRegisteredRawInputDevices(), rex_RegisterRawInputDevices()

### Community 163 - "winlist.c"
Cohesion: 0.44
Nodes (5): child(), line(), main(), say(), top()

### Community 164 - "README.md"
Cohesion: 0.25
Nodes (4): Building RetroExtender, Commands, Notes, Toolchain

### Community 165 - "rex_CryptAcquireContextW"
Cohesion: 0.25
Nodes (5): rex_CryptAcquireContextW(), rex_FindWindowExW(), rex_MessageBoxIndirectW(), rex_ShellExecuteExW(), wa11()

### Community 166 - "rex_GetAddrInfoW"
Cohesion: 0.39
Nodes (5): rex_FreeAddrInfoW(), rex_GetAddrInfoW(), w2u31(), rex_freeaddrinfo(), rex_getaddrinfo()

### Community 167 - "BOOL"
Cohesion: 0.25
Nodes (5): lex_cb(), rex_DwmEnableMMCSS(), rex_DwmGetColorizationColor(), rex_EndPanningFeedback(), rex_UpdatePanningFeedback()

### Community 168 - "Worked example: packaging real 7-Zip 24.09 with RetroExtender"
Cohesion: 0.29
Nodes (7): 1. What the binary actually needs, 2. Redirect the blocking imports, 3. Package it, 4. Install, Real-hardware note: the C runtime, Takeaway, Worked example: packaging real 7-Zip 24.09 with RetroExtender

### Community 169 - "RetroExtender runtime packs"
Cohesion: 0.29
Nodes (7): Closed-source analysis, Fetching the pack payloads, Pack descriptor (implemented), Referenced projects, RetroExtender runtime packs, REXDW: DirectWrite, REXFONTS: fonts for the scripts old systems have none for

### Community 170 - "rex_CLSIDFromString"
Cohesion: 0.33
Nodes (3): hv11(), rex_CLSIDFromString(), rex_IIDFromString()

### Community 171 - "rex_EnumFontFamiliesExA"
Cohesion: 0.29
Nodes (3): fe19(), rex_EnumFontFamiliesExA(), rex_GetTextCharset()

### Community 173 - "DllMainCRTStartup"
Cohesion: 0.29
Nodes (3): rexdw_dbg_init(), DllMainCRTStartup(), rexdw_sys_init()

### Community 174 - "rex_GetWindowRgnBox"
Cohesion: 0.29
Nodes (4): rex_GetWindowRgnBox(), rex_PrintWindow(), rex_WTSRegisterSessionNotification(), rex_WTSUnRegisterSessionNotification()

### Community 175 - "RetroExtender Compatibility Matrix"
Cohesion: 0.33
Nodes (5): Applications — the requested list, How the marks were obtained, RetroExtender Compatibility Matrix, Runtimes, Where REX's value lies, per OS

### Community 176 - "Example: Electron applications"
Cohesion: 0.33
Nodes (5): Example: Electron applications, Other systems, Result on Windows NT 3.1 (QEMU, AC'97 with AUDIONT), The package, What Electron asks of the system (and what REX answers)

### Community 177 - "Example: Firefox 115 ESR on Windows 2000 / XP"
Cohesion: 0.33
Nodes (5): Example: Firefox 115 ESR on Windows 2000 / XP, The package, The TLS problem, Validation log, What Firefox 115 asks of the system

### Community 178 - "Worked example: Adobe Flash Player 32 and 10 through RetroExtender"
Cohesion: 0.33
Nodes (5): Build the packages, Install, What the Windows 95 RTM run showed, Where the player comes from, Worked example: Adobe Flash Player 32 and 10 through RetroExtender

### Community 179 - "Worked example: real Notepad++ 8.6.9 with RetroExtender"
Cohesion: 0.33
Nodes (5): 1. What the binary needs, 2. Install it, 3. It runs, Why this one matters, Worked example: real Notepad++ 8.6.9 with RetroExtender

### Community 180 - "RetroExtender profile format (`.RXP`)"
Cohesion: 0.33
Nodes (5): Compatibility mode, Environment variables REXSHIM reads, Example, `Flags` bitmask, RetroExtender profile format (`.RXP`)

### Community 181 - "Testing RetroExtender in QEMU"
Cohesion: 0.33
Nodes (5): Booting the test images, In-VM findings (real Windows 95), Making the REX CD, Testing RetroExtender in QEMU, Trying REX inside the guest (from REX.iso)

### Community 182 - "rex_ChangeServiceConfig2W"
Cohesion: 0.33
Nodes (3): rex_ChangeServiceConfig2W(), wait_release(), wait_thread()

### Community 184 - "[0.2.0] - 2026-11-10"
Cohesion: 0.40
Nodes (5): [0.2.0] - 2026-11-10, Added, Fixed, Fixed (NT 3.1), Validated on real systems (QEMU)

### Community 186 - "rexdw_dbgstr_guid"
Cohesion: 0.50
Nodes (3): debugstr_guid(), wine_dbgstr_guid(), rexdw_dbgstr_guid()

## Knowledge Gaps
- **26 thin communities (<3 nodes) omitted from report** — run `graphify query` to explore isolated nodes.

## Suggested Questions
_Questions this graph is uniquely positioned to answer:_

- **Why does `memcpy()` connect `memcpy` to `shimapi16.c`, `shimapi45.c`, `shimapi53.c`, `shimapi2.c`, `shimapi24.c`, `windows`, `shimapi54.c`, `shimapi50.c`, `rexuni6.c`, `shimapi51.c`, `shimapi25.c`, `rexuni3.c`, `shimapi17.c`, `shimapi29.c`, `shimapi.c`, `shimapi21.c`, `shimapi13.c`, `rexuni2.c`, `shimapi6.c`, `shimapi49.c`, `shimapi30.c`, `shimapi37.c`, `shimapi14.c`, `rexpe.c`, `rexuni4.c`, `shimapi43.c`, `WINAPI`, `rexsetup.c`, `shimapi36.c`, `shimapi48.c`, `WinMain`, `shimapi34.c`, `shimapi15.c`, `shimapi12.c`, `WINAPI`, `shimapi26.c`, `shimapi70.c`, `rexcore.c`, `HANDLE`, `rexdwcrt.c`, `shimapi38.c`, `shimapi22.c`, `shimapi35.c`, `memset`, `host11`, `shimapi32.c`, `HRESULT`, `HDC`, `LPCWSTR`, `DWORD`, `PVOID`, `WINAPI`, `DWORD`, `shimapi61.c`, `LPCSTR`, `shimapi42.c`, `shimapi41.c`, `LPCWSTR`, `shimapi4.c`, `shimapi23.c`, `aw7`, `DWORD`, `dlgtest.c`, `shimapi39.c`, `DWORD`, `UINT`, `shimapi47.c`, `DWORD`, `LPCWSTR`, `rex_SHGetFolderPathW`, `DWORD`, `dibbench.c`, `shimapi7.c`, `ps_GetValue`, `rexu_GetGlyphOutlineW`, `rex_CoCreateInstance`, `rex_GetAddrInfoW`, `rex_CLSIDFromString`, `rex_EnumFontFamiliesExA`?**
  _High betweenness centrality (0.050) - this node is a cross-community bridge._
- **Should `BOOL` be split into smaller, more focused modules?**
  _Cohesion score 0.0020100502512562816 - nodes in this community are weakly interconnected._
- **Why does `memset()` connect `memset` to `shimapi16.c`, `shimapi45.c`, `shimapi53.c`, `shimapi24.c`, `windows`, `shimapi54.c`, `shimapi50.c`, `rexuni6.c`, `shimapi51.c`, `shimapi25.c`, `rexuni3.c`, `shimapi17.c`, `shimapi29.c`, `shimapi.c`, `shimapi21.c`, `shimapi13.c`, `rexuni2.c`, `shimapi6.c`, `shimapi30.c`, `shimapi37.c`, `shimapi14.c`, `rexpe.c`, `rexuni4.c`, `shimapi43.c`, `WINAPI`, `shimapi36.c`, `WinMain`, `shimapi34.c`, `WINAPI`, `shimapi70.c`, `rexcore.c`, `HANDLE`, `shimapi18.c`, `rexdwcrt.c`, `LPCWSTR`, `shimapi19.c`, `shimapi38.c`, `shimapi35.c`, `WINAPI`, `host11`, `UINT`, `shimapi32.c`, `HDC`, `DWORD`, `LPCWSTR`, `DWORD`, `PVOID`, `WINAPI`, `DWORD`, `shimapi61.c`, `LPCSTR`, `shimapi31.c`, `shimapi42.c`, `HDC`, `shimapi41.c`, `LPCWSTR`, `shimapi4.c`, `WinMain`, `shimapi23.c`, `aw7`, `DWORD`, `WINAPI`, `dlgtest.c`, `memcpy`, `shimapi39.c`, `DWORD`, `shtest.c`, `GUID`, `shimapi10.c`, `pitest.c`, `DWORD`, `rex.h`, `actest.c`, `lvtest.c`, `rex_SHGetFolderPathW`, `A44_CL`, `LPCWSTR`, `PVOID`, `dibbench.c`, `LPCWSTR`, `vistest.c`, `ps_GetValue`, `rex_RtlCompareUnicodeString`, `rexu_GetGlyphOutlineW`, `tltest.c`, `dktest.c`, `rdtest.c`, `rex_CryptAcquireContextW`, `rex_EnumFontFamiliesExA`, `rex_UpdateProcThreadAttribute`?**
  _High betweenness centrality (0.036) - this node is a cross-community bridge._
- **Should `DWORD` be split into smaller, more focused modules?**
  _Cohesion score 0.002012072434607646 - nodes in this community are weakly interconnected._
- **Why does `apply_packs()` connect `rexsetup.c` to `rex.h`, `RetroExtender runtime packs`, `rexpe.c`, `WinMain`?**
  _High betweenness centrality (0.019) - this node is a cross-community bridge._
- **Should `HRESULT` be split into smaller, more focused modules?**
  _Cohesion score 0.0027472527472527475 - nodes in this community are weakly interconnected._
- **Should `shimgen2.c` be split into smaller, more focused modules?**
  _Cohesion score 0.002789400278940028 - nodes in this community are weakly interconnected._