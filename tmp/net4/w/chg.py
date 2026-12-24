import re,datetime
f='/home/claude/wt/integ/CHANGELOG.md'; s=open(f,newline='').read(); nl='\r\n' if '\r\n' in s else '\n'
A,F=[],[]
for w in ('me','os','games','apps','uwp'):
    cur=A if w=='uwp' else F
    for l in open('/home/claude/out/%s/CHANGELOG.part'%w,encoding='utf-8').read().splitlines():
        if l.startswith('### Added'): cur=A; continue
        if l.startswith('### Fixed'): cur=F; continue
        if l.startswith('- '): cur.append(l.rstrip())
        elif l.strip() and cur: cur[-1]+=' '+l.strip()
import textwrap
def fmt(L): return nl.join(nl.join(textwrap.wrap(x,96,subsequent_indent='  ',break_long_words=False,break_on_hyphens=False)) for x in L)
i=s.index('## [1.0-prerelease1]'); a=s.index('### Added',i); a=s.index('\n',a)+1
b=s.index('### Fixed',i); b=s.index('\n',b)+1
s=s[:a]+nl+fmt(A)+nl+s[a:b]+nl+fmt(F)+nl+s[b:]
open(f,'w',newline='').write(s); print(len(A),len(F))
