/*
 * rexfix.h - functions a system has but answers otherwise than the later ones
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * One table for both sides: REXLDR / REXSETUP bind a program's import of such a
 * function to REXSHIM on the systems named (rexhost.h, rexh_lacks), and
 * REXCORE's GetProcAddress gives REXSHIM's there (RexWantsOverride,
 * shimapi17.c).  Each entry was measured, by Wine's conformance tests or by a
 * probe of src/test (docs/WINETEST.md says what differs).
 */
#ifndef REXFIX_H
#define REXFIX_H

#define FX_NT31  0x01
#define FX_NT35  0x02
#define FX_NT351 0x04
#define FX_NT4   0x08
#define FX_W95   0x10
#define FX_W98   0x20                                    /* 98 and ME */
#define FX_W2K   0x40
#define FX_XP    0x80
#define FX_NT3   (FX_NT31 | FX_NT35 | FX_NT351)
#define FX_OLDNT (FX_NT3 | FX_NT4)
#define FX_9X    (FX_W95 | FX_W98)
#define FX_PRE2K (FX_OLDNT | FX_9X)
#define FX_ALLNT (FX_OLDNT | FX_W2K | FX_XP)
#define FX_FEW   (FX_9X | FX_NT35 | FX_NT351 | FX_NT4)
#define FX_AES   (FX_NT4 | FX_W98 | FX_W2K)

