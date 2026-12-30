/*
 * rexhost.h - "what does the running OS really have?" checks used when
 * patching on the target itself (REXSETUP at install time, REXLDR at launch).
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Because REX patches on the machine that will run the application, it can
 * ask that machine directly instead of guessing from a version number:
 *
 *   rexh_lacks()      - keep filter for rexpe: redirect an import only when
 *                       the host DLL is absent or does not export the name,
 *                       so e.g. XP keeps its own GetModuleHandleExW while
 *                       Windows 2000 gets REXSHIM's;
 *   rexh_has_dll()    - whole-DLL redirect (uxtheme, dwmapi) only where the
 *                       DLL does not exist;
 *   rexh_subsys_max() - the highest subsystem version this loader accepts.
 *
 * Header-only (static); needs <windows.h>.
 */
#ifndef REXHOST_H
#define REXHOST_H

#include <windows.h>
#include "rex.h"
#include "rexdlls.h"
#include "rexlegacy.h"
#include "rexfix.h"
#include "rexordmap.h"
#include "rexdibh.h"

/* The common controls programs of today are written for have this function
 * (version 5.80, Internet Explorer 5).  Where the system's COMCTL32.DLL has
 * it not - Windows 95, 98 (4.72), NT 4.0 SP1 (4.70: no flat scroll bars, HxD
 * did not start) - they get RetroExtender's: ROSRT.INI names it too
 * (tools/mkpkg.py). */
#define REX_CC_NEEDS "GetMUILanguage"

/* exports that NT 3.x has under the same name but with an older, different
 * meaning (NT 3.1's EnumDisplayDevices takes a callback): treated as absent */
static int rexh_nt3_misfit(const char *fn)
{
    static const char *const bad[] = { "EnumDisplayDevicesA", "EnumDisplayDevicesW",
                                       "WaitNamedPipeA", "WaitNamedPipeW" };         /* (shimapi161.c) */
    DWORD v = GetVersion(); int i;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    for (i = 0; i < (int)(sizeof bad / sizeof bad[0]); i++)
        if (!rexl_ncmp(fn, bad[i])) return 1;
    return 0;
}

/* Windows NT 3.1 has no CreateDIBSection.  REXSHIM emulates DIB sections
 * there by keeping bitmap and pixel buffer in step at every drawing call
 * (src/shim/shimapi17.c), so on such a host the drawing functions themselves
 * are bound to REXSHIM although the system exports them. */
static int rexh_dibsync(const char *fn)
{
    static const char *const names[] = {
        "SelectObject", "DeleteObject", "DeleteDC", "GdiFlush", "GetObjectA", "GetObjectW", "GetDIBits",
        "SetDIBits", "BitBlt", "StretchBlt", "MaskBlt", "PlgBlt", "PatBlt", "SetDIBitsToDevice",
        "StretchDIBits", "TextOutA", "TextOutW", "ExtTextOutA", "ExtTextOutW", "LineTo", "Polyline",
        "PolylineTo", "Polygon", "PolyPolygon", "PolyPolyline", "PolyBezier", "PolyBezierTo", "Rectangle",
        "Ellipse", "RoundRect", "Arc", "Pie", "Chord", "FillRgn", "FrameRgn", "PaintRgn", "InvertRgn",
        "SetPixel", "GetPixel", "ExtFloodFill", "FloodFill", "FillPath", "StrokePath", "StrokeAndFillPath",
        "FillRect", "FrameRect", "InvertRect", "DrawFocusRect", "DrawIcon", "DrawTextA", "DrawTextW",
        "TabbedTextOutA", "TabbedTextOutW", "GrayStringA", "GrayStringW", "ScrollDC",
        "CreateCompatibleBitmap", "CreateDIBitmap", "LoadBitmapA", "LoadBitmapW",
        "SetPixelV", "PolyDraw", "PolyTextOutA", "PolyTextOutW", "ArcTo", "AngleArc", "PlayMetaFile",
        "PlayEnhMetaFile", "PlayMetaFileRecord", "PlayEnhMetaFileRecord", "GetBitmapBits", "SetBitmapBits",
        "CreatePatternBrush", "CreateBrushIndirect", "ExtCreatePen", "SetMapMode", "SetWindowOrgEx", "SetViewportOrgEx", "OffsetWindowOrgEx",
        "OffsetViewportOrgEx", "SetWorldTransform", "ModifyWorldTransform", "SelectClipRgn",
        "ExtSelectClipRgn", "IntersectClipRect", "ExcludeClipRect", "OffsetClipRgn", "SelectClipPath",
        "SetMetaRgn", "RestoreDC"
    };
    static int need = -1; int i;
    if (need < 0) {
        HMODULE g = GetModuleHandleA("GDI32.DLL");
        if (!g) g = LoadLibraryA("GDI32.DLL");
        need = g && !GetProcAddress(g, "CreateDIBSection");
    }
    if (!need) return 0;
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++)
        if (!rexl_ncmp(fn, names[i])) return 1;
    return 0;
}

/* DIB sections, but a GDI from before the longer bitmap headers (rexdibh.h):
 * REXSHIM's functions give it the header it knows.  CreateCompatibleBitmap of
 * those systems makes no bitmap like a section of 32 bits (NULL; measured on
 * NT 4.0 SP1). */
static int rexh_dibhdr(const char *fn)
{
    static const char *const names[] = { "CreateDIBSection", "CreateDIBitmap", "SetDIBits", "GetDIBits", "SetDIBitsToDevice", "StretchDIBits", "CreateCompatibleBitmap",
                                         "GetObjectW" };        /* (what the common controls of RetroExtender ask: rex_GetObjectW) */
    int i;
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++)
        if (!rexl_ncmp(fn, names[i])) return rexl_short_headers();
    return 0;
}

/* Windows NT 3.x: which window is in front, asked for every key of every picture (shimapi400.c) */
static int rexh_front(const char *fn)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && !rexl_ncmp(fn, "GetForegroundWindow");
}

/* A display of planes is described in a way modern libraries misread; the
 * ones known for it are shown a true-colour screen (src/shim/shimapi261.c).
 * Bound where such a display is, and on every system its owner may switch to
 * one: Windows NT up to 4.0 and Windows 9x. */
static int rexh_deep(const char *fn)
{
    static int need = -1;
    if (rexl_ncmp(fn, "GetDeviceCaps") && rexl_ncmp(fn, "CreateCompatibleBitmap")) return 0;      /* (both or none: the view is of one piece) */
    if (need < 0) {
        DWORD v = GetVersion(); HDC dc;
        need = (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5;
        if (!need && (dc = GetDC(NULL)) != NULL) { need = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES) < 8; ReleaseDC(NULL, dc); }
    }
    return need;
}

/* \Device\Afd, by which newer programs wait for sockets, came with Windows
 * NT 3.5: on 3.1 REXSHIM stands in for it (src/shim/shimapi264.c), on 3.5x
 * where no TCP/IP is installed (shimapi510.c); else the call goes through. */
static int rexh_afd(const char *fn)
{
    static const char *const names[] = { "NtDeviceIoControlFile", "NtCreateFile", "NtCancelIoFile" };
    DWORD v = GetVersion(); int i;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    for (i = 0; i < 3; i++) if (!rexl_ncmp(fn, names[i])) return 1;
    return 0;
}

/* Text by glyph index (src/shim/shimapi18.c): NT 3.x has no ETO_GLYPH_INDEX /
 * GGO_GLYPH_INDEX, and nothing before Windows 2000 knows GGO_UNHINTED, so
 * there REXSHIM's ExtTextOut / GetGlyphOutline stand in for the system's. */
static int rexh_glyphs(const char *fn)
{
    DWORD v = GetVersion();
    if (v & 0x80000000UL) return !rexl_ncmp(fn, "GetGlyphOutlineA");          /* GGO_BEZIER */
    if (LOBYTE(LOWORD(v)) < 5 && (!rexl_ncmp(fn, "ExtTextOutW") || !rexl_ncmp(fn, "ExtTextOutA"))) return 1;   /* (NT 4.0: ETO_PDY) */
    if (LOBYTE(LOWORD(v)) < 5 && (!rexl_ncmp(fn, "GetGlyphOutlineW") || !rexl_ncmp(fn, "GetGlyphOutlineA"))) return 1;
    if (LOBYTE(LOWORD(v)) == 3 && !rexl_ncmp(fn, "GetFontData")) return 1;                 /* (tables that are not there, remembered) */
    return 0;
}

/* GetSystemMetrics / GetSysColor with an index newer than the host's USER32:
 * NT 3.1 / 3.5 read past the table (garbage), later systems answer 0 - the
 * virtual screen on NT 3.51 / NT 4.0 / Windows 95, small icons and drag
 * thresholds on NT 3.x, tooltip and 3-D colours before Windows 98 / 2000 /
 * XP.  REXSHIM's versions supply them (src/shim/shimapi19.c). */
