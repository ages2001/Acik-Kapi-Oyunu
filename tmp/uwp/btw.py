# btw.py A B: numbers of lines before (A) and after (B) the 4th last "add_LayoutUpdated" in the raw trace, without trees
import sys
L=[l.split(b']',1)[-1][8:] for l in open('/tmp/uwp/wpfx/drive_c/T/TR.TXT','rb').read().split(b'\n') if b'T|' not in l[:80]]
P=sys.argv[3].encode(); i=[k for k,l in enumerate(L) if P in l][-4]
for l in L[i-int(sys.argv[1]):i+int(sys.argv[2])]: print(l[:150].decode('latin-1'))
