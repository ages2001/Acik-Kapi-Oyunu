import sys
p='/home/claude/out/games/STATUS.md'; t=open(p).read(); new=sys.stdin.read().rstrip('\n')+'\n\n'
i=t.index('## '); open(p,'w').write(t[:i]+new+t[i:])