static int rexh_metrics(const char *fn)
{
    typedef int (WINAPI *P)(int);
    typedef HBRUSH (WINAPI *PB)(int);
    static int need = -1, needc = -1; HMODULE u;
    if (!rexl_ncmp(fn, "GetSystemMetrics")) {
        if (need < 0) {
            DWORD v = GetVersion(); P g;
            u = GetModuleHandleA("USER32.DLL"); if (!u) u = LoadLibraryA("USER32.DLL");
            g = u ? (P)GetProcAddress(u, "GetSystemMetrics") : NULL;
            if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) < 51) need = 1;   /* no range check */
            else need = g && g(78) == 0;                 /* SM_CXVIRTUALSCREEN */
        }
        return need;
    }
    if (!rexl_ncmp(fn, "GetSysColor")) {
        if (needc < 0) {
            PB b;
            u = GetModuleHandleA("USER32.DLL"); if (!u) u = LoadLibraryA("USER32.DLL");
            b = u ? (PB)GetProcAddress(u, "GetSysColorBrush") : NULL;
            needc = !b || !b(30);                        /* COLOR_MENUBAR, the newest */
        }
        return needc;
    }
    return 0;
}

/* EnumFontFamilies with the name of a font only later systems have
 * (src/shim/shimapi108.c): NT 3.x */
static int rexh_fontsub(const char *fn)
{
    DWORD v = GetVersion();
    if (!rexl_ncmp(fn, "GdipCreateHalftonePalette")) return 1;      /* a stub in the ReactOS / Wine GDI+ (shimapi108.c) */
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    return !rexl_ncmp(fn, "EnumFontFamiliesW");
}

/* text with characters the font lacks, taken from another font: NT 3.x and
 * 4.0 (src/shim/shimapi148.c) */
static int rexh_fback(const char *fn)
{
    static const char *const n[] = { "GetTextExtentPoint32W", "GetTextExtentPoint32A", "GetTextExtentPointW", "GetTextExtentPointA", "GetTextExtentExPointW", "GetTextExtentExPointA",
                                     "GetCharWidth32W", "GetCharWidthW", "GetCharABCWidthsW", "TextOutW", "TextOutA", "DrawTextW", "DrawTextA",
                                     "CreateFontIndirectW", "CreateFontIndirectA", "CreateFontW", "CreateFontA" /* shimapi149.c */ };
    DWORD v = GetVersion(); int i;
    if (v & 0x80000000UL) return !rexl_ncmp(fn, "CreateFontIndirectA") || !rexl_ncmp(fn, "CreateFontA");      /* fonts Windows 9x lacks (src/uni/uniface.h) */
    if (LOBYTE(LOWORD(v)) > 5) return 0;
    for (i = LOBYTE(LOWORD(v)) == 5 ? (int)(sizeof n / sizeof n[0]) - 4 : 0; i < (int)(sizeof n / sizeof n[0]); i++) if (!rexl_ncmp(fn, n[i])) return 1;      /* (2000, XP: names of fonts only, their GDI finds missing characters itself) */
    return 0;
}
/* ExpandEnvironmentStrings with a buffer of 64 K characters: the size does
 * not fit into the system's 16-bit count before Windows 2000 (shimapi214.c) */
static int rexh_env(const char *fn)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 5) return 0;
    return !rexl_ncmp(fn, "ExpandEnvironmentStringsA") || !rexl_ncmp(fn, "ExpandEnvironmentStringsW");
}

/* a .NET program's file in memory: the header as its maker signed it (shimapi115.c) */
static int rexh_map(const char *fn)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    return !rexl_ncmp(fn, "MapViewOfFile") || !rexl_ncmp(fn, "MapViewOfFileEx");
}

/* the registry of this computer asked for as another one's (shimapi116.c) */
static int rexh_regcon(const char *fn)
{
    DWORD v = GetVersion();
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) >= 5) return 0;
    return !rexl_ncmp(fn, "RegConnectRegistryA") || !rexl_ncmp(fn, "RegConnectRegistryW");
}

/* DrawText's Windows 95 format bits (ellipsis, DT_MODIFYSTRING, DT_EDITCONTROL,
 * hidden prefixes) and the answer to WM_NOTIFYFORMAT: USER32 of NT 3.1 / 3.5
 * has neither, the common controls need both (src/shim/shimapi22.c). */
static int rexh_text(const char *fn)
{
    static int old = -1; DWORD v = GetVersion();
    if (v & 0x80000000UL) return 0;
    if (!rexl_ncmp(fn, "SendMessageA") || !rexl_ncmp(fn, "SendMessageW") || !rexl_ncmp(fn, "SendDlgItemMessageA") || !rexl_ncmp(fn, "SendDlgItemMessageW")) return LOBYTE(LOWORD(v)) < 4;
    if (rexl_ncmp(fn, "DrawTextA") && rexl_ncmp(fn, "DrawTextW")) return 0;
    if (old < 0) {
        HDC dc = CreateCompatibleDC(NULL); RECT r; char a[8];
        a[0] = 'a'; a[1] = 0; SetRect(&r, 0, 0, 50, 50);
        old = dc ? DrawTextA(dc, a, 1, &r, DT_CALCRECT | DT_SINGLELINE | 0x00010000) == 0 : 0;   /* DT_MODIFYSTRING */
        if (dc) DeleteDC(dc);
    }
    return old;
}

/* DIALOGEX and MENUEX templates: NT 3.1 / 3.5 cannot read them; REXSHIM
 * rewrites them for the system's dialog manager and builds the menus
 * (src/shim/shimapi25.c, which decides by a probe at run time). */
static int rexh_res(const char *fn)
{
    static const char *const names[] = {
        "DialogBoxParamA", "DialogBoxParamW", "CreateDialogParamA", "CreateDialogParamW", "DialogBoxIndirectParamA",
        "DialogBoxIndirectParamW", "CreateDialogIndirectParamA", "CreateDialogIndirectParamW", "LoadMenuA", "LoadMenuW",
        "LoadMenuIndirectA", "LoadMenuIndirectW"
    };
    DWORD v = GetVersion(); int i;
    /* before Windows XP: the dialog functions (the first eight names) - a
     * template that names a common-control class gets the class registered
     * first, which Vista does by itself (shimapi25.c);
     * XP and 2003: for the font of a template alone ("Segoe UI Symbol" was
     * Tahoma Bold there: Rufus' window was a quarter too wide) */
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) <= 5)
        for (i = 0; i < 8; i++) if (!rexl_ncmp(fn, names[i])) return 1;
    /* Windows 9x: ReadFile / WriteFile refuse an OVERLAPPED structure for disk
     * files; REXSHIM does the positioned read / write (shimapi26.c), and keeps
     * the position in a disk opened as a device (shimapi245.c) */
    if (v & 0x80000000UL) return !rexl_ncmp(fn, "ReadFile") || !rexl_ncmp(fn, "WriteFile") || !rexl_ncmp(fn, "SetFilePointer");
    if (LOBYTE(LOWORD(v)) >= 4) return 0;
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++) if (!rexl_ncmp(fn, names[i])) return 1;
    return 0;
}

/* KERNEL32 of Windows 9x exports many NT functions as stubs ("xor eax,eax /
 * mov cl,n / jmp common": ERROR_CALL_NOT_IMPLEMENTED).  Such an export is not
 * the function: where REXSHIM implements the name, the import goes there.
 * *W names stay with REXUNI, those it has (a W function only REXSHIM has was
 * left at the stub before: GetNumberFormatW, WinRAR's sizes were empty).  The
 * generated "not available" list (ctx = REXH_BULK) does not take them over -
 * it could only fail the same way. */
#define REXH_BULK ((void *)1)
static int rexh_9x_stub(const char *fn, FARPROC p)
{
    int L;
    if (!p || !(GetVersion() & 0x80000000UL)) return 0;
    L = lstrlenA(fn);
    if (!L) return 0;
    if (rexl_empty9x(fn, p)) return 1;
    if (fn[L - 1] == 'W') { unsigned i; for (i = 0; i < REX_UNI_API_COUNT; i++) if (!rexl_ncmp(fn, REX_UNI_APIS[i])) return 0; }
    return rexl_stub9xn(fn, p);
}
/* I/O completion ports do not exist on 9x (CreateIoCompletionPort is a stub),
 * so the three functions go to REXSHIM's user-mode ports together.  On
 * Windows NT 3.5x the packets of REXSHIM's overlapped sockets go into the
 * system's port: it has to know which port a socket belongs to. */
static int rexh_9x_ports(const char *fn)
{
    DWORD v = GetVersion();
    if (!(v & 0x80000000UL)) return LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) >= 50 && !rexl_ncmp(fn, "CreateIoCompletionPort");
    return !rexl_ncmp(fn, "CreateIoCompletionPort") || !rexl_ncmp(fn, "GetQueuedCompletionStatus") ||
           !rexl_ncmp(fn, "PostQueuedCompletionStatus");
}

/* SystemParametersInfo: queries newer than the host fail there; REXSHIM's
 * version answers them from what the system has (src/shim/shimapi23.c).  On
 * Windows 9x only the ANSI function - the W twin is REXUNI's. */
static int rexh_spi(const char *fn)
{
    static int old = -1;
    if (rexl_ncmp(fn, "SystemParametersInfoA") && rexl_ncmp(fn, "SystemParametersInfoW")) return 0;
    if (GetVersion() & 0x80000000UL) return rexl_ncmp(fn, "SystemParametersInfoA") == 0;
    if (old < 0) { BOOL b = FALSE; old = !SystemParametersInfoA(0x1042, 0, &b, 0); }   /* SPI_GETCLIENTAREAANIMATION */
    return old;
}

