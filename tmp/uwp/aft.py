# aft.py PATTERN [MAX [SKIP]]: what happened after the last line with PATTERN, without the usual
import sys
L=[l.split(b']',1)[-1][8:].decode('latin-1').rstrip() for l in open('/tmp/uwp/wpfx/drive_c/T/TR.TXT','rb').read().split(b'\n') if b'T|' not in l[:90]]
i=[k for k,l in enumerate(L) if sys.argv[1] in l][-1]; m=int(sys.argv[2]) if len(sys.argv)>2 else 40; sk=int(sys.argv[3]) if len(sys.argv)>3 else 0
U=('get_Size','GetAt','GetValue','SetValue','Composition','CreateString','get_Value','get_Pointer','GetParent','Children','DesiredSize','CreateDouble','GoToState','new ','put_','ToolTip','Arrange','Measure','LayoutSlot','get_Content','DispatcherQueue','Factory','get_Foreground','T?','CreateBoolean','get_Property','NewValue','OldValue','get_IsEnabled')
c=0
for l in L[i:]:
    if '...' in l or any(x in l for x in U): continue
    c+=1
    if c<=sk: continue
    print(l[:150])
    if c>=sk+m: break
print('of',len(L)-i)