static const struct { const char *fn; unsigned char on; } REX_FIXES[] = {
    /* all of them signalled: the number of the last one instead of 0 (shimapi202.c) */
    /* a read from a pipe that CancelSynchronousIo can end (shimapi367.c; Windows NT 3.x and 9x: rexhost.h has it) */
    { "ReadFile", FX_NT4 | FX_W2K | FX_XP },
    /* adds into *hash without a look at the pointer: Firefox 115 passes none and ended in its first LoadLibrary (measured: NT 3.51, NTDLL+17F25; shimapi4.c) */
    /* the sandbox of browsers: levels held by restricted tokens, labels (shimapi463.c, probe SBXASK) */
    { "SetTokenInformation", FX_W2K | FX_XP }, { "CreateRestrictedToken", FX_W2K | FX_XP }, { "DuplicateToken", FX_W2K | FX_XP }, { "DuplicateTokenEx", FX_W2K | FX_XP }, { "SetThreadToken", FX_W2K | FX_XP },
    { "ImpersonateLoggedOnUser", FX_W2K | FX_XP }, { "SetSecurityInfo", FX_W2K | FX_XP }, { "SetNamedSecurityInfoW", FX_W2K | FX_XP }, { "SetNamedSecurityInfoA", FX_W2K | FX_XP }, { "GetTokenInformation", FX_W2K | FX_XP },
    { "CreateWellKnownSid", FX_W2K | FX_XP }, { "CreateProcessAsUserW", FX_W2K | FX_XP }, { "CreateProcessAsUserA", FX_W2K | FX_XP }, { "CreateProcessWithTokenW", FX_XP },
    { "NtSetInformationThread", FX_W2K | FX_XP }, { "NtSetInformationProcess", FX_W2K | FX_XP }, { "ZwSetInformationProcess", FX_W2K | FX_XP }, { "NtDuplicateToken", FX_W2K | FX_XP },
    { "RtlCaptureStackBackTrace", FX_OLDNT }, { "CaptureStackBackTrace", FX_OLDNT },
    { "LoadResource", FX_OLDNT | FX_W2K },                                /* large ones of a program too large for the kernel (shimapi390.c) */
    { "FindWindowExW", FX_PRE2K }, { "FindWindowExA", FX_PRE2K },          /* HWND_MESSAGE (shimapi142.c) */
    { "CLSIDFromProgID", FX_PRE2K }, { "LoadRegTypeLib", FX_PRE2K }, { "CreateTypeLib", FX_NT3 | FX_W95 }, { "RegisterTypeLibForUser", FX_ALLNT | FX_9X }, { "UnRegisterTypeLibForUser", FX_ALLNT | FX_9X },                 /* the classes and type libraries of this user (shimapi19.c, shimapi494.c) */
    { "NtQueryObject", FX_NT31 | FX_NT35 },                                          /* the name of a volume opened without rights: STOP 0x24 (shimapi492.c) */
    { "FlushFileBuffers", FX_NT31 },                                                /* a volume opened to ask something (shimapi492.c) */
    { "GlobalMemoryStatus", FX_NT31 },                                              /* (dwMemoryLoad is 0 there: shimapi10.c) */
    { "WaitForMultipleObjects", FX_OLDNT }, { "MsgWaitForMultipleObjects", FX_OLDNT },      /* (NT 3.1 and 4.0 measured with WAITALL: RXCMD lost the exit code of every pipe) */
    /* what the composition of the desktop does since Windows 8: the title bar inside a program's window (shimapi429.c) */
    { "EndPaint", FX_ALLNT | FX_9X }, { "OpenThemeData", FX_XP }, { "CloseThemeData", FX_XP }, { "GetThemeSysFont", FX_XP },
    /* Windows Installer 3.0's; what is there before Windows 2000 (2.0, or RetroExtender's MSI.DLL) has
     * no such function or a name without code (shimapi172.c) */
    { "MsiExtractPatchXMLDataW", FX_PRE2K }, { "MsiExtractPatchXMLDataA", FX_PRE2K },
    { "MsiGetPatchFileListW", FX_PRE2K }, { "MsiGetPatchFileListA", FX_PRE2K },
    /* "\\??\\" names, options of later file systems, pipes without a name (shimapi206.c) */
    { "NtOpenSymbolicLinkObject", FX_OLDNT }, { "NtQuerySymbolicLinkObject", FX_OLDNT }, { "ZwOpenSymbolicLinkObject", FX_OLDNT }, { "ZwQuerySymbolicLinkObject", FX_OLDNT },      /* \\Device\\Harddisk0\\Partition0 is no link (shimapi206.c) */
    { "NtOpenDirectoryObject", FX_OLDNT }, { "ZwOpenDirectoryObject", FX_OLDNT },              /* "\\??" and "\\GLOBAL??" are \\DosDevices there */
    { "NtCreateFile", FX_ALLNT }, { "NtOpenFile", FX_ALLNT }, { "NtCreateNamedPipeFile", FX_ALLNT },
    { "RtlNtStatusToDosError", FX_ALLNT },                    /* a Windows error kept as a status (shimapi11.c) */
    { "NtQueryAttributesFile", FX_NT3 }, { "NtQueryFullAttributesFile", FX_NT3 }, { "NtDeleteFile", FX_NT3 },
    /* the masks of Windows 98 and 2000 in a menu item's record (shimapi332.c; Windows 95: REXUNI) */
    { "InsertMenuItemW", FX_NT351 | FX_NT4 }, { "InsertMenuItemA", FX_NT351 | FX_NT4 }, { "SetMenuItemInfoW", FX_NT351 | FX_NT4 },
    { "SetMenuItemInfoA", FX_NT351 | FX_NT4 }, { "GetMenuItemInfoW", FX_NT351 | FX_NT4 }, { "GetMenuItemInfoA", FX_NT351 | FX_NT4 },
    /* pictures of 24 and 32 bits onto a display of 16 colours (shimapi333.c) */
    { "Shell_NotifyIconA", FX_9X | FX_NT4 }, { "Shell_NotifyIconW", FX_9X | FX_NT4 },          /* hidden icons (shimapi46.c) */
    { "RtlAnsiStringToUnicodeString", FX_9X }, { "RtlUnicodeStringToAnsiString", FX_9X },          /* no length, no end mark (shimapi244.c) */
    { "SetDIBits", FX_FEW }, { "StretchDIBits", FX_FEW }, { "SetDIBitsToDevice", FX_FEW }, { "CreateDIBitmap", FX_FEW }, { "LoadBitmapA", FX_FEW }, { "LoadBitmapW", FX_FEW },      /* their colours at 16 (shimapi333.c) */
    { "CreateBitmap", FX_9X | FX_ALLNT }, { "CreateBitmapIndirect", FX_9X | FX_ALLNT },                                  /* 32 bits where the screen is shown as one of 32 (shimapi333.c) */
    { "SetGraphicsMode", FX_9X }, { "GetGraphicsMode", FX_9X }, { "DrawEdge", FX_9X }, { "DrawFrameControl", FX_9X }, { "DrawTextA", FX_9X },             /* a rectangle in read-only memory (shimapi12.c, shimapi22.c) */
    { "SetMapMode", FX_9X }, { "GetMapMode", FX_9X },                                    /* GM_ADVANCED, with the world transforms (shimapi27.c) */
    { "SHGetSpecialFolderLocation", FX_9X | FX_NT4 },                                             /* numbers of later shells (shimapi50.c) */
    { "EnumDisplaySettingsA", FX_NT351 | FX_NT4 | FX_9X }, { "EnumDisplaySettingsW", FX_NT351 | FX_NT4 | FX_9X },
    { "ChangeDisplaySettingsA", FX_NT351 | FX_NT4 | FX_9X }, { "ChangeDisplaySettingsW", FX_NT351 | FX_NT4 | FX_9X },                      /* the current mode (shimapi14.c) */
    { "GetObjectA", FX_NT35 | FX_NT351 | FX_NT4 }, { "GetObjectW", FX_NT35 | FX_NT351 | FX_NT4 },          /* a section of 16 or 32 bits without masks (shimapi17.c) */
    { "SetNamedSecurityInfoW", FX_NT4 }, { "SetNamedSecurityInfoA", FX_NT4 },                     /* UNPROTECTED_DACL_SECURITY_INFORMATION (shimapi24.c) */
    { "IsWindowVisible", FX_NT3 },                                                                /* a window that lost its parent (shimapi441.c) */
    { "IsProcessorFeaturePresent", FX_9X | FX_NT4 | FX_W2K | FX_XP },                              /* SSE2 on NT 4.0, later ones everywhere (shimapi8.c) */
    { "RaiseException", FX_9X },                                                                  /* a thread's name (shimapi12.c) */
    { "SHAutoComplete", FX_NT3 | FX_NT4 | FX_9X },                                                /* without BROWSEUI (shimapi79.c) */
    { "timeSetEvent", FX_NT3 },                                                                   /* timers that set an event (shimapi383.c) */
    { "AlphaBlend", FX_W98 },                                                                     /* reads outside of the picture (shimapi12.c) */
    { "GetDIBits", FX_9X } /* (the colour table alone: shimapi17.c) */, { "CommandLineToArgvW", FX_9X } /* (there, and does nothing: shimapi14.c) */, { "BitBlt", FX_FEW } /* (NT: 32 bits onto few colours, shimapi17.c) */, { "StretchBlt", FX_9X | FX_NT35 | FX_NT351 }, { "MaskBlt", FX_NT35 | FX_NT351 }, { "PlgBlt", FX_NT35 | FX_NT351 }, { "SetupDiGetDeviceRegistryPropertyA", FX_W2K }, { "SetupDiGetDeviceRegistryPropertyW", FX_W2K },
    /* where the pattern of an edit field begins (shimapi331.c) */
    { "CreatePatternBrush", FX_OLDNT | FX_W2K | FX_9X },
    /* a window's properties without REXSHIM's own second entries (shimapi188.c) */
    { "EnumPropsA", FX_NT3 }, { "EnumPropsW", FX_NT3 }, { "EnumPropsExA", FX_NT3 }, { "EnumPropsExW", FX_NT3 },
    /* the apartment of a thread, where programs look for it without a call (shimapi11.c) */
    /* compound files with sectors of 4096 bytes (shimapi440.c) */
    { "StgOpenStorage", FX_NT35 | FX_NT351 | FX_NT4 | FX_9X }, { "StgOpenStorageOnILockBytes", FX_NT35 | FX_NT351 | FX_NT4 | FX_9X },
    { "CoInitializeEx", FX_NT31 }, { "CoInitialize", FX_NT31 }, { "CoUninitialize", FX_NT31 }, { "OleInitialize", FX_NT31 }, { "OleUninitialize", FX_NT31 },
    /* the current folder last, when the program asks for it (SetSearchPathMode, shimapi211.c) */
    { "GetCurrentPackageFullName", FX_ALLNT }, { "GetCurrentPackageFamilyName", FX_ALLNT }, { "GetCurrentPackageId", FX_ALLNT }, { "GetCurrentPackageInfo", FX_ALLNT }, { "GetCurrentApplicationUserModelId", FX_ALLNT },
    { "ParseApplicationUserModelId", FX_ALLNT }, { "FormatApplicationUserModelId", FX_ALLNT }, { "VerifyApplicationUserModelId", FX_ALLNT }, { "VerifyPackageFamilyName", FX_ALLNT },
    { "PackageNameAndPublisherIdFromFamilyName", FX_ALLNT }, { "PackageFullNameFromId", FX_ALLNT }, { "PackageFamilyNameFromId", FX_ALLNT },      /* (only a test bench has some of these, as a stop) */
    { "SearchPathW", FX_ALLNT }, { "SearchPathA", FX_ALLNT },
    /* names too long, buffers too small (shimapi212.c) */
    { "AddAtomA", FX_NT31 | FX_NT35 }, { "AddAtomW", FX_NT31 | FX_NT35 }, { "FindAtomA", FX_NT31 | FX_NT35 }, { "FindAtomW", FX_NT31 | FX_NT35 },
    { "GlobalAddAtomA", FX_NT31 | FX_NT35 }, { "GlobalAddAtomW", FX_NT31 | FX_NT35 }, { "GlobalFindAtomA", FX_NT31 | FX_NT35 }, { "GlobalFindAtomW", FX_NT31 | FX_NT35 },
    { "GetAtomNameA", FX_NT31 | FX_NT35 }, { "GetAtomNameW", FX_NT31 | FX_NT35 }, { "GlobalGetAtomNameA", FX_NT31 | FX_NT35 }, { "GlobalGetAtomNameW", FX_NT31 | FX_NT35 },
    /* the names of devices are in "\\??\\", not in "\\DosDevices\\" (shimapi213.c) */
    { "QueryDosDeviceA", FX_NT3 }, { "QueryDosDeviceW", FX_NT3 }, { "DefineDosDeviceA", FX_OLDNT }, { "DefineDosDeviceW", FX_OLDNT },
    /* no time before 1601 (shimapi214.c) */
    { "FileTimeToSystemTime", FX_OLDNT },
    /* asynchronous procedure calls (shimapi217.c); what is known about the end of a transfer */
    { "SleepEx", FX_NT3 }, { "WaitForSingleObjectEx", FX_NT3 }, { "WaitForMultipleObjectsEx", FX_NT3 }, { "NtDelayExecution", FX_NT3 }, { "NtWaitForSingleObject", FX_NT3 },
    { "NtWaitForMultipleObjects", FX_NT3 }, { "NtTestAlert", FX_NT3 }, { "GetOverlappedResult", FX_NT3 },
    /* buffers of 64 KB and more (shimapi219.c) */
    { "GetCurrentDirectoryA", FX_OLDNT }, { "GetCurrentDirectoryW", FX_OLDNT },
    /* folders and files asked about natively: long names on NT 3.1's FAT, classes of later systems (shimapi220.c) */
    { "NtQueryDirectoryFile", FX_ALLNT }, { "NtQueryInformationFile", FX_ALLNT },
    /* access rights of Windows Vista (shimapi222.c) */
    { "OpenProcess", FX_ALLNT }, { "OpenThread", FX_ALLNT }, { "NtOpenProcess", FX_ALLNT }, { "NtOpenThread", FX_ALLNT }, { "DuplicateHandle", FX_ALLNT | FX_9X /* registry keys */ }, { "DebugActiveProcess", FX_ALLNT },
    { "NtDuplicateObject", FX_ALLNT },
    /* an access list of a section without a name is not kept to (shimapi96.c) */
    { "CreateFileMappingW", FX_ALLNT }, { "CreateFileMappingA", FX_ALLNT },
    /* the performance counter goes back now and then (shimapi197.c) */
    { "QueryPerformanceCounter", FX_OLDNT },
    /* Windows 8's: an older Windows that has it is Wine, whose one gives the program's hook an address without its base (shimapi421.c) */
    { "ResolveDelayLoadedAPI", FX_ALLNT }, { "DelayLoadFailureHook", FX_OLDNT },
    /* callbacks of FlsAlloc before the lock of the loader (shimapi208.c) */
    { "ExitThread", FX_ALLNT | FX_9X },
    /* they write to REX_TRACE who ended whom and how, no more (shimapi.c) */
    { "ExitProcess", FX_NT3 }, { "TerminateProcess", FX_ALLNT }, { "GetExitCodeProcess", FX_ALLNT },
    /* the web browser control of programs of today beside Internet Explorer 4 and 5 (shimapi388.c, shimapi49.c) */
    { "CoCreateInstance", FX_NT4 | FX_9X | FX_W2K }, { "CoCreateInstanceEx", FX_NT4 | FX_9X | FX_W2K }, { "CoGetClassObject", FX_NT4 | FX_9X | FX_W2K }, { "CoRegisterClassObject", FX_NT35 | FX_NT351 }, { "LoadRegTypeLib", FX_NT4 | FX_9X | FX_W2K },
    /* "Program Files (x86)" of a 32-bit system (shimapi387.c) */
    { "SHGetFolderPathW", FX_W2K | FX_XP }, { "SHGetFolderPathA", FX_W2K | FX_XP }, { "SHGetSpecialFolderPathW", FX_NT4 | FX_W2K | FX_XP }, { "SHGetSpecialFolderPathA", FX_9X | FX_NT4 | FX_W2K | FX_XP } /* (the shells of 9x and NT 4.0 do not know Local Application Data, Program Files, ...) */,
    /* access lists with an integrity level (shimapi38.c) */
    /* a program's files do not come in the place of Windows' own drivers (shimapi460.c); Windows 2000 and XP put theirs back after some seconds, here they are not touched at all */
#define FX_SFP (FX_W2K | FX_XP)
    { "CopyFileW", FX_SFP }, { "CopyFileA", FX_SFP }, { "MoveFileW", FX_SFP }, { "MoveFileA", FX_SFP }, { "MoveFileExW", FX_SFP }, { "MoveFileExA", FX_SFP }, { "MoveFileWithProgressW", FX_SFP }, { "MoveFileWithProgressA", FX_SFP },
    { "DeleteFileW", FX_SFP }, { "DeleteFileA", FX_SFP }, { "CloseHandle", FX_SFP }, { "ReplaceFileW", FX_SFP }, { "ReplaceFileA", FX_SFP },
    { "CopyFileExW", FX_NT4 | FX_SFP }, { "CopyFileExA", FX_NT4 | FX_SFP }, { "RegSetValueExW", FX_NT4 | FX_SFP }, { "RegSetValueExA", FX_NT4 | FX_SFP }, { "VerInstallFileA", FX_9X | FX_ALLNT }, { "VerInstallFileW", FX_ALLNT },
    { "LZOpenFileA", FX_9X | FX_ALLNT }, { "LZOpenFileW", FX_ALLNT }, { "LZClose", FX_9X | FX_ALLNT },
    { "SetupDefaultQueueCallback", FX_9X | FX_NT4 | FX_SFP }, { "SetupDefaultQueueCallbackA", FX_9X | FX_NT4 | FX_SFP }, { "SetupDefaultQueueCallbackW", FX_9X | FX_NT4 | FX_SFP },
    /* the system's title bar over that of a window that draws its own (shimapi80.c; NT 3.x: rexhost.h; the W form of 9x: REXUNI) */
    { "DefWindowProcW", FX_NT4 | FX_SFP }, { "DefWindowProcA", FX_NT4 | FX_SFP | FX_9X },
    /* junctions on NT 4.0 (shimjunc.c): names below one; opening and searching (above, shimapi11.c) and DeviceIoControl are REXSHIM's already */
    { "GetFileAttributesW", FX_NT4 }, { "GetFileAttributesA", FX_NT4 }, { "SetFileAttributesW", FX_NT4 }, { "SetFileAttributesA", FX_NT4 }, { "CreateDirectoryW", FX_NT4 }, { "CreateDirectoryA", FX_NT4 },
    /* "C:\\\\name", two separators in a row: a server's name to Windows 9x (shimapi451.c; REXUNI for the *W functions) */
    { "CreateFileA", FX_9X }, { "GetFileAttributesA", FX_9X }, { "SetFileAttributesA", FX_9X }, { "FindFirstFileA", FX_9X }, { "DeleteFileA", FX_9X }, { "CreateDirectoryA", FX_9X }, { "RemoveDirectoryA", FX_9X },
    { "SetCurrentDirectoryA", FX_9X }, { "GetTempFileNameA", FX_9X }, { "GetShortPathNameA", FX_9X }, { "CopyFileA", FX_9X }, { "MoveFileA", FX_9X }, { "GetFullPathNameA", FX_9X },
    /* what was kept of a prepared file goes, moves and is copied with it, everywhere (shimapi167.c) */
    { "RemoveDirectoryW", FX_NT4 | FX_W2K | FX_XP }, { "RemoveDirectoryA", FX_NT4 | FX_W2K | FX_XP }, { "DeleteFileW", FX_NT4 | FX_W2K | FX_XP }, { "DeleteFileA", FX_NT4 | FX_W2K | FX_XP }, { "MoveFileW", FX_NT4 | FX_W2K | FX_XP }, { "MoveFileA", FX_NT4 | FX_W2K | FX_XP },
    { "MoveFileExW", FX_NT4 | FX_W2K | FX_XP }, { "MoveFileExA", FX_NT4 | FX_W2K | FX_XP | FX_9X } /* (9x: no more than a name) */, { "CopyFileW", FX_NT4 | FX_W2K | FX_XP }, { "CopyFileA", FX_NT4 | FX_W2K | FX_XP }, { "SetCurrentDirectoryW", FX_NT4 }, { "SetCurrentDirectoryA", FX_NT4 },
    { "VirtualQuery", FX_9X }, { "VirtualQueryEx", FX_9X },                /* a module's memory is MEM_IMAGE (shimapi391.c) */
    { "CreateDIBSection", FX_9X },                                         /* new sections up to some 10 KB hold what lay there before (shimapi17.c) */
    { "GetRandomRgn", FX_9X },                                             /* the paint region counted from the corner of the DC (shimapi391.c) */
    { "FDICopy", 0xFF },                                                  /* no path (NULL): the older CABINET.DLL faults (shimapi389.c) */
    { "ConvertStringSidToSidW", FX_W2K | FX_XP }, { "ConvertStringSidToSidA", FX_W2K | FX_XP },     /* names of SIDs the system does not know (shimapi38.c) */
    { "ConvertStringSecurityDescriptorToSecurityDescriptorW", FX_W2K | FX_XP }, { "ConvertStringSecurityDescriptorToSecurityDescriptorA", FX_W2K | FX_XP },
    /* flags of Windows 7 for looking through a folder (shimapi11.c, shimapi12.c) */
    { "CreateFileW", FX_W2K | FX_XP }, { "CreateFileA", FX_W2K | FX_XP },
    { "GetFileAttributesExW", FX_NT4 | FX_W2K | FX_XP } /* (a prepared file's own size, shimapi11.c) */,
    { "FindFirstFileExW", FX_NT4 | FX_W2K | FX_XP }, { "FindFirstFileExA", FX_NT4 | FX_W98 | FX_W2K | FX_XP },
    /* a flag of Windows 7 for new sockets (shimapi183.c) */
    { "WSASocketA", FX_NT4 | FX_9X | FX_W2K | FX_XP }, { "WSASocketW", FX_NT4 | FX_9X | FX_W2K | FX_XP },
    /* the CryptoAPI provider with AES and SHA-256 beside the system's (shimapi328.c) */
    { "CryptAcquireContextA", FX_AES }, { "CryptAcquireContextW", FX_AES }, { "CryptContextAddRef", FX_AES }, { "CryptCreateHash", FX_AES }, { "CryptDecrypt", FX_AES },
    { "CryptDeriveKey", FX_AES }, { "CryptDestroyHash", FX_AES }, { "CryptDestroyKey", FX_AES }, { "CryptDuplicateHash", FX_AES }, { "CryptDuplicateKey", FX_AES },
    { "CryptEncrypt", FX_AES }, { "CryptExportKey", FX_AES }, { "CryptGenKey", FX_AES }, { "CryptGenRandom", FX_AES }, { "CryptGetHashParam", FX_AES }, { "CryptGetKeyParam", FX_AES },
    { "CryptGetProvParam", FX_AES }, { "CryptGetUserKey", FX_AES }, { "CryptHashData", FX_AES }, { "CryptHashSessionKey", FX_AES }, { "CryptImportKey", FX_AES },
    { "CryptReleaseContext", FX_AES }, { "CryptSetHashParam", FX_AES }, { "CryptSetKeyParam", FX_AES }, { "CryptSetProvParam", FX_AES }, { "CryptSignHashA", FX_AES },
    { "CryptSignHashW", FX_AES }, { "CryptVerifySignatureA", FX_AES }, { "CryptVerifySignatureW", FX_AES },
    /* a watch on a key that is no thread's (REG_NOTIFY_THREAD_AGNOSTIC, shimapi196.c) */
    { "RegNotifyChangeKeyValue", FX_ALLNT | FX_9X },
    /* filters of Windows 7 for lists of devices (shimapi330.c) */
    { "CM_Get_Device_ID_ListA", FX_W2K | FX_XP }, { "CM_Get_Device_ID_ListW", FX_W2K | FX_XP }, { "CM_Get_Device_ID_List_ExA", FX_W2K | FX_XP }, { "CM_Get_Device_ID_List_ExW", FX_W2K | FX_XP },
    { "CM_Get_Device_ID_List_SizeA", FX_W2K | FX_XP }, { "CM_Get_Device_ID_List_SizeW", FX_W2K | FX_XP }, { "CM_Get_Device_ID_List_Size_ExA", FX_W2K | FX_XP }, { "CM_Get_Device_ID_List_Size_ExW", FX_W2K | FX_XP },
    /* flags of common controls 6 (shimapi11.c) */
    { "ImageList_Create", FX_9X | FX_NT4 | FX_W2K | FX_XP },
    /* a control's number has 16 bits on 9x: -1 (shimapi329.c) */
    { "GetDlgItem", FX_9X | FX_NT3 },
    /* a buffer that is too small says so; long names on NT 3.1's FAT (shimapi227.c) */
    { "GetModuleFileNameA", FX_ALLNT | FX_9X }, { "GetModuleFileNameW", FX_ALLNT },
    /* no MWMO_INPUTAVAILABLE (shimapi217.c) */
    { "MsgWaitForMultipleObjectsEx", FX_NT4 },
    /* index 0 is a system DLL's, and programs write to it by mistake (shimapi300.c) */
    { "TlsAlloc", FX_NT35 | FX_NT351 | FX_NT4 | FX_W2K | FX_XP }, { "TlsSetValue", FX_NT35 | FX_NT351 | FX_NT4 | FX_W2K | FX_XP },
    { "TlsGetValue", FX_NT35 | FX_NT351 | FX_NT4 | FX_W2K | FX_XP }, { "TlsFree", FX_NT35 | FX_NT351 | FX_NT4 | FX_W2K | FX_XP },
    /* answers a program does not want (NULL) are written all the same (shimapi26.c; NT 3.x: rexh_devpath) */
    /* NT 4.0 has no names for device interfaces ("\\?\usbstor#disk...") and volumes ("\\?\Volume{...}\") either (shimapi26.c) */
    { "CloseHandle", FX_NT4 } /* (what REXSHIM knows of a handle goes with it, its number comes again) */, { "CreateFileA", FX_NT4 }, { "CreateFileW", FX_NT4 }, { "GetVolumeInformationA", FX_NT4 }, { "GetVolumeInformationW", FX_NT4 }, { "GetDriveTypeA", FX_NT4 }, { "GetDriveTypeW", FX_NT4 },
    { "FindFirstFileA", FX_NT4 | FX_W2K | FX_XP }, { "FindFirstFileW", FX_NT4 | FX_W2K | FX_XP }, { "FindNextFileA", FX_NT4 | FX_W2K | FX_XP }, { "FindNextFileW", FX_NT4 | FX_W2K | FX_XP }, { "FindClose", FX_NT4 | FX_W2K | FX_XP } /* (shimapi386.c) */, { "GetFileAttributesA", FX_NT4 }, { "GetFileAttributesW", FX_NT4 },
    { "GetDiskFreeSpaceA", FX_NT4 }, { "GetDiskFreeSpaceW", FX_NT4 }, { "GetDiskFreeSpaceExA", FX_NT4 }, { "GetDiskFreeSpaceExW", FX_NT4 },
    /* what later systems know about a thread, reading memory that is not there (shimapi232.c) */
    { "NtQueryInformationThread", FX_ALLNT }, { "NtSetInformationThread", FX_ALLNT }, { "ReadProcessMemory", FX_NT3 },
    /* ... and about a process (shimapi63.c) */
    { "NtQueryInformationProcess", FX_ALLNT }, { "NtSetInformationProcess", FX_ALLNT },
    /* TOKEN_ALL_ACCESS of Windows 2000 (shimapi64.c) */
    { "NtOpenProcessToken", FX_OLDNT }, { "NtOpenThreadToken", FX_OLDNT }, { "DuplicateTokenEx", FX_OLDNT },
    /* AreFileApisANSI wants to know (shimapi234.c) */
    { "SetFileApisToOEM", FX_NT31 },
    { "NtAllocateVirtualMemory", FX_NT31 | FX_NT35 },                /* pages committed a second time (shimapi244.c) */
    /* IMAGEHLP of Windows NT 3.51: these have no process handle yet (compared as REX_ARGS below) */
    { "SymEnumerateModules", FX_NT351 }, { "SymEnumerateSymbols", FX_NT351 }, { "SymGetSearchPath", FX_NT351 }, { "SymGetSymFromAddr", FX_NT351 },
    { "SymGetSymFromName", FX_NT351 }, { "SymLoadModule", FX_NT351 }, { "SymUnDName", FX_NT351 },
    /* a mouse read as raw input: where the cursor may go, where it was put; how often it was hidden (shimapi235.c, shimapi14.c) */
    { "ClipCursor", FX_PRE2K | FX_W2K }, { "GetClipCursor", FX_PRE2K | FX_W2K }, { "SetCursorPos", FX_PRE2K | FX_W2K }, { "ShowCursor", FX_OLDNT | FX_W95 },
    /* a buffer that holds what is written into it (shimapi194.c) */
    { "CreatePipe", FX_ALLNT }, { "DisconnectNamedPipe", FX_ALLNT }, { "TransactNamedPipe", FX_NT3 }, { "CallNamedPipeA", FX_NT3 }, { "CallNamedPipeW", FX_NT3 }, { "WaitCommEvent", FX_NT3 }, { "LockFileEx", FX_NT3 }, { "GetStartupInfoA", FX_NT3 }, { "GetStartupInfoW", FX_NT3 }, { "GetNamedPipeInfo", FX_ALLNT },
    /* a buffer that is too small says so; long names on NT 3.1's FAT (shimapi227.c) */
    { "GetModuleFileNameA", FX_ALLNT | FX_9X }, { "GetModuleFileNameW", FX_ALLNT },
    /* "leave this time alone" (shimapi32.c) */
    { "SetFileTime", FX_OLDNT },
    /* a missing variable is no error, an empty value removes the variable (shimapi221.c) */
    { "GetEnvironmentVariableA", FX_NT3 }, { "GetEnvironmentVariableW", FX_NT3 }, { "SetEnvironmentVariableA", FX_NT3 }, { "SetEnvironmentVariableW", FX_NT3 },
    /* a failure leaves garbage in "how much is needed" (shimapi174.c) */
    { "EnumPrinterDriversW", FX_NT3 }, { "EnumPrinterDriversA", FX_NT3 }, { "EnumPrintersW", FX_NT3 }, { "EnumPrintersA", FX_NT3 },
    { "EnumPortsW", FX_NT3 }, { "EnumPortsA", FX_NT3 }, { "EnumMonitorsW", FX_NT3 }, { "EnumMonitorsA", FX_NT3 },
    { "EnumPrintProcessorsW", FX_NT3 }, { "EnumPrintProcessorsA", FX_NT3 }, { "EnumFormsW", FX_NT3 }, { "EnumFormsA", FX_NT3 },
    { "GetPrinterW", FX_NT3 }, { "GetPrinterA", FX_NT3 }, { "GetPrinterDriverW", FX_NT3 }, { "GetPrinterDriverA", FX_NT3 },
    { "GetPrinterDriverDirectoryW", FX_NT3 }, { "GetPrinterDriverDirectoryA", FX_NT3 }, { "GetPrintProcessorDirectoryW", FX_NT3 }, { "GetPrintProcessorDirectoryA", FX_NT3 },
    /* a dialog's frame, asked for by its style only (shimapi284.c) */
    /* WH_KEYBOARD_LL and WH_MOUSE_LL (shimapi407.c) */
    { "SetWindowsHookExA", FX_OLDNT | FX_9X }, { "SetWindowsHookExW", FX_OLDNT | FX_9X }, { "UnhookWindowsHookEx", FX_OLDNT | FX_9X }, { "CallNextHookEx", FX_OLDNT | FX_9X },
    { "DragDetect", FX_NT3 },                               /* shimapi406.c: it stopped the whole system's input */
    { "AdjustWindowRect", FX_NT3 }, { "AdjustWindowRectEx", FX_NT3 },
    /* a clock that cannot tick every millisecond (shimapi340.c) */
    { "timeBeginPeriod", FX_OLDNT }, { "timeEndPeriod", FX_OLDNT },
    /* the hand and other cursors the system does not have (shimapi341.c) */
    { "LoadCursorA", FX_OLDNT | FX_W95 }, { "LoadCursorW", FX_OLDNT | FX_W95 },
    /* the number of the caret's timer message (shimapi361.c); a region for RedrawWindow (shimapi362.c) */
    /* ... and the mouse in a full-screen mode REXDX plays, the size of that mode (shimapi401.c); the W functions of Windows 9x are REXUNI's */
    { "GetCursorPos", FX_PRE2K }, { "GetMessagePos", FX_PRE2K }, { "WindowFromPoint", FX_PRE2K },
    { "GetClientRect", FX_PRE2K }, { "GetWindowRect", FX_PRE2K }, { "GetSystemMetrics", FX_PRE2K },
    { "PeekMessageW", FX_OLDNT }, { "PeekMessageA", FX_PRE2K }, { "GetMessageW", FX_OLDNT }, { "GetMessageA", FX_PRE2K }, { "DispatchMessageW", FX_NT3 }, { "DispatchMessageA", FX_NT3 },
    { "DefMDIChildProcA", FX_NT3 }, { "DefMDIChildProcW", FX_NT3 }, { "DefFrameProcA", FX_NT3 }, { "DefFrameProcW", FX_NT3 }, { "EndMenu", FX_NT3 },
    { "RedrawWindow", FX_NT31 },
    /* kinds of messages the system does not know yet (shimapi217.c) */
    { "GetQueueStatus", FX_PRE2K | FX_W2K },
    /* keyboard layouts by the handles GetKeyboardLayout gives (shimapi403.c) */
    { "ActivateKeyboardLayout", FX_NT3 }, { "LoadKeyboardLayoutA", FX_NT3 }, { "LoadKeyboardLayoutW", FX_NT3 }, { "UnloadKeyboardLayout", FX_NT3 },
    /* FF80h for a key that is down (shimapi402.c) */
    { "GetKeyState", FX_NT3 },
    /* the WM_SIZE owed to a window that is shown for the first time (shimapi363.c) */
    { "ShowWindow", FX_NT3 }, { "DestroyWindow", FX_NT3 }, { "SetWindowPlacement", FX_NT3 },                          /* and the next window to the front (shimapi345.c) */
    /* a length of 0: the string's address (shimapi343.c) */
    /* before the event log service listens (shimapi430.c) */
    { "RegisterEventSourceW", FX_NT3 }, { "RegisterEventSourceA", FX_NT3 }, { "DeregisterEventSource", FX_NT3 }, { "ReportEventW", FX_NT3 }, { "ReportEventA", FX_NT3 },
    { "LoadStringW", FX_NT3 },
    /* threads that starve (shimapi365.c) */
    { "SetThreadPriority", FX_NT3 },
    /* NULL for the answer (shimapi364.c) */
    { "SendMessageTimeoutW", FX_NT3 }, { "SendMessageTimeoutA", FX_NT3 },
    /* the window procedure of a class without REX's thunk (shimapi80.c) */
    { "GetClassLongW", FX_OLDNT }, { "GetClassLongA", FX_OLDNT },
    /* a MIDI stream's handle is the device's: its buffers come back first (shimapi285.c) */
    /* only a display driver (WINVBE 1.3) gives GDI32 these on NT 3.1, as forwarders to whatever OPENGL32 is loaded (shimapi14.c) */
    { "ChoosePixelFormat", FX_ALLNT | FX_9X }, { "DescribePixelFormat", FX_ALLNT | FX_9X }, { "GetPixelFormat", FX_ALLNT | FX_9X }, { "SetPixelFormat", FX_ALLNT | FX_9X }, { "SwapBuffers", FX_ALLNT | FX_9X },
    /* NT 3.1 ends the program when the device is not named, and what it wants instead is not known (shimapi233.c) */
    { "CreateDesktopA", FX_NT31 },
    { "midiOutReset", FX_NT31 | FX_NT35 }, { "midiOutClose", FX_NT31 | FX_NT35 },
    { 0, 0 }
};
static int rexfix_system(void)
{
    static int me = 0; DWORD v; int a, b;
    if (me) return me;
    v = GetVersion(); a = LOBYTE(LOWORD(v)); b = HIBYTE(LOWORD(v));
    if (v & 0x80000000UL) me = a == 4 && b < 10 ? FX_W95 : FX_W98;
    else if (a == 3) me = b < 50 ? FX_NT31 : b < 51 ? FX_NT35 : FX_NT351;
    else if (a == 4) me = FX_NT4;
    else if (a == 5 && b == 0) me = FX_W2K;
    else me = FX_XP;
    return me;
}
/* Functions an older Windows exports under the same name with other arguments:
 * a program of today that calls one gets nonsense and a stack that is off.
 * Every export of the system DLLs of NT 3.1, NT 3.51, NT 4.0 and 95 was compared
 * with today's import libraries by the bytes it takes off the stack ("ret n");
 * these differ (NT 3.1's OpenDesktop has a name and rights, NT 4.0's
 * EnumDisplayDevices no flags, the GetCursorInfo of all four NTs asks for a
 * picture of an animated cursor).  Told apart by that same number, so a service
 * pack that brought the new form is taken as it is. */
