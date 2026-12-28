#!/usr/bin/env python3
"""mk64api.py - REX64: the lists of functions of the 64-bit system DLLs (src/rex64/api/*.lst)
by the Retro Driver Consortium (initial development: ages2001), GPL-2.0

    mk64api.py WINE-SOURCE/dlls DLL...     from the function lists (.spec) of Wine: names, ordinals, kinds of arguments only

A line is NAME ARGS or #ORDINAL NAME ARGS; one letter for each argument:
  l  number, handle or message parameter (32 bits; a pointer above 4 GB is translated)    p  pointer    z  size (more than 4 GB: fails)
  q  64-bit number    f  float    d  double    H  pointer to a pointer-sized result    - nothing;   >q >d >f behind it: such a result
A line that starts with = forwards to another DLL.  What is not right there is corrected in over.txt.
"""
import re, sys, os
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'rex64', 'api')
K = {'long': 'l', 'ptr': 'p', 'str': 'p', 'wstr': 'p', 'int64': 'q', 'double': 'd', 'float': 'f', 'int128': 'p', 'longlong': 'q'}
def main():
    src = sys.argv[1]
    for d in sys.argv[2:]:
        res = {}
        for l in open('%s/%s/%s.spec' % (src, d, d), encoding='latin1'):
            m = re.match(r'\s*(@|\d+)\s+(stdcall|cdecl|thiscall|varargs|stub|extern|fastcall|equate)\s+((?:-\S+\s+)*)([A-Za-z_][\w@$?]*)\s*(?:\(([^)]*)\))?\s*(\S+)?', l)
            if not m: continue
            o, kind, fl, name, args, tgt = m.groups()
            a = re.search(r'-arch=(\S+)', fl)
            if a and not a.group(1).startswith('!i386') and 'win64' not in a.group(1) and 'x86_64' not in a.group(1): continue
            if '-i386' in fl or kind in ('extern', 'equate') or name.startswith(('wine_', '__wine')): continue
            if name in res: continue
            sig = '?' if kind == 'stub' else ''.join(K[x] for x in (args or '').split()) or '-'
            if '-ret64' in fl: sig += '>q'
            if kind == 'varargs': sig += '~'
            res[name] = ('#%s ' % o if o != '@' else '') + name + ' ' + sig
        open(os.path.join(OUT, d.upper()[:8] + '.lst'), 'w').write('; %s.DLL: tools/mk64api.py from the list of Wine 11.0 (LGPL)\n' % d.upper() + '\n'.join(res[k] for k in sorted(res)) + '\n')
        print(d, len(res))
main()
