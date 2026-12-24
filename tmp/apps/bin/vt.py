import sys,pyte
d=open(sys.argv[1],'rb').read().decode('utf-8','replace'); c,r=int(sys.argv[2]),int(sys.argv[3])
s=pyte.HistoryScreen(c,r,history=500,ratio=.5); st=pyte.Stream(s); cut=int(sys.argv[4]) if len(sys.argv)>4 else len(d); st.feed(d[:cut])
print('--- past'); [print('|'+''.join(l[x].data for x in range(c)).rstrip()) for l in s.history.top]
print('--- screen, cursor',s.cursor.x,s.cursor.y,'title',repr(s.title)); [print('|'+l.rstrip()) for l in s.display]
