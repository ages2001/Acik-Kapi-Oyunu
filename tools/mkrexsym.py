#!/usr/bin/env python3
# mkrexsym.py - REXSYM.TTF: signs under the numbers "Segoe Fluent Icons" and "Segoe MDL2 Assets" give them
# SPDX-License-Identifier: GPL-2.0
# by the Retro Driver Consortium (initial development: ages2001)
#
# The drawings are Microsoft's fluentui-system-icons (MIT licence, runtime/fonts/REXSYM.TXT); tools/rexsym.map says which one
# stands for which number.  Microsoft's fonts themselves belong to Windows and are neither used nor contained.
#
#   python3 -I tools/mkrexsym.py DIR runtime/fonts/REXSYM.TTF
# DIR: FluentSystemIcons-Regular.ttf, -Regular.json, -Filled.ttf and -Filled.json from the folder "fonts" of that repository.
import json, math, os, re, sys
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.recordingPen import DecomposingRecordingPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.pens.boundsPen import BoundsPen
from fontTools.ttLib import TTFont

UPM = 2048

def find(d, tail):
    for f in sorted(os.listdir(d)):
        if f.lower().endswith(tail.lower()): return os.path.join(d, f)
    sys.exit('no *%s in %s' % (tail, d))

def main():
    d, out = sys.argv[1:3]; here = os.path.dirname(os.path.abspath(__file__)); style = {}
    for s in ('Regular', 'Filled'):
        f = TTFont(find(d, s + '.ttf')); names = {}
        for k, v in json.load(open(find(d, s + '.json'))).items():
            m = re.match(r'ic_fluent_(.+)_(\d+)_%s$' % s.lower(), k)
            if m: names.setdefault(m.group(1), {})[int(m.group(2))] = v
        style[s] = (f, f.getGlyphSet(), f.getBestCmap(), names)
    glyphs = {'.notdef': TTGlyphPen(None).glyph()}; cmap = {}; missing = []; taken = 0
    for line in open(os.path.join(here, 'rexsym.map')):
        line = line.split('#')[0].strip()
        if not line: continue
        code, rest = line.split(None, 1); code = int(code, 16); done = False
        for one in rest.split(','):
            m = re.match(r'(\*?)([a-z0-9_]+)\s*(\^*)\s*(\|?)\s*(?:%(\d+))?$', one.strip())
            if not m: sys.exit('not understood: ' + line)
            f, gs, cm, names = style['Filled' if m.group(1) else 'Regular']; sizes = names.get(m.group(2))
            if not sizes: continue
            size = next((s for s in (20, 24, 16, 28, 32, 48, 12) if s in sizes), None)
            if size is None: continue
            g = gs[cm[sizes[size]]]; up = f['head'].unitsPerEm; asc = f['hhea'].ascent
            # the drawing's square is as wide as its letter; what is drawn begins at 2 of 20: in Microsoft's fonts it fills the square
            side = g.width or up; k = UPM / side * {20: 1.25, 24: 1.2, 16: 1.14, 28: 1.2, 32: 1.15, 48: 1.15, 12: 1.1}[size] * int(m.group(5) or 100) / 100
            b = BoundsPen(gs); g.draw(b)
            if not b.bounds: continue
            # the middle of the square: the letters stand on the line a fifth below the font's height
            base = (f['hhea'].ascent + f['hhea'].descent) / 2; a = -math.pi / 2 * len(m.group(3)); c, s = math.cos(a) * k, math.sin(a) * k; fx = -1 if m.group(4) else 1
            mx, my = side / 2, base
            t = (c * fx, s * fx, -s, c, UPM / 2 - (c * fx * mx - s * my), UPM / 2 - (s * fx * mx + c * my))
            rec = DecomposingRecordingPen(gs); g.draw(rec); p = TTGlyphPen(None); rec.replay(TransformPen(Cu2QuPen(p, 2.0, reverse_direction=False), t))
            n = 'u%04X' % code; glyphs[n] = p.glyph(); cmap[code] = n; done = True; taken += 1; break
        if not done: missing.append('%04X %s' % (code, rest))
    fb = FontBuilder(UPM, isTTF=True); order = list(glyphs); fb.setupGlyphOrder(order); fb.setupCharacterMap(cmap); fb.setupGlyf(glyphs)
    fb.setupHorizontalMetrics({n: (UPM, glyphs[n].xMin if hasattr(glyphs[n], 'xMin') else 0) for n in order}); fb.setupHorizontalHeader(ascent=UPM, descent=0)
    fb.setupNameTable({'familyName': 'RexSym', 'styleName': 'Regular', 'uniqueFontIdentifier': 'RexSym 1.0', 'fullName': 'RexSym', 'psName': 'RexSym', 'version': 'Version 1.0', 'copyright': 'Drawings: Copyright (c) 2020 Microsoft Corporation (fluentui-system-icons, MIT licence)'})
    fb.setupOS2(sTypoAscender=UPM, sTypoDescender=0, usWinAscent=UPM, usWinDescent=0, ulCodePageRange1=1); fb.setupPost()
    fb.font['gasp'] = g = __import__('fontTools.ttLib', fromlist=['newTable']).newTable('gasp'); g.version = 1; g.gaspRange = {0xFFFF: 3}
    fb.font['head'].created = fb.font['head'].modified = 3850000000; fb.font.recalcTimestamp = False; fb.save(out)
    print('%s: %d signs, %d bytes' % (out, taken, os.path.getsize(out)))
    if missing: print('no drawing for:', '; '.join(missing))

main()
