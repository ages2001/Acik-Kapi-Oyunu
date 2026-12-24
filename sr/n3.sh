#!/bin/bash
# n3.sh : the last lines of the .NET 3.0 / 3.5 MSI logs on VM N
source /home/claude/out/me/env.sh; cd $VM
$V get "D:/TMP/${1:-DD_NET~1.TXT}" > net3.txt 2>/dev/null
python3 - <<'P'
import re
b=open('/home/claude/vm/N/net3.txt','rb').read(); s=b.replace(b'\0',b'').decode('latin-1')
L=[l for l in s.splitlines() if l.strip()]
print(len(L)); 
for x in L[-3:]: print('  ',x[:190])
for i,l in enumerate(L):
    if re.search(r'Return value 3|INSTALL\. Return|Error \d{4}|: error |Product:|Windows Installer installed',l,re.I): print(i,l[:220])
P
