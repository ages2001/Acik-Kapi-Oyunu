/*
 * msvfw32_mrle.c - Microsoft RLE inside MSVFW32.DLL (Wine's MSRLE32.DLL)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * On Windows this codec is a DLL of its own that the registry names, and a
 * system or program that has one uses that.  Here it is part of the DLL that
 * asks for it (msvfw32_media.c), and its name is in the code.
 */
#define NDEBUG
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>
#include <winnls.h>
#include <mmsystem.h>
#include <vfw.h>

static int own_name(UINT id, WCHAR *to, int n)          /* 100 the name, 101 what it is */
{
    lstrcpynW(to, id == 100 ? L"MS-RLE" : L"Microsoft RLE (RetroExtender)", n);
    return lstrlenW(to);
}
#define LoadStringW(module, id, to, n) own_name(id, to, n)
#define DllMain rxv_mrle_main
#include "msrle32/msrle32.c"
