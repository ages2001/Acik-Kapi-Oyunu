#!/usr/bin/env python3
"""mkrexui.py - runtime/fonts/REXUI*.TTF: the stand-in for Segoe UI
by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/mkrexui.py FOLDER     (FOLDER: selawk*.ttf of Selawik 1.01,
        https://github.com/microsoft/Selawik/releases/download/1.01/Selawik_Release.zip)

Selawik is Microsoft's free font with the widths of Segoe UI (SIL Open Font
License 1.1).  It has no instructions, and without them the letters of 11 to
20 points of height are uneven on displays without smooth fonts (seen on
Windows NT 3.1).  ttfautohint adds them (pip install ttfautohint-py
fonttools).  "Selawik" is a reserved name, so what is made from it has
another one: RexUI.  Licence and origin: runtime/fonts/REXUI.TXT.
"""
import io, os, sys
from fontTools.ttLib import TTFont
from ttfautohint import ttfautohint

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'runtime', 'fonts')
FILES = {'selawk.ttf': 'REXUI.TTF', 'selawkb.ttf': 'REXUIB.TTF', 'selawkl.ttf': 'REXUIL.TTF', 'selawksb.ttf': 'REXUISB.TTF', 'selawksl.ttf': 'REXUISL.TTF'}

def main():
    if len(sys.argv) != 2: sys.exit(__doc__)
    for a, b in FILES.items():
        src = open(os.path.join(sys.argv[1], a), 'rb').read()
        t = TTFont(io.BytesIO(ttfautohint(in_buffer=src, hinting_range_min=8, hinting_range_max=50, hinting_limit=100, gray_stem_width_mode=1,
                                          gdi_cleartype_stem_width_mode=1, dw_cleartype_stem_width_mode=1, windows_compatibility=True, no_info=True)))
        for r in t['name'].names:
            s = r.toUnicode()
            if r.nameID in (1, 3, 4, 6, 16) and 'Selawik' in s: r.string = s.replace('Selawik', 'RexUI')
        t['gasp'].gaspRange = {0xFFFF: 3}                     # fitted to the grid and smooth at every size
        t.save(os.path.join(OUT, b)); print(b, os.path.getsize(os.path.join(OUT, b)))

if __name__ == '__main__': main()
