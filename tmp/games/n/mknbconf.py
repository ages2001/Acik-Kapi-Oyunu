import re
s=open('/tmp/games/nbconf.orig').read()
s=re.sub(r'(?m)^#?netbeans_jdkhome=.*$','',s)+'\nnetbeans_jdkhome="D:\\J8"\n'
s=s.replace('-J-Xms32m','-J-Xms32m -J-Xmx256m')
open('/tmp/games/n/nb.conf','w',newline='').write(s.replace('\r\n','\n').replace('\n','\r\n'))
