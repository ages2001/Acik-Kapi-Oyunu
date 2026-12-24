import re
def load(n):
    global s, f
    f = "/tmp/media/vf/b/" + n; s = open(f).read()
def save(): open(f, "w").write(s)
def sub(a, b, n=1):
    global s
    assert s.count(a) == n, (s.count(a), a[:140]); s = s.replace(a, b)
load("msvideo_main.c")
sub('#include "msvideo_private.h"\n', '#include "msvideo_private.h"\n#include "msvfw32_media.h"\n')
sub('''    info->fccType = type;
    info->fccHandler = handler;
    WARN("No driver found for codec %s.%s.\\n", debugstr_fourcc(type), debugstr_fourcc(handler));
''', '''    /* RetroExtender: the codecs in this DLL come after the ones that are installed */
    for (i = 0; (!type || !compare_fourcc(type, ICTYPE_VIDEO)) && rxv_codec(i, &ret_handler); ++i)
    {
        if (compare_fourcc(handler, ret_handler) && handler != count++) continue;
        info->fccType = ICTYPE_VIDEO;
        info->fccHandler = ret_handler;
        lstrcpyW(info->szDriver, L"msvfw32.dll");
        return TRUE;
    }

    info->fccType = type;
    info->fccHandler = handler;
    WARN("No driver found for codec %s.%s.\\n", debugstr_fourcc(type), debugstr_fourcc(handler));
''')
sub('''        hdrv = OpenDriver(codecname, drv32W, (LPARAM)&icopen);
        if (!hdrv)
            return 0;
''', '''        hdrv = OpenDriver(codecname, drv32W, (LPARAM)&icopen);
        if (!hdrv)
        {
            DWORD i, handler;
            DRIVERPROC proc;

            for (i = 0; !compare_fourcc(fccType, ICTYPE_VIDEO) && (proc = rxv_codec(i, &handler)); ++i)
            {
                if (!compare_fourcc(fccHandler, handler))
                    return ICOpenFunction(fccType, fccHandler, wMode, proc);
            }
            return 0;
        }
''')
# RegEnumValueA's break left the key open; a found driver too
sub('''            TRACE("Returning codec %s, driver %s.\\n", debugstr_a(name_buf), debugstr_a(buf));
            return TRUE;
''', '''            TRACE("Returning codec %s, driver %s.\\n", debugstr_a(name_buf), debugstr_a(buf));
            RegCloseKey(key);
            return TRUE;
''')
save()

load("drawdib.c")
sub('#include "vfw.h"\n', '#include "vfw.h"\n#include "msvfw32_media.h"\n')
sub('''    HDC                 hMemDC;		/* DC for buffering */
    HBITMAP             hOldDib;	/* Original Dib */
    HBITMAP             hDib;		/* DibSection */
''', '')
sub('''    /*if (whdd->lpvbits)
      free(whdd->lpvbuf);*/

    if (whdd->hMemDC) 
    {
        SelectObject(whdd->hMemDC, whdd->hOldDib);
        DeleteDC(whdd->hMemDC);
        whdd->hMemDC = 0;
    }

    if (whdd->hDib) DeleteObject(whdd->hDib);
    whdd->hDib = 0;

''', '')
sub('''    whdd->lpvbits = NULL;

    return ret;
}
''', '''    free(whdd->lpvbits);
    whdd->lpvbits = NULL;

    return ret;
}
''')
sub('''        whdd->hic = ICOpen(ICTYPE_VIDEO, lpbi->biCompression, ICMODE_DECOMPRESS);
''', '''        whdd->hic = ICLocate(ICTYPE_VIDEO, lpbi->biCompression, lpbi, NULL, ICMODE_DECOMPRESS);
''')
i = s.index("    if (ret) \n    {\n        /*whdd->lpvbuf = malloc(whdd->lpbiOut->biSizeImage);*/"); j = s.index("    if (ret) \n    {\n        whdd->hdc = hdc;", i)
s = s[:i] + '''    /* RetroExtender: plain memory (a DIB section, and a copy through a memory DC, in Wine 11.0) */
    if (ret)
    {
        const BITMAPINFOHEADER *out = whdd->lpbiOut;

        if (!(whdd->lpvbits = calloc(1, max(((out->biWidth * out->biBitCount + 31) / 32) * 4 * abs(out->biHeight), out->biSizeImage) + 16)))
            ret = FALSE;
    }

''' + s[j:]
sub('''        if (whdd->hic)
            ICClose(whdd->hic);
        free(whdd->lpbiOut);
        whdd->lpbiOut = NULL;
''', '''        if (whdd->hic)
            ICClose(whdd->hic);
        whdd->hic = 0;
        free(whdd->lpbiOut);
        whdd->lpbiOut = NULL;
''')
sub('''            DWORD biSizeImage = ((lpbi->biWidth * lpbi->biBitCount + 31) / 32) * 4 * lpbi->biHeight;
            memcpy(whdd->lpvbits, lpBits, biSizeImage);
''', '''            DWORD biSizeImage = ((lpbi->biWidth * lpbi->biBitCount + 31) / 32) * 4 * lpbi->biHeight;
            memcpy(whdd->lpvbits, lpBits, biSizeImage);
            /* (its colours may be others than last time) */
            memcpy((BYTE *)whdd->lpbiOut + whdd->lpbiOut->biSize, (BYTE *)lpbi + lpbi->biSize, num_colours(lpbi) * sizeof(RGBQUAD));
''')
sub('''    ret = StretchBlt(whdd->hdc, xDst, yDst, dxDst, dyDst, whdd->hMemDC, xSrc, ySrc, dxSrc, dySrc, SRCCOPY);
''', '''    if (wFlags & DDF_DONTDRAW)
        return TRUE;
    ret = rxv_draw(whdd->hdc ? whdd->hdc : hdc, xDst, yDst, dxDst, dyDst, (BITMAPINFO *)whdd->lpbiOut, whdd->lpvbits, xSrc, ySrc, dxSrc, dySrc);
''')
sub('''    FIXME("(%p, 0x%08x, 0x%08x, %p), stub\\n", hdd, iStart, iLen, lppe);
    return TRUE;
''', '''    WINE_HDD *whdd = MSVIDEO_GetHddPtr(hdd);
    RGBQUAD *colours;
    int i;

    TRACE("(%p, %d, %d, %p)\\n", hdd, iStart, iLen, lppe);

    if (!whdd || !whdd->begun || !lppe || iStart < 0 || whdd->lpbiOut->biBitCount > 8)
        return FALSE;

    colours = (RGBQUAD *)((BYTE *)whdd->lpbiOut + whdd->lpbiOut->biSize);
    for (i = 0; i < iLen && iStart + i < num_colours(whdd->lpbiOut); ++i)
    {
        colours[iStart + i].rgbRed = lppe[i].peRed;
        colours[iStart + i].rgbGreen = lppe[i].peGreen;
        colours[iStart + i].rgbBlue = lppe[i].peBlue;
    }
    return TRUE;
''')
save()
