#!/usr/bin/env python3
"""dxspy.py - names for the call log of REXDX.DLL (REX_TRACE + REX_DXAPI)
by the Retro Driver Consortium (initial development: ages2001)

usage: python3 -I tools/dxspy.py TRACE.TXT [HEADER-DIR]

A line "IDirectDraw7.6(...)" becomes "IDirectDraw7::CreateSurface(...)", with
as many arguments as the method has and the error codes of DirectX by name.
The names are read from MinGW-w64's DirectX headers.
"""
import re, sys, os

def tables(inc):
    t = {}
    for h in ("ddraw.h", "d3d.h", "d3d8.h", "d3d9.h", "dsound.h", "dinput.h", "unknwn.h", "dplay.h", "dplobby.h", "dmusicc.h"):
        p = os.path.join(inc, h)
        if not os.path.exists(p): continue
        s = open(p, errors="replace").read()
        for m in re.finditer(r"DECLARE_INTERFACE_\w*\(\s*(\w+)\s*(?:,\s*\w+)?\s*\)\s*\{(.*?)\n\};", s, re.S):
            names = []
            for q in re.finditer(r"STDMETHOD(?:_\(\s*[\w *]+,\s*(\w+)\s*\)|\(\s*(\w+)\s*\))\s*\((.*?)\)\s*PURE", m.group(2), re.S):
                a = q.group(3); names.append((q.group(1) or q.group(2), 1 + (0 if a.strip() in ("THIS", "") else a.count(",") + 1)))
            if names: t[m.group(1)] = names
    return t

ERR = {0x80070057: "INVALIDPARAMS", 0x80004001: "UNSUPPORTED", 0x80004002: "NOINTERFACE", 0x80004005: "FAIL", 0x8007000E: "OUTOFMEMORY"}
ERR.update({0x88760000 + k: v for k, v in {
    5: "ALREADYINITIALIZED", 10: "CANNOTATTACHSURFACE", 20: "CANNOTDETACHSURFACE", 40: "CURRENTLYNOTAVAIL", 55: "EXCEPTION", 90: "HEIGHTALIGN", 95: "INCOMPATIBLEPRIMARY", 100: "INVALIDCAPS", 110: "INVALIDCLIPLIST", 120: "INVALIDMODE", 130: "INVALIDOBJECT", 145: "INVALIDPIXELFORMAT",
    150: "INVALIDRECT", 160: "LOCKEDSURFACES", 170: "NO3D", 180: "NOALPHAHW", 205: "NOCLIPLIST", 210: "NOCOLORCONVHW", 212: "NOCOOPERATIVELEVELSET", 215: "NOCOLORKEY", 225: "NOEXCLUSIVEMODE", 230: "NOFLIPHW", 255: "NOTFOUND", 260: "NOOVERLAYHW", 280: "NORASTEROPHW", 290: "NOROTATIONHW",
    310: "NOSTRETCHHW", 380: "OUTOFVIDEOMEMORY", 430: "SURFACEBUSY", 450: "SURFACELOST", 552: "NOPALETTEATTACHED", 566: "NOFOCUSWINDOW", 567: "NOHWND?", 570: "BLTFASTCANTCLIP", 578: "WRONGMODE", 580: "NOTFLIPPABLE", 582: "NOTLOCKED", 586: "CANTDUPLICATE", 588: "NOTLOCKED?", 600: "NOZBUFFERHW?",
    2154: "D3D NOTAVAILABLE", 2156: "D3D INVALIDCALL", 2158: "D3D NOTFOUND", 2152: "D3D DEVICELOST", 2153: "D3D DEVICENOTRESET"}.items()})

def main():
    t = tables(sys.argv[2] if len(sys.argv) > 2 else "/usr/share/mingw-w64/include")
    for l in open(sys.argv[1], errors="replace"):
        m = re.match(r"\[(\d+) pid \d+\] REXDX (\s*)(\w+)\.(\d+)\((.*?)\) = (\w+)", l)
        if not m: sys.stdout.write(l.rstrip() + "\n"); continue
        tm, ind, name, i, a, r = m.groups(); i = int(i); a = a.split(","); r = int(r, 16)
        n, c = t.get(name, [])[i] if i < len(t.get(name, [])) else ("%d" % i, 7)
        print("%s %s%s::%s(%s) = %s" % (tm, ind, name, n, ",".join(a[:c]), ERR.get(r, "%X" % r)))
main()