/* Device-syntax paths ("\\?\C:\dir"): Windows NT before 4.0 takes the prefix
 * for a network name (error 53 after seconds).  The path-taking file
 * functions go to REXSHIM there, which removes it (shimapi26.c). */
static int rexh_devpath(const char *fn)
{
    static const char *const names[] = {
        "CreateFileW", "CreateFileA", "CreateDirectoryW", "CreateDirectoryA", "CreateDirectoryExW", "RemoveDirectoryW",
        "RemoveDirectoryA", "DeleteFileW", "DeleteFileA", "GetFileAttributesW", "GetFileAttributesA", "SetFileAttributesW",
        "SetFileAttributesA", "FindFirstFileW", "FindFirstFileA", "MoveFileW", "MoveFileA", "MoveFileExW",
        "MoveFileExA", "CopyFileW", "CopyFileA", "GetFullPathNameW", "GetDiskFreeSpaceW", "GetDiskFreeSpaceA", "GetVolumeInformationW", "GetVolumeInformationA",
        "GetDriveTypeW", "GetDriveTypeA", "SetCurrentDirectoryW", "GetTempFileNameW", "GetTempFileNameA", "GetTempPathW",
        "FindNextFileW", "FindNextFileA", "FindClose", "SetCurrentDirectoryA",
        /* NT 3.x ReadFile / WriteFile store through the byte-count pointer
         * unconditionally; NULL is allowed with OVERLAPPED (shimapi26.c) */
        "ReadFile", "WriteFile",
        /* NT 3.1's emulated completion ports see overlapped I/O through these */
        "ConnectNamedPipe", "CloseHandle"
    };
    DWORD v = GetVersion(); int i;
    /* Windows 9x: ReadFile / WriteFile refuse an OVERLAPPED structure for disk
     * files; REXSHIM does the positioned read / write (shimapi26.c), and keeps
     * the position in a disk opened as a device (shimapi245.c) */
    if (v & 0x80000000UL) return !rexl_ncmp(fn, "ReadFile") || !rexl_ncmp(fn, "WriteFile");
    if (LOBYTE(LOWORD(v)) >= 4) return 0;
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++) if (!rexl_ncmp(fn, names[i])) return 1;
    return 0;
}

/* FillRect with "system colour index + 1" as the brush: Windows NT 3.1 takes
 * the number for a brush handle and fills with the DC's own brush instead
 * (NT 3.51 and later translate it).  Probed, not taken from a version: a
 * monochrome memory DC, filled white, then with "window text + 1". */
static int rexh_sysbrush(const char *fn)
{
    static int need = -1;
    if (rexl_ncmp(fn, "FillRect")) return 0;
    if (need < 0) {
        HDC dc = CreateCompatibleDC(NULL); RECT rc; COLORREF c = GetSysColor(COLOR_WINDOWTEXT);
        need = 0;
        if (dc && GetRValue(c) + GetGValue(c) + GetBValue(c) < 3 * 128) {
            SetRect(&rc, 0, 0, 1, 1);
            FillRect(dc, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH));
            FillRect(dc, &rc, (HBRUSH)(ULONG_PTR)(COLOR_WINDOWTEXT + 1));
            need = GetPixel(dc, 0, 0) != RGB(0, 0, 0);
        }
        if (dc) DeleteDC(dc);
    }
    return need;
}

/* CreateDC / CreateIC with the device name "\\.\DISPLAY1": only systems with
 * multiple monitor support (Windows 98, 2000 and later) open it; elsewhere
 * REXSHIM maps it to "DISPLAY" (shimapi12.c). */
static int rexh_dispdc(const char *fn)
{
    HMODULE u;
    if (rexl_ncmp(fn, "CreateDCA") && rexl_ncmp(fn, "CreateDCW") && rexl_ncmp(fn, "CreateICA") && rexl_ncmp(fn, "CreateICW"))
        return 0;
    u = GetModuleHandleA("USER32.DLL");
    if (!u) u = LoadLibraryA("USER32.DLL");
    return !u || GetProcAddress(u, "GetMonitorInfoA") == NULL;
}

/* NtQuerySystemInformation: Windows NT before 2000 gives the process list
 * (class 5) with a shorter process header than programs for Windows 7 read.
 * REXSHIM's function converts it (shimapi29.c). */
static int rexh_sysinfo(const char *fn)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 5 && sizeof(void *) == 4 && !rexl_ncmp(fn, "NtQuerySystemInformation");
}
/* DeviceIoControl: IOCTL_STORAGE_QUERY_PROPERTY does not exist before
 * Windows 2000; REXSHIM answers the device descriptor on NT 3.x / 4.0 and,
 * for the drive handles it makes there ("\\.\X:"), on Windows 9x
 * (shimapi26.c), and passes every other code on. */
static int rexh_storage(const char *fn)
{
    DWORD v = GetVersion();
    /* (Windows 2000 too: the codes with 64-bit sizes and _EX came with XP;
     * XP and 2003: a program may pass no place for the number of bytes, which
     * they would write to all the same - Rufus fell over it) */
    return ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) <= 5) && !rexl_ncmp(fn, "DeviceIoControl");
}
/* Windows 9x cannot offer a named pipe.  REXSHIM's pipes (shimapi30.c) are
 * made of sections and events, so every function that takes a pipe handle
 * or a pipe name goes there; a handle or name that is not a pipe of ours is
 * passed on to the system.  CreateFileA also for "\\.\X:" (shimapi26.c).
 * The wide forms are REXUNI's, which calls these. */
static int rexh_pipe9x(const char *fn)
{
    static const char *const names[] = {
        "CreateNamedPipeA", "CreateFileA", "ConnectNamedPipe", "DisconnectNamedPipe", "CloseHandle", "PeekNamedPipe",
        "WaitNamedPipeA", "SetNamedPipeHandleState", "GetNamedPipeHandleStateA", "GetNamedPipeInfo", "TransactNamedPipe",
        "CallNamedPipeA", "FlushFileBuffers", "GetFileType", "GetOverlappedResult", "CancelIo",
        /* directory handles (shimapi32.c) */
        "GetFileInformationByHandle", "GetFileTime", "SetFileTime", "GetFileSize" };
    int i;
    if (!(GetVersion() & 0x80000000UL)) return 0;
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++) if (!rexl_ncmp(fn, names[i])) return 1;
    return 0;
}

/* Windows 9x: the functions that give or take process ids go through
 * REXSHIM, which shows the program ids of the kind Windows NT has
 * (src/common/rexpid.h, shimapi.c). */
static int rexh_pid9x(const char *fn)
{
    static const char *const names[] = {
        "GetCurrentProcessId", "OpenProcess", "GetWindowThreadProcessId", "CreateToolhelp32Snapshot",
        "Process32First", "Process32Next", "Thread32First", "Thread32Next", "Module32First", "Module32Next",
        "Heap32ListFirst", "Heap32ListNext", "Heap32First", "Heap32Next", "Toolhelp32ReadProcessMemory",
        "TerminateProcess" };
    int i;
    if (!(GetVersion() & 0x80000000UL)) return 0;
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++) if (!rexl_ncmp(fn, names[i])) return 1;
    return 0;
}

/* Windows 9x: the token functions are "not implemented" stubs there; REXSHIM
 * answers them as for an administrator (shimapi60.c) */
static int rexh_tok9x(const char *fn)
{
    static const char *const names[] = {
        "OpenProcessToken", "OpenThreadToken", "AdjustTokenPrivileges", "LookupPrivilegeValueA",
        "LookupPrivilegeValueW", "LookupPrivilegeNameA", "LookupPrivilegeNameW", "GetTokenInformation" };
    int i;
    if (!(GetVersion() & 0x80000000UL)) return 0;
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++) if (!rexl_ncmp(fn, names[i])) return 1;
    return 0;
}

/* Windows 9x: a critical section filled in at compile time, as Wine, ReactOS
 * and C libraries of today do, is refused there; ours initialises it first
 * (shimapi240.c) */
static int rexh_cs9x(const char *fn)
{
    /* NT: DeleteCriticalSection takes debugging data of a DLL's own for its own (3.x: and reads through the NULL of a section that was never initialised) */
    if (!(GetVersion() & 0x80000000UL)) return LOBYTE(LOWORD(GetVersion())) < 6 && !rexl_ncmp(fn, "DeleteCriticalSection");
    return !rexl_ncmp(fn, "EnterCriticalSection") || !rexl_ncmp(fn, "DeleteCriticalSection") || !rexl_ncmp(fn, "TryEnterCriticalSection") || !rexl_ncmp(fn, "InitializeCriticalSectionAndSpinCount");
}

/* Windows 9x: HeapFree(heap, 0, NULL) is an access violation there, handled at
 * great cost and with a risk (shimapi242.c) */
static int rexh_heap9x(const char *fn) { return (GetVersion() & 0x80000000UL) && !rexl_ncmp(fn, "HeapFree"); }

/* SHGetFileInfo answers with the shell's image list, which the common
 * controls REX puts beside programs cannot read (shimapi241.c): where the
 * system's COMCTL32 is too old (95, 98, NT 4.0) */
