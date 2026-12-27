#!/usr/bin/env python3
"""mkmarlett.py - the Marlett font for the font pack (runtime/fonts/MARLETT.TTF)

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/mkmarlett.py Marlett.ttf runtime/fonts/MARLETT.TTF

Programs write the arrows, check marks and window buttons of their own
controls with Windows' Marlett font (Office 2007's setup: the arrow of its
feature list is the character "6").  Windows NT 3.1 and 3.5 have no such
font and show the letter.  ReactOS's font (media/fonts/marlett.ttf, free to
use and change, see runtime/fonts/MARLETT.TXT) has a Unicode character map;
Windows' own is a symbol font (map 3.0, characters F020h - F0FFh), and
programs ask for it with SYMBOL_CHARSET - with the Unicode map the font
mapper of these systems would take another symbol font.  This script gives
it the symbol map.
"""
import sys
from fontTools.ttLib import TTFont
from fontTools.ttLib.tables._c_m_a_p import cmap_format_4


def main(src, dst):
    f = TTFont(src)
    m = f.getBestCmap()
    t = cmap_format_4(4)
    t.platformID, t.platEncID, t.language = 3, 0, 0
    t.cmap = {0xF000 + c: g for c, g in m.items() if 0x20 <= c < 0x100}
    f["cmap"].tables = [x for x in f["cmap"].tables if x.platformID == 1] + [t]
    o = f["OS/2"]
    o.usFirstCharIndex, o.usLastCharIndex = min(t.cmap), max(t.cmap)
    if hasattr(o, "ulCodePageRange1"):
        o.ulCodePageRange1, o.ulCodePageRange2 = 0x80000000, 0
    o.panose.bFamilyType = 5                       # Latin Symbol
    # a symbol font has its names under the symbol encoding too: NT 3.1 looks
    # for them there and refuses the font otherwise (AddFontResource 0, error 31)
    for r in f["name"].names:
        if r.platformID == 3:
            r.platEncID = 0
    f.save(dst)
    print(dst, len(t.cmap), "characters")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