#if !defined(_WIN64)
static const struct { const char *fn; unsigned char dll, bytes; } REX_ARGS[] = {
    { "EnumDisplayDevicesA", 0, 16 }, { "EnumDisplayDevicesW", 0, 16 }, { "GetCursorInfo", 0, 4 },
    { "OpenDesktopA", 0, 16 }, { "OpenWindowStationA", 0, 12 }, { "CreateDesktopA", 0, 24 }, { "CreateWindowStationA", 0, 16 },
    { "NtCreateTimer", 1, 16 }, { "NtSetTimer", 1, 28 }, { "NtCreateProfile", 1, 36 }, { "NtQueryIntervalProfile", 1, 8 }, { "NtSetIntervalProfile", 1, 8 },
    { "NtAddAtom", 1, 12 }, { "NtFindAtom", 1, 12 }, { "NtAllocateUuids", 1, 16 }, { "LdrVerifyImageMatchesChecksum", 1, 16 },
    { 0, 0, 0 }
};
static int rexfix_takes(const unsigned char *p)      /* the first "ret n" of a function; NTDLL's calls end after 15 bytes, the others after 45 to 180 */
{
    int i;
    for (i = 0; i < 400; i++) if (p[i] == 0xC2 && p[i + 2] == 0 && p[i + 1] && p[i + 1] <= 64 && !(p[i + 1] & 3)) return p[i + 1];
    return 0;
}
static int rexfix_args(const char *fn)
{
    static const char *const dll[2] = { "USER32.DLL", "NTDLL.DLL" }; int i, n; DWORD v = GetVersion(); HMODULE m; FARPROC p; char nt[40];
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 5) return 0;
    if (fn[0] == 'Z' && fn[1] == 'w') { for (i = 2; fn[i] && i < 39; i++) nt[i] = fn[i]; nt[0] = 'N'; nt[1] = 't'; nt[i] = 0; fn = nt; }
    for (i = 0; REX_ARGS[i].fn; i++) if (!rexl_ncmp(fn, REX_ARGS[i].fn)) {
        m = GetModuleHandleA(dll[REX_ARGS[i].dll]); p = m ? (GetProcAddress)(m, fn) : NULL; if (!p) return 0;
        n = rexfix_takes((const unsigned char *)p); return n && n != REX_ARGS[i].bytes;
    }
    return 0;
}
#else
#define rexfix_args(fn) 0
#endif
static int rexfix(const char *fn)
{
    int i, me = rexfix_system();
    if (rexfix_args(fn)) return 1;
    if (fn[0] == 'Z' && fn[1] == 'w') {                      /* NTDLL's other names for the same functions */
        for (i = 0; REX_FIXES[i].fn; i++) if ((REX_FIXES[i].on & me) && REX_FIXES[i].fn[0] == 'N' && REX_FIXES[i].fn[1] == 't' && !rexl_ncmp(fn + 2, REX_FIXES[i].fn + 2)) return 1;
        return 0;
    }
    for (i = 0; REX_FIXES[i].fn; i++) if ((REX_FIXES[i].on & me) && !rexl_ncmp(fn, REX_FIXES[i].fn)) return 1;
    return 0;
}
/* Windows 9x: functions that are there and answer otherwise than on Windows NT.  GetUserName fails without a
 * logon, the drives' names have small letters, no drive has a device, and a volume's name ("\\?\Volume{...}\",
 * which FindFirstVolume gives out there) is a server to the system. */