static HMODULE rexh_probe_load(const char *dll, int sysonly);
static int rexh_sysil(const char *fn)
{
    static int old = -1; DWORD v = GetVersion();
    if (rexl_ncmp(fn, "SHGetFileInfoA") && rexl_ncmp(fn, "SHGetFileInfo") && ((v & 0x80000000UL) || rexl_ncmp(fn, "SHGetFileInfoW"))) return 0;      /* (9x: the wide one is a stub, taken over anyway) */
    if (old < 0) {
        HMODULE m = NULL;
        if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) == 4) m = rexh_probe_load("COMCTL32.DLL", 1);
        old = m && !GetProcAddress(m, REX_CC_NEEDS);
    }
    return old;
}

/* GetLocaleInfo: a host that refuses LOCALE_SISO639LANGNAME (NT 3.1,
 * measured with LCTEST) gets REXSHIM's, which answers the later LCTYPEs from
 * its locale name table and passes everything else on (shimapi33.c). */
static int rexh_nls(const char *fn)
{
    typedef int (WINAPI *P)(LCID, LCTYPE, LPWSTR, int);
    static int old = -1;
    if (rexl_ncmp(fn, "GetLocaleInfoW") && rexl_ncmp(fn, "GetLocaleInfoA") && rexl_ncmp(fn, "GetDateFormatW") && rexl_ncmp(fn, "GetTimeFormatW")) return 0;   /* (the last two: shimapi166.c) */
    if (old < 0) {
        P w = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetLocaleInfoW"); WCHAR b[16];
        old = !(GetVersion() & 0x80000000UL) && w && w(0x0409, 0x59, b, 16) == 0;
    }
    return old;
}
#include "rexuini.h"
/* Profile (.INI) files in UTF-16: a host whose own functions cannot read one
 * (NT 3.1, measured with INITEST; Windows 9x has no Unicode profile files)
 * gets REXSHIM's, which do such files themselves and pass every other file
 * on (shimapi72.c).  NT 3.x and 4.0 are asked with a file of their own (rexuini.h). */
static int rexh_ini(const char *fn)
{
    static const char *const names[] = {
        "GetPrivateProfileStringW", "GetPrivateProfileStringA", "GetPrivateProfileIntW", "GetPrivateProfileIntA",
        "GetPrivateProfileSectionW", "GetPrivateProfileSectionA", "WritePrivateProfileStringW",
        "WritePrivateProfileStringA", "WritePrivateProfileSectionW", "WritePrivateProfileSectionA" };
    static int old = -1; int i;
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++) if (!rexl_ncmp(fn, names[i])) break;
    if (i == (int)(sizeof names / sizeof names[0])) return 0;
    if (old < 0) old = rexl_no_uini();
    return old;
}
/* Comparing without regard to case: a host that calls a space and a
 * carriage return equal that way (NT 3.1, measured with SCTEST) gets
 * REXSHIM's functions, which check the system's "equal" again with case
 * (shimapi73.c). */
static int rexh_cmp(const char *fn)
{
    static int old = -1;
    if (rexl_ncmp(fn, "lstrcmpiW") && rexl_ncmp(fn, "lstrcmpiA") && rexl_ncmp(fn, "CompareStringW") && rexl_ncmp(fn, "CompareStringA")) return 0;
    if (old < 0) old = !(GetVersion() & 0x80000000UL) && lstrcmpiA(" ", "\r") == 0;
    return old;
}
/* OleLoadPicture / OleLoadPicturePath make device-dependent bitmaps before
 * Windows XP; REXSHIM gives programs a DIB section (shimapi77.c) */
static int rexh_pic(const char *fn)
{
    DWORD v = GetVersion();
    if (rexl_ncmp(fn, "OleLoadPicturePath") && rexl_ncmp(fn, "OleLoadPicture")) return 0;
    return (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5 || (LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v)) == 0);
}
/* InterlockedIncrement / InterlockedDecrement return the new value since
 * Windows NT 4.0 and Windows 98; before, only a number of its sign.  Measured
 * here; where so, programs get REXSHIM's (shimapi75.c). */
static int rexh_ilk(const char *fn)
{
    static int old = -1;
    if (rexl_ncmp(fn, "InterlockedIncrement") && rexl_ncmp(fn, "InterlockedDecrement")) return 0;
    if (old < 0) { LONG v = 5, r = InterlockedIncrement(&v), d; v = 9; d = InterlockedDecrement(&v); old = r != 6 || d != 8; }
    return old;
}
/* IsDialogMessage and EndDialog on Windows NT 3.x: REXSHIM's handles the
 * keys of dialogs that hold child dialogs first, and runs the loop of the
 * modal dialogs it creates (shimapi76.c, shimapi25.c). */
static int rexh_dlgnav(const char *fn)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    return !rexl_ncmp(fn, "IsDialogMessageA") || !rexl_ncmp(fn, "IsDialogMessageW") || !rexl_ncmp(fn, "IsDialogMessage") ||
           !rexl_ncmp(fn, "EndDialog");
}
/* SetWindowLong / SetClassLong / RegisterClass(Ex) on Windows NT 3.x and 4.0:
 * REXSHIM calls the window procedures programs install through a thunk that
 * restores the stack, as later USER32 does, and gives classes without an
 * hInstance the program's module (shimapi80.c). */
static int rexh_wndproc(const char *fn)
{
    DWORD v = GetVersion();
    if ((!rexl_ncmp(fn, "RegisterClassA") || !rexl_ncmp(fn, "RegisterClassExA") ||       /* backgrounds of the later system colours (shimapi80.c) */
         (!(v & 0x80000000UL) && (!rexl_ncmp(fn, "RegisterClassW") || !rexl_ncmp(fn, "RegisterClassExW")))) &&
        (LOBYTE(LOWORD(v)) < 5 || (LOBYTE(LOWORD(v)) == 5 && !HIBYTE(LOWORD(v))))) return 1;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) > 4) return 0;
    if (!rexl_ncmp(fn, "SetWindowLongW") || !rexl_ncmp(fn, "SetWindowLongA") ||
           !rexl_ncmp(fn, "GetWindowLongW") || !rexl_ncmp(fn, "GetWindowLongA") ||
           !rexl_ncmp(fn, "SetClassLongW") || !rexl_ncmp(fn, "SetClassLongA") ||
           !rexl_ncmp(fn, "GetClassLongW") || !rexl_ncmp(fn, "GetClassLongA") ||
           !rexl_ncmp(fn, "RegisterClassW") || !rexl_ncmp(fn, "RegisterClassA") ||
           !rexl_ncmp(fn, "RegisterClassExW") || !rexl_ncmp(fn, "RegisterClassExA") ||
           !rexl_ncmp(fn, "GetClassInfoW") || !rexl_ncmp(fn, "GetClassInfoA") ||
           !rexl_ncmp(fn, "GetClassInfoExW") || !rexl_ncmp(fn, "GetClassInfoExA") ||
           !rexl_ncmp(fn, "CallWindowProcW") || !rexl_ncmp(fn, "CallWindowProcA")) return 1;        /* (programs have their own procedures' addresses) */
    if (LOBYTE(LOWORD(v)) == 4) return 0;                 /* NT 4.0: the window procedures only */
    return !rexl_ncmp(fn, "UnregisterClassW") || !rexl_ncmp(fn, "UnregisterClassA") ||
           !rexl_ncmp(fn, "DefWindowProcW") || !rexl_ncmp(fn, "DefWindowProcA") || !rexl_ncmp(fn, "EnableScrollBar");
}
/* Stock objects the system answers NULL for: DEFAULT_GUI_FONT (before
 * 95 / NT 4.0), DC_BRUSH / DC_PEN (before 2000) - REXSHIM's GetStockObject,
 * and its SelectObject where the DC objects are missing (shimapi81.c).  A
 * stock object cannot be deleted: DeleteObject knows REXSHIM's own. */
static int rexh_stock(const char *fn)
{
    if (!rexl_ncmp(fn, "GetStockObject") || !rexl_ncmp(fn, "DeleteObject")) return GetStockObject(17) == NULL || GetStockObject(18) == NULL;
    if (!rexl_ncmp(fn, "SelectObject")) return GetStockObject(18) == NULL;
    return 0;
}
/* VerQueryValue on Windows NT 3.x writes into the sub-block name: REXSHIM
 * passes a copy (shimapi81.c). */
static int rexh_verq(const char *fn)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    return !rexl_ncmp(fn, "VerQueryValueW") || !rexl_ncmp(fn, "VerQueryValueA");
}
/* IsValidCodePage / GetCPInfo / GetCPInfoEx for CP_UTF8 where the system
 * has no such code page (before NT 4.0 / 98): REXSHIM's (shimapi82.c). */
static int rexh_utf8(const char *fn)
{
    if (IsValidCodePage(65001)) return 0;
    return !rexl_ncmp(fn, "IsValidCodePage") || !rexl_ncmp(fn, "GetCPInfo") ||
           !rexl_ncmp(fn, "GetCPInfoExA") || !rexl_ncmp(fn, "GetCPInfoExW") ||
           (!(GetVersion() & 0x80000000UL) && (!rexl_ncmp(fn, "SetConsoleOutputCP") || !rexl_ncmp(fn, "GetConsoleOutputCP") || !rexl_ncmp(fn, "WriteConsoleA")));      /* shimapi513.c */
}
/* LOCALE_INVARIANT refused by the system (before 2000/XP): REXSHIM's
 * CompareString, LCMapString, GetLocaleInfo and GetStringTypeEx map it
 * (shimapi83.c). */
