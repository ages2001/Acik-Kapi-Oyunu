#!/usr/bin/env python3
"""mkovr.py - the list of REXSHIM's take-over questions
by the Retro Driver Consortium (initial development: ages2001)

    tools/mkovr.py OUT.h           (build.sh calls it; OUT.h is only written when it changes)

A batch of REXSHIM (src/shim/shimapi<N>.c) that must stand in for a function
the system does have says so in a function of its own:

    int rexsh_<what>_override(const char *name)     1: REXSHIM's version of `name` is to be used on this host

This finds all of them, so that a new batch needs no line in another file
(rex_RexWantsOverride in shimapi17.c asks rexsh_any_override()).
"""
import glob, os, re, sys
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rx = re.compile(r'^int[ \t]+(rexsh_\w+_override)[ \t]*\([ \t]*(?:const char[ \t]*\*|LPCSTR)[ \t]*\w*[ \t]*\)[ \t]*(;?)', re.M)
f = {}
for p in sorted(glob.glob(os.path.join(R, 'src/shim/*.c')), key=lambda x: (len(x), x)):
    for m in rx.finditer(open(p, encoding='latin-1').read()):
        if not m.group(2): f[m.group(1)] = os.path.basename(p)
s = '/* made by tools/mkovr.py */\n' + ''.join('int %s(const char *name);%s/* %s */\n' % (n, ' ' * max(1, 30 - len(n)), p) for n, p in f.items())
s += 'static int rexsh_any_override(const char *name)\n{\n' + ''.join('    if (%s(name)) return 1;\n' % n for n in f) + '    return 0;\n}\n'
o = sys.argv[1]
if not os.path.exists(o) or open(o).read() != s: open(o, 'w').write(s); print('mkovr: %d take-over questions' % len(f))
