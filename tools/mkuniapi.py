#!/usr/bin/env python3
"""mkuniapi.py - include/rexuniapis.h from src/uni/exports.txt
by the Retro Driver Consortium (initial development: ages2001)

    tools/mkuniapi.py          (build.sh calls it; the header is only written when it changes)

REXLDR, REXSETUP and the checks redirect exactly the names REXUNI.DLL exports.
"""
import os
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
n = [l.split()[0] for l in open(R + '/src/uni/exports.txt') if l.strip() and not l.startswith('#')]
n = [x for x in n if x != 'RexUniVersion']
if len(set(n)) != len(n): raise SystemExit('mkuniapi: a name twice in src/uni/exports.txt: %s' % sorted(x for x in set(n) if n.count(x) > 1))
s = '''/*
 * rexuniapis.h - canonical list of *W APIs that REXUNI.DLL provides
 * by the Retro Driver Consortium (initial development: ages2001) - made by tools/mkuniapi.py from src/uni/exports.txt
 *
 * REXLDR/REXSETUP redirect these imported names to REXUNI.DLL on the Win9x
 * tier (where the host *W exports are non-functional stubs) when a profile
 * requests it (UniRedirect=1).
 */
#ifndef REXUNIAPIS_H
#define REXUNIAPIS_H

static const char *const REX_UNI_APIS[] = {
'''
line = '   '
for x in n:
    if len(line) + len(x) + 4 > 118: s += line + '\n'; line = '   '
    line += ' "%s",' % x
s += line + '''
    0
};
#define REX_UNI_API_COUNT (int)(sizeof(REX_UNI_APIS)/sizeof(REX_UNI_APIS[0]) - 1)

#endif /* REXUNIAPIS_H */
'''
o = R + '/include/rexuniapis.h'
if not os.path.exists(o) or open(o).read() != s: open(o, 'w').write(s); print('mkuniapi: %d functions of REXUNI' % len(n))
