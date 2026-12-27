/*
 * RetroExtender - REXNONE.EXE: stands for a program of a later Windows'
 * system folder that this system does not have.
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 *   REXNONE <tool> [arguments]
 *
 * Programs made for Windows 7 and later take some of its tools for granted:
 * Rufus reads the version number of BCDBOOT.EXE and uses the answer without
 * looking (see src/shim/shimapi140.c).  REXSHIM shows such a program this
 * file in the tool's place, with Windows 7's version number in its version
 * resource; the tool itself is not here, so whoever starts it is told so and
 * gets a failure: exit code 1.
 *
 *   REXNONE /PTY <name>: the host of a pseudo console (rexpty.c)
 */
#include <windows.h>
int rexpty_main(const char *name);

int main(int argc, char **argv)
{
    char m[400]; DWORD n; HANDLE o = GetStdHandle(STD_ERROR_HANDLE);
    if (argc == 3 && !lstrcmpA(argv[1], "/PTY")) return rexpty_main(argv[2]);
    wsprintfA(m, "%.60s: this version of Windows does not have this program.\r\n", argc > 1 ? argv[1] : "REXNONE");
    if (o == NULL || o == INVALID_HANDLE_VALUE) o = GetStdHandle(STD_OUTPUT_HANDLE);
    if (o != NULL && o != INVALID_HANDLE_VALUE) WriteFile(o, m, (DWORD)lstrlenA(m), &n, NULL);
    return 1;
}
