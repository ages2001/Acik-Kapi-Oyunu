/*
 * pse36ui.c - PSE36UI.EXE: started at logon, installs PSE36UI.DLL's hook (see pse36uih.c)
 * and waits (until the session ends or PSE36SET / PSE36UNI signal PSE36UI_QUIT). Leaves at once if PSE36NT did not start (TotalMB 0) or is already running.
 * On NT it first restarts itself on WinSta0\Default (NT 3.x starts it from Userinit, which
 * runs on Winlogon's desktop).
 *
 * Copyright (C) 2026 Retro Driver Consortium
 * Initial development by ages2001
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include <windows.h>

void start(void)
{
    char path[MAX_PATH]; int i, s = 0; HKEY k; DWORD v = 0, t, n = 4; MSG m;
    HMODULE dll; HOOKPROC proc; HHOOK hook; HANDLE quit;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\PSE36NT\\Parameters",
                      0, KEY_READ, &k) == ERROR_SUCCESS) {
        if (RegQueryValueExA(k, "TotalMB", NULL, &t, (BYTE *)&v, &n) != ERROR_SUCCESS || t != REG_DWORD) v = 0;
        RegCloseKey(k);
    }
    if (!v) ExitProcess(0);
    {
        char *c = GetCommandLineA(); int d = 0;                  /* /D: this is the copy */
        for (i = 0; c[i]; i++) if (c[i] == '/' && (c[i + 1] == 'D' || c[i + 1] == 'd')) d = 1;
        if (!d) {
            STARTUPINFOA si; PROCESS_INFORMATION pi; char cmd[MAX_PATH + 8];
            char *bp = (char *)&si; for (i = 0; i < (int)sizeof(si); i++) bp[i] = 0;
            si.cb = sizeof(si); si.lpDesktop = "WinSta0\\Default";
            GetModuleFileNameA(NULL, cmd, MAX_PATH);
            for (i = 0; cmd[i]; i++) ;
            cmd[i] = ' '; cmd[i + 1] = '/'; cmd[i + 2] = 'D'; cmd[i + 3] = 0;
            if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
                CloseHandle(pi.hThread);
                for (i = 0; i < 100; i++) {             /* the copy has its hook: its mutex shows up */
                    HANDLE m = OpenMutexA(SYNCHRONIZE, FALSE, "PSE36UI");
                    if (m) { CloseHandle(m); ExitProcess(0); }
                    if (WaitForSingleObject(pi.hProcess, 100) == WAIT_OBJECT_0) break;
                }
                CloseHandle(pi.hProcess);               /* the copy left without one: go on here */
            }
        }
    }
    if (OpenMutexA(SYNCHRONIZE, FALSE, "PSE36UI")) ExitProcess(0);  /* one is running */
    GetModuleFileNameA(NULL, path, sizeof(path));
    for (i = 0; path[i]; i++) if (path[i] == '\\') s = i;
    path[s + 1] = 0;
    for (i = 0; "PSE36UI.DLL"[i]; i++) path[s + 1 + i] = "PSE36UI.DLL"[i];
    path[s + 1 + i] = 0;
    dll = LoadLibraryA(path);
    proc = dll ? (HOOKPROC)GetProcAddress(dll, "P36Hook") : NULL;
    quit = CreateEventA(NULL, TRUE, FALSE, "PSE36UI_QUIT");
    /* NT 3.1 can refuse the hook to the copy (error 14); the first process gets it then. The mutex
       therefore comes after the hook. NT 3.1's CreateMutex does not clear an old error. */
    if (!proc || !(hook = SetWindowsHookExA(WH_CALLWNDPROC, proc, dll, 0))) ExitProcess(1);
    SetLastError(0);
    CreateMutexA(NULL, FALSE, "PSE36UI");
    if (GetLastError() == ERROR_ALREADY_EXISTS) { UnhookWindowsHookEx(hook); ExitProcess(0); }
    /* runs until the session ends, or until PSE36SET / PSE36UNI set PSE36UI_QUIT before they
       replace or delete PSE36UI.DLL: the hook goes first, so no process loads the new file
       for the old hook (its offset would point into other code) */
    for (;;) {
        /* 0x7F: key, mouse, post, timer, paint, send - the queue bits NT 3.1 knows (the SDK's
           QS_ALLINPUT has raw-input / touch / pointer bits, which older Windows refuse) */
        DWORD r = MsgWaitForMultipleObjects(1, &quit, FALSE, INFINITE, 0x7F);
        if (r == WAIT_OBJECT_0) break;
        if (r == 0xFFFFFFFF) {                          /* refused: wait for messages only */
            while (GetMessageA(&m, NULL, 0, 0) > 0) DispatchMessageA(&m);
            break;
        }
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) { UnhookWindowsHookEx(hook); ExitProcess(0); }
            DispatchMessageA(&m);
        }
    }
    UnhookWindowsHookEx(hook);
    ExitProcess(0);
}
