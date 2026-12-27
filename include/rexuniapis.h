/*
 * rexuniapis.h - canonical list of *W APIs that REXUNI.DLL provides
 * by the Retro Driver Consortium (initial development: ages2001) - made by tools/mkuniapi.py from src/uni/exports.txt
 *
 * REXLDR/REXSETUP redirect these imported names to REXUNI.DLL on the Win9x
 * tier (where the host *W exports are non-functional stubs) when a profile
 * requests it (UniRedirect=1).
 */
#ifndef REXUNIAPIS_H
#define REXUNIAPIS_H

static const char *const REX_UNI_APIS[] = {
    "CreateFileW", "GetFileAttributesW", "SetFileAttributesW", "DeleteFileW", "MoveFileW", "CopyFileW",
    "CreateDirectoryW", "RemoveDirectoryW", "FindFirstFileW", "FindNextFileW", "GetFullPathNameW",
    "GetCurrentDirectoryW", "SetCurrentDirectoryW", "GetTempPathW", "GetModuleFileNameW", "LoadLibraryW",
    "GetModuleHandleW", "GetEnvironmentVariableW", "SetEnvironmentVariableW", "ExpandEnvironmentStringsW",
    "OutputDebugStringW", "lstrlenW", "lstrcpyW", "lstrcatW", "lstrcmpiW", "RegOpenKeyExW", "RegCreateKeyExW",
    "RegQueryValueExW", "RegSetValueExW", "MessageBoxW", "TextOutW", "DrawTextW", "RegisterClassW",
    "RegisterClassExW", "UnregisterClassW", "CreateWindowExW", "DefWindowProcW", "DefDlgProcW", "CallWindowProcW",
    "SendMessageW", "PostMessageW", "GetMessageW", "PeekMessageW", "DispatchMessageW", "PostThreadMessageW",
    "GetWindowTextW", "SetWindowTextW", "GetWindowTextLengthW", "GetClassNameW", "CharUpperW", "CharLowerW",
    "CharNextW", "CharPrevW", "LoadStringW", "LoadIconW", "LoadCursorW", "MessageBoxExW", "CompareStringW",
    "CopyFileExW", "CreateEventW", "CreateMutexW", "CreateSemaphoreW", "OpenEventW", "OpenMutexW",
    "CreateFileMappingW", "OpenFileMappingW", "CreateHardLinkW", "CreateProcessW", "FindFirstChangeNotificationW",
    "FormatMessageW", "GetCommandLineW", "GetEnvironmentStringsW", "FreeEnvironmentStringsW",
    "GetCompressedFileSizeW", "GetDiskFreeSpaceW", "GetDiskFreeSpaceExW", "MoveFileExW", "MoveFileWithProgressW",
    "Process32FirstW", "Process32NextW", "GetShortPathNameW", "GetLongPathNameW", "GetSystemDirectoryW",
    "GetWindowsDirectoryW", "GetTempFileNameW", "GetDriveTypeW", "GetVolumeInformationW", "GetUserNameW",
    "RegDeleteKeyW", "RegDeleteValueW", "RegEnumKeyExW", "RegEnumValueW", "RegQueryInfoKeyW", "GetFileSecurityW",
    "SetFileSecurityW", "LookupAccountNameW", "LookupPrivilegeValueW", "CreateFontIndirectW", "GetTextExtentPoint32W",
    "ExtTextOutW", "SHGetPathFromIDListW", "SHGetSpecialFolderPathW", "SHGetFileInfoW", "SHFileOperationW",
    "SHBrowseForFolderW", "ShellExecuteExW", "ExtractIconExW", "LoadMenuW", "LoadMenuIndirectW", "LoadAcceleratorsW",
    "LoadBitmapW", "LoadImageW", "DialogBoxParamW", "CreateDialogParamW", "DialogBoxIndirectParamW",
    "CreateDialogIndirectParamW", "SetDlgItemTextW", "GetDlgItemTextW", "SendDlgItemMessageW", "AppendMenuW",
    "InsertMenuW", "ModifyMenuW", "GetMenuStringW", "InsertMenuItemW", "InsertMenuItemA", "SetMenuItemInfoW",
    "SetMenuItemInfoA", "GetMenuItemInfoW", "GetMenuItemInfoA", "GetClassInfoW", "GetWindowLongW", "SetWindowLongW",
    "GetClassLongW", "MapVirtualKeyW", "RegisterClipboardFormatW", "RegisterWindowMessageW", "FindWindowW",
    "GetLocaleInfoW", "GetLogicalDriveStringsW", "GetStringTypeW", "LCMapStringW", "GetVersionExW", "LoadLibraryExW",
    "ShellExecuteW", "TranslateAcceleratorW", "SystemParametersInfoW", "lstrcmpW", "lstrcpynW", "wvsprintfW",
    "wsprintfW", "GetStartupInfoW", "GetComputerNameW", "GetPrivateProfileStringW", "GetPrivateProfileIntW",
    "WritePrivateProfileStringW", "SearchPathW", "FindResourceW", "FindResourceExW", "GetFileAttributesExW",
    "FindFirstFileExW", "QueryDosDeviceW", "GetDateFormatW", "GetTimeFormatW", "EnumSystemLocalesW", "WriteConsoleW",
    "FillConsoleOutputCharacterW", "SetConsoleTitleW", "WriteConsoleInputW", "ReadConsoleW", "ReadConsoleInputW",
    "CreateNamedPipeW", "WaitNamedPipeW", "CallNamedPipeW", "FindWindowExW", "GetPropW", "SetPropW", "RemovePropW",
    "SendMessageTimeoutW", "SetClassLongW", "MessageBoxIndirectW", "RegOpenKeyW", "RegCreateKeyW", "RegEnumKeyW",
    "CryptAcquireContextW", "CryptSignHashW", "RegisterEventSourceW", "ReportEventW", "OpenSCManagerW",
    "OpenServiceW", "CloseServiceHandle", "CreateServiceW", "ChangeServiceConfigW", "QueryServiceConfigW",
    "StartServiceW", "StartServiceCtrlDispatcherW", "RegisterServiceCtrlHandlerW", "LogonUserW",
    "CreateProcessAsUserW", "GetNamedSecurityInfoW", "SetNamedSecurityInfoW", "SetEntriesInAclW",
    "BuildTrusteeWithSidW", "GlobalAddAtomW", "GlobalFindAtomW", "GlobalGetAtomNameW", "GetProfileIntW",
    "OpenSemaphoreW", "IsBadStringPtrW", "FoldStringW", "EnumResourceNamesW", "EnumResourceTypesW",
    "EnumResourceLanguagesW", "BeginUpdateResourceW", "UpdateResourceW", "EndUpdateResourceW", "CharLowerBuffW",
    "CharUpperBuffW", "CharToOemBuffW", "OemToCharBuffW", "IsCharAlphaW", "IsCharLowerW", "IsCharUpperW",
    "IsDialogMessageW", "CreateAcceleratorTableW", "CopyAcceleratorTableW", "DefFrameProcW", "DefMDIChildProcW",
    "GetKeyNameTextW", "GrayStringW", "TabbedTextOutW", "SetWindowsHookExW", "LoadKeyboardLayoutW", "WinHelpW",
    "DrawStateW", "GetClassInfoExW", "GetMonitorInfoW", "CreateFontW", "GetObjectW", "GetTextFaceW",
    "GetTextMetricsW", "GetTextExtentPointW", "GetTextExtentExPointW", "GetCharWidthW", "GetCharABCWidthsW",
    "GetGlyphOutlineW", "GetOutlineTextMetricsW", "EnumFontFamiliesW", "CreateDCW", "GetMetaFileW", "CopyMetaFileW",
    "GetEnhMetaFileW", "CopyEnhMetaFileW", "CreateEnhMetaFileW", "RegQueryValueW", "DragQueryFileW",
    "FindExecutableW", "GetNamedPipeHandleStateW", "RegConnectRegistryW", "RegLoadKeyW", "RegSaveKeyW",
    "GetCharABCWidthsFloatW", "GetClipboardFormatNameW", "GetCurrencyFormatW", "BuildCommDCBW", "GetProfileStringW",
    "PeekConsoleInputW", "RegSetValueW", "LookupAccountSidW", "DdeInitializeW", "DdeCreateStringHandleW",
    "DdeQueryStringW", "GetStringTypeExW", "IsCharAlphaNumericW", "VkKeyScanW", "StartDocW", "EnumFontFamiliesExW",
    "CreateICW", "EnumDisplaySettingsW", "GetKeyboardLayoutNameW", "MapVirtualKeyExW", "SendNotifyMessageW",
    "GetFileVersionInfoSizeW", "GetFileVersionInfoW", "VerQueryValueW", "IsWindowUnicode", "CreateMDIWindowW",
    "SendMessageCallbackW", "CallMsgFilterW", "CallNextHookEx", "GetOpenFileNameW", "GetSaveFileNameW",
    "GetFileTitleW", "ChooseFontW", "ChooseColorW", "FindTextW", "ReplaceTextW", "PrintDlgW", "PageSetupDlgW",
    "EnumFontsW", "ResetDCW", "GetEnhMetaFileDescriptionW", "GetTabbedTextExtentW", "LoadCursorFromFileW",
    "SetVolumeLabelW", "FatalAppExitW", "RegReplaceKeyW", "RegRestoreKeyW", "GetConsoleTitleW", "WriteConsoleOutputW",
    "ReadConsoleOutputW", "WriteConsoleOutputCharacterW", "ReadConsoleOutputCharacterW", "ScrollConsoleScreenBufferW",
    "WriteProfileStringW", "GetProfileSectionW", "WriteProfileSectionW", "CreateMailslotW", "SetComputerNameW",
    "BuildCommDCBAndTimeoutsW", "CommConfigDialogW", "GetDefaultCommConfigW", "SetDefaultCommConfigW", "CharToOemW",
    "OemToCharW", "CharNextExW", "CharPrevExW", "InternalGetWindowText", "DlgDirListW", "DlgDirListComboBoxW",
    "DlgDirSelectExW", "DlgDirSelectComboBoxExW", "EnumPropsExW", "EnumPropsW", "SetWindowsHookW", "GetKerningPairsW",
    "CreateColorSpaceW", "GetLogColorSpaceW", "SetICMProfileW", "EnumICMProfilesW", "UpdateICMRegKeyW",
    "VerFindFileW", "VerInstallFileW", "waveOutGetDevCapsW", "waveInGetDevCapsW", "midiOutGetDevCapsW",
    "midiInGetDevCapsW", "auxGetDevCapsW", "mixerGetDevCapsW", "joyGetDevCapsW", "waveOutGetErrorTextW",
    "waveInGetErrorTextW", "midiOutGetErrorTextW", "midiInGetErrorTextW", "mciGetErrorStringW", "PlaySoundW",
    "sndPlaySoundW", "mmioOpenW", "mmioRenameW", "mmioStringToFOURCCW", "mmioInstallIOProcW", "mciSendStringW",
    "mciGetDeviceIDW", "mciGetDeviceIDFromElementIDW", "mciSendCommandW", "mixerGetLineInfoW",
    "mixerGetLineControlsW", "mixerGetControlDetailsW", "ShellAboutW", "ExtractIconW", "DoEnvironmentSubstW",
    "GetCharWidth32W",
    0
};
#define REX_UNI_API_COUNT (int)(sizeof(REX_UNI_APIS)/sizeof(REX_UNI_APIS[0]) - 1)

#endif /* REXUNIAPIS_H */