static int rexh_lcid(const char *fn)
{
    static int no = -1;
    if (rexl_ncmp(fn, "CompareStringA") && rexl_ncmp(fn, "CompareStringW") && rexl_ncmp(fn, "LCMapStringA") &&
        rexl_ncmp(fn, "LCMapStringW") && rexl_ncmp(fn, "GetLocaleInfoA") && rexl_ncmp(fn, "GetLocaleInfoW") &&
        rexl_ncmp(fn, "GetStringTypeExA") && rexl_ncmp(fn, "GetStringTypeExW")) return 0;
    if (no < 0) { WCHAR a[2]; a[0] = 'a'; a[1] = 0; no = !(GetVersion() & 0x80000000UL) && CompareStringW(0x007F, 0, a, 1, a, 1) == 0; }
    return no;
}
/* LoadImage / LoadIcon on NT 3.x: REXSHIM's choice of icon image and its
 * .bmp / .ico file reading (shimapi41.c). */
static int rexh_img(const char *fn)
{
    DWORD v = GetVersion();
    if (LOBYTE(LOWORD(v)) >= 6) return 0;                         /* 9x, NT 4.0 - XP: PNG icon images; 9x: 32-bit ones too */
    return !rexl_ncmp(fn, "LoadImageA") || !rexl_ncmp(fn, "LoadImageW") || !rexl_ncmp(fn, "LoadIconA") || !rexl_ncmp(fn, "LoadIconW") || !rexl_ncmp(fn, "CreateIconFromResourceEx") || !rexl_ncmp(fn, "CreateIconFromResource") ||
           /* icons of any size and with alpha before Windows XP (shimapi146.c) */
           !rexl_ncmp(fn, "GetIconInfo") || !rexl_ncmp(fn, "DestroyIcon") || !rexl_ncmp(fn, "CopyIcon") || !rexl_ncmp(fn, "CreateIconIndirect") ||
           !rexl_ncmp(fn, "DrawIcon") || !rexl_ncmp(fn, "DrawIconEx") || !rexl_ncmp(fn, "CopyImage") ||
           /* NT 4.0 loads no bitmap resource with a V4 / V5 header */
           (LOBYTE(LOWORD(v)) == 4 && !(v & 0x80000000UL) && (!rexl_ncmp(fn, "LoadBitmapA") || !rexl_ncmp(fn, "LoadBitmapW"))) ||
           (LOBYTE(LOWORD(v)) == 3 && (!rexl_ncmp(fn, "ExtractIconA") || !rexl_ncmp(fn, "ExtractIconW")));
}
/* Job objects (Windows 2000): REXSHIM's need CloseHandle to see a job's
 * handle closed (kill-on-close).  NT 3.x and Windows 9x bind CloseHandle
 * already (completion ports, pipes); this adds NT 4.0. */
static int rexh_jobs(const char *fn)
{
    DWORD v = GetVersion();
    /* 2000 has jobs, but none that ends with its last handle (rexjob.h) */
    if (LOWORD(v) == 5 && !(v & 0x80000000UL)) return !rexl_ncmp(fn, "SetInformationJobObject") || !rexl_ncmp(fn, "QueryInformationJobObject");
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 4 || rexl_ncmp(fn, "CloseHandle")) return 0;
    return GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "CreateJobObjectW") == NULL;
}
/* IP Helper / NLA (shimapi43.c): the system's GetAdaptersAddresses before
 * Vista fills the XP layout only (no OnLinkPrefixLength, gateways, LUID, ...),
 * which programs built today read; REXSHIM's builds the Vista one from it.
 * NLA (WSALookupService with NS_NLA) is XP: Winsock 2 of 98 / NT 4.0 / 2000
 * has the calls but no NLA provider. */
static int rexh_net(const char *fn)
{
    DWORD v = GetVersion(); int nt = !(v & 0x80000000UL);
    int maj = LOBYTE(LOWORD(v)), mnr = HIBYTE(LOWORD(v));
    if (!rexl_ncmp(fn, "GetAdaptersAddresses")) return maj < 6;
    if (!rexl_ncmp(fn, "WSALookupServiceBeginW") || !rexl_ncmp(fn, "WSALookupServiceBeginA") ||
        !rexl_ncmp(fn, "WSALookupServiceNextW") || !rexl_ncmp(fn, "WSALookupServiceNextA") ||
        !rexl_ncmp(fn, "WSALookupServiceEnd"))
        return !nt || maj < 5 || (maj == 5 && mnr < 1);
    return 0;
}
/* the network DLLs: all of the system's or all of REXNET.DLL's, asked when the program runs (shimapi385.c) - every function of
 * the group comes by REXSHIM; there the system's CRYPT32 gets a second check of certificates too (shimapi384.c) */
#include "rexnetgrp.h"
static int rexh_netgrp(const char *fn)
{
    int a = 0, b = REX_NETGRP_COUNT, m; const char *p, *q;
    if (LOBYTE(LOWORD(GetVersion())) >= 6) return 0;
    while (a < b) {
        m = (a + b) / 2;
        for (p = fn, q = REX_NETGRP[m]; *p && *p == *q; p++, q++) ;
        if (*p == *q) return 1;
        if ((unsigned char)*p < (unsigned char)*q) b = m; else a = m + 1;
    }
    return 0;
}
/* who checks a signature gets the original of a file REX prepared (shimapi246.c), on every system */
static int rexh_signed(const char *fn)
{
    DWORD v = GetVersion();
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v)) >= 1 && !rexl_ncmp(fn, "CryptMsgOpenToDecode")) return 1;     /* XP: SHA-256 (shimapi246.c) */
    return !rexl_ncmp(fn, "CryptQueryObject") || !rexl_ncmp(fn, "WinVerifyTrust") || !rexl_ncmp(fn, "WinVerifyTrustEx");
}
/* Token rights (shimapi48.c): TOKEN_ALL_ACCESS of today's headers includes
 * TOKEN_ADJUST_SESSIONID, which NT before 5.0 does not grant */
static int rexh_token(const char *fn)
{
    DWORD v = GetVersion();
    /* what a program that takes the system for Windows Vista or later asks of a token: elevated? (shimapi60.c) */
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 6 && (!rexl_ncmp(fn, "GetTokenInformation") || !rexl_ncmp(fn, "AdjustTokenPrivileges"))) return 1;     /* (privileges taken away for good) */
    /* known accounts that came with Vista to 8 (integrity labels, "all packages"): shimapi4.c asks Windows first */
    if (!(v & 0x80000000UL) && (LOBYTE(LOWORD(v)) < 6 || (LOBYTE(LOWORD(v)) == 6 && HIBYTE(LOWORD(v)) < 2)) && !rexl_ncmp(fn, "CreateWellKnownSid")) return 1;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 5) return 0;
    return !rexl_ncmp(fn, "OpenProcessToken") || !rexl_ncmp(fn, "OpenThreadToken");
}
/* Is this a 64-bit Windows?  2000 with a service pack and XP answer themselves; a set-up of an x64 program may be told yes (shimapi530.c, which asks the
 * system first) */
static int rexh_wow(const char *fn)
{
#ifdef _WIN64
    (void)fn; return 0;
#else
    static const char *const f[] = { "IsWow64Process", "GetNativeSystemInfo", "GetSystemWow64DirectoryA", "GetSystemWow64DirectoryW", "Wow64DisableWow64FsRedirection",
        "Wow64RevertWow64FsRedirection", "Wow64EnableWow64FsRedirection" }; DWORD v = GetVersion(); int i;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 5) return 0;
    for (i = 0; i < 7; i++) if (!rexl_ncmp(fn, f[i])) return 1;
    return 0;
#endif
}
/* Privilege names newer than the system (shimapi48.c): every NT before 10 */
static int rexh_priv(const char *fn)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 10) return 0;
    return !rexl_ncmp(fn, "LookupPrivilegeValueA") || !rexl_ncmp(fn, "LookupPrivilegeValueW");
}
/* NT 3.x's SHELL32 numbers its own functions 1-80 (3.51: 1-122): an import of
 * ILClone (#18) or SHChangeNotifyRegister (#2) by ordinal would bind to
 * whatever NT 3.x numbers so.  Every ordinal of SHELL32 is taken as absent
 * there, so the import goes to REXSHIM under its name (rexordmap.h); one
 * with no name known stays unresolved rather than call another function. */
static int rexh_shell_ns_ord(const char *dll, unsigned o, HMODULE m)
{
    DWORD v = GetVersion();
    if (lstrcmpiA(dll, "shell32.dll") && lstrcmpiA(dll, "shell32")) return 0;
    if (o == 680 && m && rexl_shell680(m)) return 1;
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4;
}
/* Load a DLL to ask what the system has: the system folder's copy when there
 * is one (not a same-named copy in the current folder - an installer's
 * temporary folder or a package holds ReactOS runtime DLLs that would answer
 * instead; sysonly: never such a copy), and without the system's error boxes: an unloadable candidate is
 * an answer ("absent"), not a message to the user (NT 3.1 showed "Entry
 * Point Not Found" for such a probe). */
