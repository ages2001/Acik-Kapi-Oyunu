import re,sys
d=open('/tmp/uwp/mq.py').read().split("if __name__")[0]; exec(d)
src={}
import glob
code=''.join(open(f).read() for f in glob.glob('/home/claude/wt/uwp/src/winrt/*.c'))
full=re.sub(r'\b(WSS|WFC|WH|WHH|STO|OID|GI|UP|DT|CC|NOT|BKG|WX|XA\w*)\s+"','"',code)
names={nm(c[0]):c for c in C}
for f in sys.argv[1:]:
    b=open(f,'rb').read(); s=set(x.decode('utf-16le') for x in re.findall(rb'(?:W\0i\0n\0d\0o\0w\0s\0\.\0(?:[A-Za-z0-9.]\0)+)',b)); print('==',f)
    for n in sorted(s):
        if n in names:
            short=n.split('.')[-1]; print('  ','      ' if short in code or 'I'+short in code else 'OPEN  ',n)
        elif n.count('.')>1: print('   nocls ',n)
