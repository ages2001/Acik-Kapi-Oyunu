import re,html,sys
b=open(sys.argv[1],'rb').read(); s=b.decode('utf-16','replace') if b[:2] in(b'\xff\xfe',b'\xfe\xff') else b.decode('utf-8','replace')
s=re.sub(r'<script.*?</script>|<style.*?</style>','',s,flags=re.S); s=re.sub(r'<[^>]+>','\n',s); s=html.unescape(s); L=[x.strip() for x in s.split('\n') if x.strip() and not re.match(r'^\[\d+/\d+/\d+',x.strip())]
open(sys.argv[2],'w').write('\n'.join(L)); print(len(L))
