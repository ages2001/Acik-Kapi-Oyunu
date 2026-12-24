#!/bin/bash
# sigchk.sh FILE.EXE : the Authenticode digest matches the file, and the signature was made with the key of the certificate shown (the old VeriSign roots are in no bundle any more)
f=$1; d=$(mktemp -d); osslsigncode verify "$f" 2>/dev/null | grep -E "^(Current|Calculated)|Text description|^\s+Subject: .*(Sun|Oracle|Azul|BellSoft|Mojang)" | sort -u
osslsigncode extract-signature -pem -in "$f" -out $d/s.pem >/dev/null 2>&1; openssl pkcs7 -in $d/s.pem -print_certs -out $d/c.pem 2>/dev/null
# the chain inside the file, each certificate by its issuer
python3 -I - $d/c.pem <<'P'
import re,sys,subprocess
t=open(sys.argv[1]).read(); C=re.findall(r'-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----',t,re.S)
for i,c in enumerate(C): open(sys.argv[1]+'.%d'%i,'w').write(c+'\n')
def g(i,w): return subprocess.run(['openssl','x509','-in',sys.argv[1]+'.%d'%i,'-noout','-'+w],capture_output=True,text=True).stdout.split('=',1)[1].strip()
S=[g(i,'subject') for i in range(len(C))]; I=[g(i,'issuer') for i in range(len(C))]
for i in range(len(C)):
    if I[i] in S and I[i]!=S[i]:
        j=S.index(I[i]); r=subprocess.run(['openssl','verify','-partial_chain','-no_check_time','-trusted',sys.argv[1]+'.%d'%j,sys.argv[1]+'.%d'%i],capture_output=True,text=True); print('  ',S[i][:70],'<-',S[j][:60],':',(r.stdout+r.stderr).strip().split('\n')[-1][-60:])
P
openssl cms -verify -inform PEM -in $d/s.pem -noverify -out /dev/null 2>&1 | head -3; rm -rf $d