static HMODULE rexh_probe_load(const char *dll, int sysonly)
{
    static char miss[48][32]; static int nmiss;             /* DLLs that are not there: each function imported from one asks again */
    char p[MAX_PATH]; UINT n, em; HMODULE m = NULL; int i, sep = 0;
    for (i = 0; dll[i]; i++) if (dll[i] == '\\' || dll[i] == '/' || dll[i] == ':') sep = 1;
    if (!sep && !sysonly) for (i = 0; i < nmiss; i++) if (!lstrcmpiA(miss[i], dll)) return NULL;
    em = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    n = sep ? 0 : GetSystemDirectoryA(p, MAX_PATH);
    if (n && n + (UINT)lstrlenA(dll) + 2 < MAX_PATH) {
        p[n] = '\\'; lstrcpyA(p + n + 1, dll);
        if (GetFileAttributesA(p) != 0xFFFFFFFFUL) m = LoadLibraryA(p);
        /* COMCTL32 of Windows NT 3.1 can be loaded once in a process only: freed and loaded again it refuses (measured: the first
         * question found it, the second not, and programs got the common controls under the wrong name at their first start).
         * It stays loaded. */
        if (m && !(GetVersion() & 0x80000000UL) && LOWORD(GetVersion()) == 0x0A03 && !lstrcmpiA(dll, "COMCTL32.DLL")) { static int kept; if (!kept) { kept = 1; LoadLibraryA(p); } }
    }
    if (!m && (!sysonly || sep)) m = LoadLibraryA(dll);
    SetErrorMode(em);
    if (!m && !sep && !sysonly && nmiss < 48 && lstrlenA(dll) < 32) lstrcpyA(miss[nmiss++], dll);
    return m;
}
/* comctl32's DefSubclassProc (#413) on NT 3.x: REXSHIM's, which answers
 * WM_PRINT (shimapi87.c) and passes everything else to the system's */
static int rexh_defsub(const char *dll, const char *fn)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    if (lstrcmpiA(dll, "comctl32.dll") && lstrcmpiA(dll, "comctl32")) return 0;
    return !rexl_ncmp(fn, "#413") || !rexl_ncmp(fn, "DefSubclassProc");
}
/* menu item text on NT 3.x: symbols the menu font lacks, MFT_RIGHTJUSTIFY (shimapi88.c) */
static int rexh_menu(const char *fn)
{
    DWORD v = GetVersion();
    if (LOWORD(v) == 4 && !(v & 0x80000000UL)) return !rexl_ncmp(fn, "InsertMenuW") || !rexl_ncmp(fn, "AppendMenuW") || !rexl_ncmp(fn, "ModifyMenuW");      /* (dots and dashes) */
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    return !rexl_ncmp(fn, "InsertMenuW") || !rexl_ncmp(fn, "InsertMenuA") || !rexl_ncmp(fn, "AppendMenuW") ||
           !rexl_ncmp(fn, "AppendMenuA") || !rexl_ncmp(fn, "ModifyMenuW") || !rexl_ncmp(fn, "ModifyMenuA") ||
           !rexl_ncmp(fn, "InsertMenuItemW") || !rexl_ncmp(fn, "InsertMenuItemA") ||
           !rexl_ncmp(fn, "SetMenuItemInfoW") || !rexl_ncmp(fn, "SetMenuItemInfoA") ||
           !rexl_ncmp(fn, "GetMenuStringW") || !rexl_ncmp(fn, "GetMenuStringA") || !rexl_ncmp(fn, "GetMenuState") ||
           !rexl_ncmp(fn, "CheckMenuItem") || !rexl_ncmp(fn, "EnableMenuItem") ||
           !rexl_ncmp(fn, "DeleteMenu") || !rexl_ncmp(fn, "RemoveMenu") || !rexl_ncmp(fn, "SetMenuItemBitmaps") ||
           !rexl_ncmp(fn, "SetMenu") ||                                                              /* shimapi154.c */
           !rexl_ncmp(fn, "TrackPopupMenu") || !rexl_ncmp(fn, "TrackPopupMenuEx");       /* shimapi150.c */
}
/* Windows NT 3.1 keeps 8.3 names on FAT; REXSHIM keeps the long ones
 * (shimapi90.c).  The functions that take a file's path beside those of
 * rexh_devpath: shimapi164.c */
static int rexh_path31(const char *fn)
{
    static const char *const n[] = {
        "SearchPathW", "SearchPathA", "OpenFile", "_lopen", "_lcreat", "FindFirstChangeNotificationW", "FindFirstChangeNotificationA",
        "GetFileSecurityW", "GetFileSecurityA", "SetFileSecurityW", "SetFileSecurityA",
        "AddFontResourceW", "AddFontResourceA", "RemoveFontResourceW", "RemoveFontResourceA", "CreateScalableFontResourceW", "CreateScalableFontResourceA",
        "GetEnhMetaFileW", "GetEnhMetaFileA", "CopyEnhMetaFileW", "CopyEnhMetaFileA", "CreateEnhMetaFileW", "CreateEnhMetaFileA",
        "GetMetaFileW", "GetMetaFileA", "CopyMetaFileW", "CopyMetaFileA", "CreateMetaFileW", "CreateMetaFileA",
        "WinHelpW", "WinHelpA", "FindExecutableW", "FindExecutableA",
        "sndPlaySoundW", "sndPlaySoundA", "PlaySoundW", "PlaySoundA", "mmioOpenW", "mmioOpenA",
        "mciSendStringW", "mciSendStringA", "mciSendCommandW", "mciSendCommandA",
        "VerInstallFileW", "VerInstallFileA", "VerFindFileW", "VerFindFileA", "RegLoadKeyW", "RegLoadKeyA", "RegSaveKeyW", "RegSaveKeyA",   /* shimapi408.c */
        "LZOpenFileW", "LZOpenFileA", "LZClose", NULL                                                                                              /* shimapi113.c */
    };
    DWORD v = GetVersion(); int i;
    /* 3.5 and 3.51 too: their fonts lie in SYSTEM, and "<Windows>\\FONTS\\ARIAL.TTF" is there for files only (shimapi90.c, fonts90) */
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && (!rexl_strnicmp(fn, "AddFontResource", 15) || !rexl_strnicmp(fn, "RemoveFontResource", 18)) && fn[lstrlenA(fn) - 3] != 'E') return 1;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50) return 0;
    for (i = 0; n[i]; i++) if (!rexl_ncmp(n[i], fn)) return 1;
    return 0;
}
/* MCI before Windows 2000: films, MP3 and WMA through RetroExtender's
 * DirectShow where the system has none (shimapi281.c) */
static int rexh_mci(const char *fn)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 5) return 0;
    return !rexl_ncmp(fn, "mciSendStringW") || !rexl_ncmp(fn, "mciSendStringA") || !rexl_ncmp(fn, "mciSendCommandW") || !rexl_ncmp(fn, "mciSendCommandA");
}
/* VERSION.DLL's file functions: the long names of FAT drives (NT 3.1), the
 * 16-bit system files without version information (NT 3.x), the runtime DLLs
 * the system folder has not (shimapi90.c), tools of Windows 7's system folder
 * before it (shimapi140.c) */