static int rexh_9x_drives(const char *fn)
{
    static const char *const n9[] = { "GetUserNameA", "GetLogicalDriveStringsA", "QueryDosDeviceA", "GetVolumeInformationA", "GetDriveTypeA", "GetDiskFreeSpaceA", "FormatMessageA" }; int i;
    if (!(GetVersion() & 0x80000000UL)) return 0;
    for (i = 0; i < (int)(sizeof n9 / sizeof n9[0]); i++) if (!rexl_ncmp(fn, n9[i])) return 1;
    return 0;
}
/* Windows 98, ME and NT 4.0 have a SETUPAPI.DLL without a list of disks: these functions decide for each question
 * whose list it is about (shimapi327.c).  Where the DLL is missing every import of it is REXSHIM's anyway. */
static int rexfix_devlists(const char *fn)
{
    static const char *const nd[] = {
        "SetupDiDestroyDeviceInfoList", "SetupDiGetDeviceInfoListDetailW", "SetupDiGetDeviceInfoListDetailA", "SetupDiEnumDeviceInfo", "SetupDiOpenDeviceInfoA", "SetupDiOpenDeviceInfoW",
        "SetupDiGetDeviceInstanceIdA", "SetupDiGetDeviceInstanceIdW", "SetupDiGetDeviceRegistryPropertyA", "SetupDiGetDeviceRegistryPropertyW", "SetupDiOpenDevRegKey", "SetupDiEnumDeviceInterfaces",
        "SetupDiGetDeviceInterfaceDetailW", "SetupDiGetDeviceInterfaceDetailA", "CM_Get_Parent", "CM_Get_Child", "CM_Get_Sibling", "CM_Get_Device_ID_Size", "CM_Get_Device_IDW", "CM_Get_Device_IDA",
        "CM_Get_DevNode_Status", "CM_Get_DevNode_Registry_PropertyW", "CM_Get_DevNode_PropertyW", "CM_Get_DevNode_Property_ExW", "SetupDiGetDevicePropertyW", "SetupDiGetDevicePropertyKeys",
        "CM_Get_DevNode_Registry_PropertyA", "CM_Get_DevNode_Registry_Property_ExA", "CM_Get_DevNode_Registry_Property_ExW", "CM_Open_DevNode_Key", "CM_Open_DevNode_Key_Ex", "CM_Get_Parent_Ex",
        "CM_Get_Child_Ex", "CM_Get_Sibling_Ex", "CM_Get_DevNode_Status_Ex", "CM_Get_Device_ID_ExA", "CM_Get_Device_ID_ExW", "CM_Get_Device_ID_Size_Ex", "CM_Get_First_Log_Conf",
        "CM_Get_First_Log_Conf_Ex", "SetupDiOpenDeviceInterfaceA", "SetupDiOpenDeviceInterfaceW", "SetupDiOpenDeviceInterfaceRegKey", "SetupDiDeleteDeviceInfo", "SetupDiDeleteDeviceInterfaceData",
        "SetupDiBuildDriverInfoList", "SetupDiEnumDriverInfoA", "SetupDiEnumDriverInfoW", "SetupDiDestroyDriverInfoList", "SetupDiGetDriverInfoDetailA", "SetupDiGetDriverInfoDetailW",
        "SetupDiGetSelectedDriverA", "SetupDiGetSelectedDriverW", "SetupDiSetSelectedDriverA", "SetupDiSetSelectedDriverW", "SetupDiSetSelectedDevice", "SetupDiGetSelectedDevice",
        "SetupDiCreateDeviceInfoA", "SetupDiCreateDeviceInfoW", "SetupDiGetDeviceInstallParamsA", "SetupDiSetDeviceInstallParamsA", "SetupDiGetClassInstallParamsA", "SetupDiSetClassInstallParamsA",
        "SetupDiGetDeviceInstallParamsW", "SetupDiSetDeviceInstallParamsW", "SetupDiGetClassInstallParamsW", "SetupDiSetClassInstallParamsW", "SetupDiGetClassDevsA", "SetupDiGetClassDevsW",
        "SetupDiGetClassDevsExA", "SetupDiGetClassDevsExW", "CM_Locate_DevNodeA", "CM_Locate_DevNodeW", "CM_Locate_DevNode_ExA", "CM_Locate_DevNode_ExW", "CM_Get_Device_Interface_List_SizeA",
        "CM_Get_Device_Interface_List_SizeW", "CM_Get_Device_Interface_List_Size_ExA", "CM_Get_Device_Interface_List_Size_ExW", "CM_Get_Device_Interface_ListA", "CM_Get_Device_Interface_ListW",
        "CM_Get_Device_Interface_List_ExA", "CM_Get_Device_Interface_List_ExW" };
    DWORD v = GetVersion(); int i;
    if ((fn[0] != 'S' || fn[1] != 'e') && (fn[0] != 'C' || fn[1] != 'M')) return 0;
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) != 4) return 0;
    for (i = 0; i < (int)(sizeof nd / sizeof nd[0]); i++) if (!rexl_ncmp(fn, nd[i])) return 1;
    return 0;
}
/* Is this text in the DLL?  Looked for and not asked with one of its functions: a program's DLL may call GetProcAddress
 * while the loader has not started CRYPT32 yet (Steam's steamwebhelper on XP: CryptFindOIDInfo, critical section without content) */
