/*
 * RetroExtender - REX64.EXE: common dialogs and functions of the shell.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * The dialogs are 32-bit Windows' own (or RetroExtender's).  A program's
 * own additions to them (hooks, templates) are left out: they would get
 * 32-bit structures.
 */
#include "r64.h"
typedef BOOL (WINAPI *DLG)(void*);
static void dlg(CPU *c, const char *fn, const char *f, u32 flagsat, u32 drop)
{
    u32 b[40], z64, z32; u8 *s = PA(u8, 0); DLG p = (DLG)GetProcAddress(LoadLibraryA("COMDLG32.DLL"), fn); BOOL r;
    if (!p || !s) { lasterr(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; }
    str_size(f, &z64, &z32); xset(b, 0, sizeof b); str_to32(f, s, (u8*)b);
    if (*(u32*)((u8*)b + flagsat) & drop) { trace("%s: its own additions are left out (flags %x)", fn, *(u32*)((u8*)b + flagsat)); *(u32*)((u8*)b + flagsat) &= ~drop; }
    if (f[4] == 'd' && (u8)GetVersion() < 5) b[0] = 76;          /* OPENFILENAME before Windows 2000 */
    r = p(b); str_to64(f, (u8*)b, s); RET(r);
}
#define OFN "cphppddpdpdppdwwppNppdd"
SYS(GetOpenFileNameW) { dlg(c, "GetOpenFileNameW", OFN, 52, 0xE0); }
SYS(GetOpenFileNameA) { dlg(c, "GetOpenFileNameA", OFN, 52, 0xE0); }
SYS(GetSaveFileNameW) { dlg(c, "GetSaveFileNameW", OFN, 52, 0xE0); }
SYS(GetSaveFileNameA) { dlg(c, "GetSaveFileNameA", OFN, 52, 0xE0); }
SYS(ChooseColorW) { dlg(c, "ChooseColorW", "cppdpdpNp", 20, 0x70); }
SYS(ChooseColorA) { dlg(c, "ChooseColorA", "cppdpdpNp", 20, 0x70); }
SYS(ChooseFontW) { dlg(c, "ChooseFontW", "cpppdddpNpppwwdd", 20, 0x38); }
SYS(ChooseFontA) { dlg(c, "ChooseFontA", "cpppdddpNpppwwdd", 20, 0x38); }
/* SHFILEOPSTRUCT: the 32-bit form has no gaps at all */
static void fop(CPU *c, const char *fn)
{
    u8 b[32], *s = PA(u8, 0); int (WINAPI *p)(void*) = (void*)GetProcAddress(LoadLibraryA("SHELL32.DLL"), fn); int r; if (!p) { RET(ERROR_CALL_NOT_IMPLEMENTED); return; }
    *(u32*)b = h32(*(u64*)s); *(u32*)(b + 4) = *(u32*)(s + 8); *(u32*)(b + 8) = h32(*(u64*)(s + 16)); *(u32*)(b + 12) = h32(*(u64*)(s + 24)); *(u16*)(b + 16) = *(u16*)(s + 32) & ~0x20; *(u32*)(b + 18) = 0; *(u32*)(b + 22) = 0; *(u32*)(b + 26) = h32(*(u64*)(s + 48));
    r = p(b); *(u32*)(s + 36) = *(u32*)(b + 18); *(u64*)(s + 40) = 0; RET(r);
}
SYS(SHFileOperationW) { fop(c, "SHFileOperationW"); }
SYS(SHFileOperationA) { fop(c, "SHFileOperationA"); }
SYS(RexFileInfo)
{
    int wide = (int)ARG(c, 5); DWORD (WINAPI *p)(const void*, DWORD, void*, UINT, UINT) = (void*)GetProcAddress(LoadLibraryA("SHELL32.DLL"), wide ? "SHGetFileInfoW" : "SHGetFileInfoA"); const char *f = wide ? "pddB520;B160;" : "pddB260;B80;"; u32 b[180], z64, z32, r; u8 *s = PA(u8, 2);
    if (!p) { lasterr(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; }
    str_size(f, &z64, &z32); xset(b, 0, sizeof b); if (s) str_to32(f, s, (u8*)b);
    r = p(PA(void, 0), (u32)ARG(c, 1), s ? b : 0, s ? z32 : 0, (u32)ARG(c, 4)); if (s && r) str_to64(f, (u8*)b, s); RET(r);
}