static int rexh_lfn(const char *fn)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) > 6 || (LOBYTE(LOWORD(v)) == 6 && HIBYTE(LOWORD(v)) >= 1)) return 0;
    return !rexl_ncmp(fn, "GetFileVersionInfoSizeW") || !rexl_ncmp(fn, "GetFileVersionInfoW") ||
           !rexl_ncmp(fn, "GetFileVersionInfoSizeA") || !rexl_ncmp(fn, "GetFileVersionInfoA");
}
/* OLE drop targets on NT 3.x: File Manager drops (shimapi93.c) */
static int rexh_dnd(const char *fn)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    return !rexl_ncmp(fn, "RegisterDragDrop") || !rexl_ncmp(fn, "RevokeDragDrop") ||
           !rexl_ncmp(fn, "DragQueryFileW") || !rexl_ncmp(fn, "DragQueryFileA");
}
/* USER32's rectangle helpers on NT 3.x write through a NULL (shimapi94.c) */
static int rexh_rect(const char *fn)
{
    static const char *const n[] = { "SetRectEmpty", "SetRect", "CopyRect", "IsRectEmpty", "InflateRect",
                                     "OffsetRect", "EqualRect", "PtInRect", "IntersectRect", "UnionRect" };
    DWORD v = GetVersion(); int i;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    for (i = 0; i < (int)(sizeof n / sizeof n[0]); i++) if (!rexl_ncmp(fn, n[i])) return 1;
    return 0;
}
/* a program's kernel driver, or a program as a service, Windows NT before Vista (shimapi95.c) */
static int rexh_svc(const char *fn)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 6) return 0;
    return !rexl_ncmp(fn, "CreateServiceW") || !rexl_ncmp(fn, "CreateServiceA") ||
           !rexl_ncmp(fn, "StartServiceW") || !rexl_ncmp(fn, "StartServiceA") || !rexl_ncmp(fn, "NtLoadDriver") || !rexl_ncmp(fn, "NtUnloadDriver") ||
           !rexl_ncmp(fn, "OpenServiceW") || !rexl_ncmp(fn, "OpenServiceA") ||
           ((LOBYTE(LOWORD(v)) < 5 || !HIBYTE(LOWORD(v))) && (!rexl_ncmp(fn, "ChangeServiceConfigW") || !rexl_ncmp(fn, "ChangeServiceConfigA"))) ||      /* NT 3.1: ends the controller; before XP: accounts */
           /* an own-process service with an empty name, before Windows 2000 (shimapi99.c) */
           (LOBYTE(LOWORD(v)) < 5 && (!rexl_ncmp(fn, "StartServiceCtrlDispatcherW") || !rexl_ncmp(fn, "StartServiceCtrlDispatcherA") ||
                                      !rexl_ncmp(fn, "RegisterServiceCtrlHandlerW") || !rexl_ncmp(fn, "RegisterServiceCtrlHandlerA") || !rexl_ncmp(fn, "SetServiceStatus") || !rexl_ncmp(fn, "DeleteService") ||
                                      !rexl_ncmp(fn, "FormatMessageW") || !rexl_ncmp(fn, "FormatMessageA")));
}
/* shimapi96.c: kernel object names with "Global\\" / "Local\\" before Windows 2000 */
static int rexh_objns(const char *fn)
{
    static const char *const n[] = {
        "CreateMutexA", "CreateMutexW", "OpenMutexA", "OpenMutexW", "CreateEventA", "CreateEventW", "OpenEventA",
        "OpenEventW", "CreateSemaphoreA", "CreateSemaphoreW", "OpenSemaphoreA", "OpenSemaphoreW",
        "CreateFileMappingA", "CreateFileMappingW", "OpenFileMappingA", "OpenFileMappingW", NULL
    };
    DWORD v = GetVersion(); int i;
    if (LOBYTE(LOWORD(v)) >= 6) return 0;                                                  /* (from Windows 2000 on for private namespaces only, shimapi344.c) */
    for (i = 0; n[i]; i++) if (!rexl_ncmp(n[i], fn)) return !(v & 0x80000000UL) || fn[lstrlenA(fn) - 1] == 'A';     /* (Windows 9x: the wide ones are REXUNI's) */
    return 0;
}
/* CreateProcessAsUserW without a token means CreateProcess since Windows
 * Vista; the older function wants one (shimapi62.c): Windows Installer 5 waited for its server for ever on 2000 */
static int rexh_asuser(const char *fn)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 6 && !rexl_ncmp(fn, "CreateProcessAsUserW");
}
/* shimapi183.c: Winsock 2 on a system with Winsock 1.1 only (NT 3.x, Windows 95):
 * the calls WSOCK32 has too go through REXSHIM's layer when the program imports
 * WS2_32.  1 = take it, 0 = leave it, -1 = not one of these names.  (Another
 * DLL's "connect" or "send" is that DLL's.) */