static int rexfix_intext(HMODULE m, const char *t)
{
    const BYTE *b = (const BYTE *)m, *p, *e; const IMAGE_NT_HEADERS *h; const IMAGE_SECTION_HEADER *s; int i, k, n = lstrlenA(t) + 1;
    if (!m || *(const WORD *)b != IMAGE_DOS_SIGNATURE) return 0;
    h = (const IMAGE_NT_HEADERS *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew); s = (const IMAGE_SECTION_HEADER *)((const BYTE *)&h->OptionalHeader + h->FileHeader.SizeOfOptionalHeader);
    for (i = 0; i < h->FileHeader.NumberOfSections; i++) {
        DWORD z = s[i].Misc.VirtualSize && s[i].Misc.VirtualSize < s[i].SizeOfRawData ? s[i].Misc.VirtualSize : s[i].SizeOfRawData;
        if (z < (DWORD)n || !(s[i].Characteristics & IMAGE_SCN_MEM_READ) || IsBadReadPtr(b + s[i].VirtualAddress, z)) continue;
        for (p = b + s[i].VirtualAddress, e = p + z - n; p <= e; p++) if (*p == (BYTE)t[0]) { for (k = 1; k < n && p[k] == (BYTE)t[k]; k++) ; if (k == n) return 1; }
    }
    return 0;
}
/* CRYPT32.DLL and WINTRUST.DLL from before Internet Explorer 5 (Windows 98, NT 4.0) have no CryptQueryObject and no
 * CertGetNameString.  Those are REXSHIM's then, with messages and stores of REXSHIM's own, which the system's other
 * functions do not know (Rufus on 98: "not produced by its official developer").  So all of them are REXSHIM's there. */
