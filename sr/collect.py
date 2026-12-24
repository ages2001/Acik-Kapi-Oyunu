#!/usr/bin/env python3
"""collect.py OUT - gathers the scripts, notes and pictures of the work into OUT (no binaries, no ROMs, no keys, nothing over 1 MB)   by ages2001"""
import os, re, shutil, sys
O = sys.argv[1]; EXT = {'.py','.sh','.bat','.c','.h','.patch','.md','.fs','.gdb','.txt','.part','.json','.lst','.cs','.java','.js','.reg','.ini','.diff','.html'}
KEY = re.compile(rb'[A-Z0-9]{5}(-[A-Z0-9]{5}){4}'); SEC = re.compile(rb'ghp_[A-Za-z0-9]{20}|github_pat_|sk-ant-|PRIVATE KEY|[A-Za-z0-9._-]+@(gmail|hotmail|outlook|ege|icloud|yahoo)\.')
SKIP = re.compile(r'/(node_modules|site-packages|winesrc|build|\.git|__pycache__|jdk|jre|jbr|Lib|include|mesa|wine-[0-9]|x|a)(/|$)|(bios|rom)s?/', re.I)
n = {}; left = []
def take(src, dst, depth, big):
    for r, d, f in os.walk(src):
        rel = os.path.relpath(r, src)
        if rel.count('/') >= depth or SKIP.search('/' + rel + '/'): d[:] = []; continue
        for x in f:
            p = os.path.join(r, x); e = os.path.splitext(x)[1].lower()
            if os.path.islink(p) or not (e in EXT or '.merged' in x or (big and e == '.png')): continue
            s = os.path.getsize(p)
            if s > (1 << 20 if big else 100 << 10) or s == 0: continue
            b = open(p, 'rb').read()
            if e != '.png' and (KEY.search(b) or SEC.search(b)): left.append(p); continue
            q = os.path.join(O, dst, rel, x); os.makedirs(os.path.dirname(q), exist_ok=True); shutil.copyfile(p, q); n[dst] = n.get(dst, 0) + 1
take('/home/claude/sr', 'sr', 4, True); take('/home/claude/out', 'out', 5, True)
for t in ('net4','apps','games','java','os','uwp','nt','office','media'): take('/tmp/' + t, 'tmp/' + t, 3, False)
take('/home/claude/work', 'work', 3, False); take('/home/claude/vm', 'vm', 2, False)
print(n); print('left out (looks like a key or an address):', *left, sep='\n  ')