static int rexh_sock11(const char *dll, const char *fn)
{
    static const char *const n[] = { "accept", "bind", "closesocket", "connect", "getpeername", "getsockname", "getsockopt",
        "ioctlsocket", "listen", "recv", "recvfrom", "select", "send", "sendto", "setsockopt", "shutdown", "socket",
        "WSAAsyncSelect", "WSAStartup",
        "gethostbyname", "gethostbyaddr", "gethostname", "getservbyname", "getservbyport", "getprotobyname", "getprotobynumber", NULL };      /* (shimapi510.c) */
    static int no = -1; int i;
    for (i = 0; n[i] && rexl_ncmp(n[i], fn); i++) ;
    if (!n[i]) return -1;
    if (lstrcmpiA(dll, "ws2_32.dll") && lstrcmpiA(dll, "ws2_32")) return lstrcmpiA(dll, "wsock32.dll") ? 0 : -1;
    if (no < 0) no = rexh_probe_load("WS2_32.DLL", 1) == NULL;
    return no ? 1 : -1;
}
/* USER32's wsprintf family without %p and %I64 (before Windows 2000, shimapi185.c) */
static int rexh_wsprintf(const char *fn)
{
    static int old = -1;
    if (fn[0] != 'w' || (rexl_ncmp(fn, "wsprintfA") && rexl_ncmp(fn, "wsprintfW") && rexl_ncmp(fn, "wvsprintfA") && rexl_ncmp(fn, "wvsprintfW"))) return 0;
    if (old < 0) { char b[40]; b[0] = 0; wsprintfA(b, "%p", (void *)0x12AB); old = lstrlenA(b) < 8; }
    return old;
}
/* texts of buttons, labels and captions on NT 3.x (shimapi187.c) */
static int rexh_ctltext(const char *fn)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 5 || fn[0] != 'S' || fn[1] != 'e' || fn[2] != 't') return 0;
    return !rexl_ncmp(fn, "SetWindowTextW") || !rexl_ncmp(fn, "SetWindowTextA") || !rexl_ncmp(fn, "SetDlgItemTextW") || !rexl_ncmp(fn, "SetDlgItemTextA");
}
/* named pipes with an integrity label, for local clients only, the first of their name: Windows NT before Vista (shimapi194.c) */
static int rexh_pipes(const char *fn)
{
    DWORD v = GetVersion();
    return fn[0] == 'C' && !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 6 && (!rexl_ncmp(fn, "CreateNamedPipeW") || !rexl_ncmp(fn, "CreateNamedPipeA"));
}
/* the clip box of a window that reaches over the edge of the screen, before Vista (shimapi189.c) */
static int rexh_clipbox(const char *fn)
{
    return fn[0] == 'G' && LOBYTE(LOWORD(GetVersion())) < 6 && !rexl_ncmp(fn, "GetClipBox");
}
/* window properties named by a global atom on NT 3.x (shimapi188.c) */
static int rexh_prop(const char *fn)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || (fn[0] != 'S' && fn[0] != 'G' && fn[0] != 'R')) return 0;
    return !rexl_ncmp(fn, "GetPropW") || !rexl_ncmp(fn, "GetPropA") || !rexl_ncmp(fn, "SetPropW") || !rexl_ncmp(fn, "SetPropA") ||
           !rexl_ncmp(fn, "RemovePropW") || !rexl_ncmp(fn, "RemovePropA");
}
/* lstrlen, lstrcpy, lstrcat of a NULL kill a program on NT 3.1 only (shimapi122.c) */
static int rexh_str(const char *fn)
{
    static const char *const n[] = { "lstrlenA", "lstrlenW", "lstrcpyA", "lstrcpyW", "lstrcatA", "lstrcatW", "lstrlen", "lstrcpy", "lstrcat" }; int i; DWORD v = GetVersion();
    if (fn[0] != 'l' || fn[1] != 's' || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50) return 0;
    for (i = 0; i < 9; i++) if (!rexl_ncmp(fn, n[i])) return 1;
    return 0;
}
/* The closing zero of a string in the registry, on Windows NT 3.x (shimapi123.c). */
static int rexh_regset(const char *fn)
{
    DWORD v = GetVersion();
    if (fn[0] != 'R' || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    return !rexl_ncmp(fn, "RegSetValueExA") || !rexl_ncmp(fn, "RegSetValueExW");
}
/* A joystick's description in the larger structure of Windows 95, on Windows NT 3.x (shimapi124.c). */
static int rexh_joy(const char *fn)
{
    DWORD v = GetVersion();
    if (fn[0] != 'j' || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    return !rexl_ncmp(fn, "joyGetDevCapsA") || !rexl_ncmp(fn, "joyGetDevCapsW");
}
/* The Open and Save dialogs on Windows NT 3.x: the structure of later
 * systems and the Explorer flags (shimapi155.c). */
static int rexh_filedlg(const char *fn)
{
    DWORD v = GetVersion();
    if (LOBYTE(LOWORD(v)) == 4 && (!(v & 0x80000000UL) || HIBYTE(LOWORD(v)) < 90))       /* NT 4.0, 95, 98: the structure of Windows 2000 (9x: its wide ones are REXUNI's) */
        return !rexl_ncmp(fn, "GetOpenFileNameA") || !rexl_ncmp(fn, "GetSaveFileNameA") || (!(v & 0x80000000UL) && (!rexl_ncmp(fn, "GetOpenFileNameW") || !rexl_ncmp(fn, "GetSaveFileNameW")));
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    return !rexl_ncmp(fn, "CommDlgExtendedError") || !rexl_ncmp(fn, "GetOpenFileNameW") || !rexl_ncmp(fn, "GetOpenFileNameA") || !rexl_ncmp(fn, "GetSaveFileNameW") || !rexl_ncmp(fn, "GetSaveFileNameA");
}
/* NT 3.x: dialog units of Windows 95, plain brushes on displays of few colours (shimapi158.c) */
static int rexh_dlglook(const char *fn)
{
    DWORD v = GetVersion();
    if (v & 0x80000000UL) return !rexl_ncmp(fn, "SetWindowPos");                 /* 9x: the width of ReactOS's toolbars only */
    if (LOBYTE(LOWORD(v)) >= 5) return 0;
    if (LOBYTE(LOWORD(v)) == 4) return !rexl_ncmp(fn, "CreateSolidBrush") || !rexl_ncmp(fn, "SetWindowPos");      /* NT 4.0: the colours and that */
    return !rexl_ncmp(fn, "MapDialogRect") || !rexl_ncmp(fn, "CreateSolidBrush") || !rexl_ncmp(fn, "SetWindowPos") || !rexl_ncmp(fn, "DeferWindowPos");
}
/* SHLWAPI's IsOS on systems without a SHLWAPI of their own: REXSHIM's, which knows (shimapi14.c) */
static int rexh_isos(const char *dll, const char *fn)
{
    DWORD v = GetVersion();
#ifndef _WIN64
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 5) return (!rexl_ncmp(fn, "#437") || !rexl_ncmp(fn, "IsOS")) && !rexl_strnicmp(dll, "shlwapi", 7);      /* "a 64-bit Windows?" (rexh_wow) */
#endif
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) >= 5) return 0;
    return (!rexl_ncmp(fn, "#437") || !rexl_ncmp(fn, "IsOS") || !rexl_ncmp(fn, "SHAutoComplete") /* without BROWSEUI: shimapi79.c */) && !rexl_strnicmp(dll, "shlwapi", 7);
}
static int rexh_lacks(const char *dll, const char *fn, void *ctx)
{
    HMODULE m;
    (void)ctx;
    if (fn[0] != '#') { int s = rexh_sock11(dll, fn); if (s >= 0) return s; }
    if (fn[0] != '#' && rexfix(fn)) return 1;            /* rexfix.h: has it, but answers otherwise */
    if (fn[0] != '#' && rexh_dnd(fn)) return 1;
    if (fn[0] != '#' && rexh_wsprintf(fn)) return 1;
    if (fn[0] != '#' && rexh_ctltext(fn)) return 1;
    if (fn[0] != '#' && rexh_prop(fn)) return 1;
    if (fn[0] != '#' && (rexh_clipbox(fn) || rexh_pipes(fn))) return 1;
    if (fn[0] != '#' && rexh_asuser(fn)) return 1;
    if (fn[0] != '#' && rexh_svc(fn)) return 1;
    if (fn[0] != '#' && rexh_objns(fn)) return 1;
    if (fn[0] != '#' && rexh_rect(fn)) return 1;
    if (fn[0] != '#' && rexh_dlglook(fn)) return 1;
    if (fn[0] != '#' && rexh_lfn(fn)) return 1;
    if (fn[0] != '#' && rexh_path31(fn)) return 1;
    if (fn[0] != '#' && rexh_mci(fn)) return 1;
    if (rexh_defsub(dll, fn) || rexh_isos(dll, fn)) return 1;
    if (fn[0] != '#' && rexh_menu(fn)) return 1;
    if (fn[0] != '#' && rexh_filedlg(fn)) return 1;
    if (fn[0] != '#' && rexh_nt3_misfit(fn)) return 1;
    if (fn[0] != '#' && rexh_metrics(fn)) return 1;
    if (fn[0] != '#' && rexh_dibsync(fn)) return 1;
    if (fn[0] != '#' && rexh_dibhdr(fn)) return 1;
    if (fn[0] != '#' && rexh_deep(fn)) return 1;
    if (fn[0] != '#' && rexh_front(fn)) return 1;
    if (fn[0] != '#' && rexh_afd(fn)) return 1;
    if (fn[0] != '#' && rexh_glyphs(fn)) return 1;
    if (fn[0] != '#' && rexh_text(fn)) return 1;
    if (fn[0] != '#' && rexh_fback(fn)) return 1;
    if (fn[0] != '#' && rexh_fontsub(fn)) return 1;
    if (fn[0] != '#' && rexh_env(fn)) return 1;
    if (fn[0] != '#' && rexh_map(fn)) return 1;
    if (fn[0] != '#' && rexh_regcon(fn)) return 1;
    if (fn[0] != '#' && rexh_spi(fn)) return 1;
    if (fn[0] != '#' && rexh_res(fn)) return 1;
    if (fn[0] != '#' && rexh_devpath(fn)) return 1;
    if (fn[0] != '#' && rexh_dispdc(fn)) return 1;
    if (fn[0] != '#' && rexh_sysbrush(fn)) return 1;
    if (fn[0] != '#' && rexh_9x_ports(fn)) return 1;
    if (fn[0] != '#' && rexh_sysinfo(fn)) return 1;
    if (fn[0] != '#' && rexh_storage(fn)) return 1;
    if (fn[0] != '#' && rexh_nls(fn)) return 1;
    if (fn[0] != '#' && rexh_ini(fn)) return 1;
    if (fn[0] != '#' && rexh_cmp(fn)) return 1;
    if (rexh_str(fn)) return 1;
    if (rexh_regset(fn)) return 1;
    if (rexh_joy(fn)) return 1;
    if (fn[0] != '#' && rexh_ilk(fn)) return 1;
    if (fn[0] != '#' && rexh_dlgnav(fn)) return 1;
    if (fn[0] != '#' && rexh_pic(fn)) return 1;
    if (fn[0] != '#' && rexh_wndproc(fn)) return 1;
    if (fn[0] != '#' && rexh_stock(fn)) return 1;
    if (fn[0] != '#' && rexh_verq(fn)) return 1;
    if (fn[0] != '#' && rexh_utf8(fn)) return 1;
    if (fn[0] != '#' && rexh_lcid(fn)) return 1;
    if (fn[0] != '#' && rexh_img(fn)) return 1;
    if (fn[0] != '#' && rexh_net(fn)) return 1;
    if (fn[0] != '#' && (rexh_signed(fn) || rexh_netgrp(fn))) return 1;
    if (fn[0] != '#' && (rexfix_devlists(fn) || rexfix_oldcrypt(fn))) return 1;
    if (fn[0] != '#' && rexh_9x_drives(fn)) return 1;      /* shimapi247.c, shimapi213.c, shimapi26.c */
    if (fn[0] != '#' && rexh_token(fn)) return 1;
    if (fn[0] != '#' && rexh_priv(fn)) return 1;
    if (fn[0] != '#' && rexh_wow(fn)) return 1;
    if (fn[0] != '#' && ctx != REXH_BULK && rexh_jobs(fn)) return 1;
    if (fn[0] != '#' && ctx != REXH_BULK && rexh_pipe9x(fn)) return 1;
    if (fn[0] != '#' && ctx != REXH_BULK && rexh_pid9x(fn)) return 1;
    if (fn[0] != '#' && ctx != REXH_BULK && rexh_tok9x(fn)) return 1;
    if (fn[0] != '#' && ctx != REXH_BULK && rexh_cs9x(fn)) return 1;
    if (fn[0] != '#' && ctx != REXH_BULK && rexh_heap9x(fn)) return 1;
    if (fn[0] != '#' && ctx != REXH_BULK && rexh_sysil(fn)) return 1;
    /* an API set the host lacks: the functions of the DLL behind it */
    { const char *h = rex_set_host(dll); if (h && !GetModuleHandleA(dll)) dll = h; }
    m = GetModuleHandleA(dll);
    if (!m) m = rexh_probe_load(dll, 0);
    if (!m) return 1;
    if (fn[0] == '#') {                    /* an import by ordinal (rexpe) */
        unsigned o = 0; const char *p = fn + 1;
        while (*p >= '0' && *p <= '9') o = o * 10 + (unsigned)(*p++ - '0');
        if (rexh_shell_ns_ord(dll, o, m)) return 1;
        if (rexl_own_subclass(dll, o)) return 1;
        { int i; for (i = 0; i < (int)(sizeof g_ordmap / sizeof g_ordmap[0]); i++) if (g_ordmap[i].ord == o && rexl_ord_dll(dll, g_ordmap[i].dll) && rexl_ord_other(m, o, g_ordmap[i].name)) return 1; }
        return GetProcAddress(m, (LPCSTR)(ULONG_PTR)o) == NULL;
    }
    {
        FARPROC p = GetProcAddress(m, fn);
        if (p && ctx != REXH_BULK && rexh_9x_stub(fn, p)) return 1;
        if (p && ctx != REXH_BULK && rexl_stub35(fn, (const void *)p)) return 1;       /* there in name only (rexlegacy.h) */
        return p == NULL;
    }
}

static int rexh_has_dll(const char *dll)
{
    HMODULE m = GetModuleHandleA(dll);
    if (m) return 1;
    m = rexh_probe_load(dll, 1);           /* the system's own DLL only */
    if (m) { FreeLibrary(m); return 1; }
    return 0;
}

/* the host's own version is the highest image subsystem version it loads */
static void rexh_subsys_max(int *major, int *minor)
{
    DWORD v = GetVersion();
    *major = (int)LOBYTE(LOWORD(v));
    *minor = (int)HIBYTE(LOWORD(v));
    if (*major == 3 && *minor < 10) *minor = 10;   /* NT 3.1 reports 3.10 */
}

/* Has this system common controls of its own, so that programs of today have
 * RetroExtender's beside them - because the system's are too old, or because
 * the program asks for version 6?  Both register the same window classes.
 * Every system before Windows XP that has a COMCTL32.DLL: on NT 3.51 with
 * version 5.81 in it (it comes with other products) IDLE's Save dialog got the
 * system's list, which showed none of RetroExtender's pictures. */
static int rexh_cc_split(void)
{
    static int on = -1; DWORD v = GetVersion();
    if (on < 0) on = ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5 || (LOBYTE(LOWORD(v)) == 5 && !HIBYTE(LOWORD(v)))) && rexh_has_dll("COMCTL32.DLL");
    return on;
}
#endif /* REXHOST_H */