static int rexfix_oldcrypt(const char *fn)
{
    static int old = -1; static HMODULE c32, wtr; DWORD v = GetVersion();
    if (fn[0] != 'C' && fn[0] != 'W' && fn[0] != 'P') return 0;
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) != 4 && LOBYTE(LOWORD(v)) != 5) return 0;
    if (old < 0) {
        char d[MAX_PATH + 16]; DWORD e = GetLastError(); UINT n = GetSystemDirectoryA(d, MAX_PATH);
        old = 0;
        if (n && n < MAX_PATH) {
            lstrcpyA(d + n, "\\CRYPT32.DLL"); c32 = GetFileAttributesA(d) != 0xFFFFFFFFUL ? (LoadLibraryA)(d) : NULL;
            if (c32 && !GetProcAddress(c32, "CryptQueryObject")) old = 1;
            else if (c32) {
                /* Windows 2000, XP before SP3: no SHA-256.  2000's CryptQueryObject says "bad message" of every program signed today
                 * (measured: Rufus 4.16 asked whether it was unofficial), and WinVerifyTrust trusts none */
                old = !rexfix_intext(c32, "2.16.840.1.101.3.4.2.1");
            }
            if (old) { lstrcpyA(d + n, "\\WINTRUST.DLL"); wtr = GetFileAttributesA(d) != 0xFFFFFFFFUL ? (LoadLibraryA)(d) : NULL; }
        }
        SetLastError(e);
    }
    return old && (GetProcAddress(c32, fn) || (wtr && GetProcAddress(wtr, fn)));
}
#endif
