import json,sys,re
sys.argv=['x']; src=open('/home/claude/out/gta/chk.py').read().split("if __name__")[0]; c={}; exec(compile(src,'chk','exec'),c)
X=c['S']['xp']; O='/home/claude/out/gta/'
drm={'UTRegister','UTUnRegister','Netbios','WOWGetVDMPointer','DllCanUnloadNow','DllGetClassObject','DllRegisterServer','DllUnregisterServer'}   # (parts of the disc check, and names a DLL exports itself: not looked up in the system by the game)
order=['kernel32.dll','user32.dll','gdi32.dll','advapi32.dll','shell32.dll','shlwapi.dll','ole32.dll','oleaut32.dll','winmm.dll','version.dll','ddraw.dll','d3d8.dll','d3d9.dll','dinput8.dll','dsound.dll','setupapi.dll','ws2_32.dll','wsock32.dll','wtsapi32.dll','wmvcore.dll','ntdll.dll']
def rt(txt):
    r={}
    for f in txt.split():
        if f in drm: continue
        for d in order:
            if f in X.get(d,()): r.setdefault(d,[]).append(f); break
        else: print('?',f)
    return r
own={'eax.dll','vorbisfile.dll','vorbis.dll','ogg.dll','mss32.dll'}
def mk(n,imp,run):
    L={'imports':{d:f for d,f in imp.items() if d not in own},'runtime':rt(run)}; json.dump(L,open(O+n+'.lst.json','w'),indent=1); print(n,{d:len(f) for d,f in L['imports'].items()},{d:len(f) for d,f in L['runtime'].items()})
run={}; cur=None
for l in open(O+'dyn.txt'):
    m=re.match(r'== (\w+) ',l)
    if m: cur=m[1]; continue
    if cur and not l.startswith('DLL names'): run[cur]=l.strip()
sa=json.load(open(O+'sa.json')); vc=json.load(open(O+'vc.json')); xx=json.load(open(O+'xxlg.json'))
mk('SA',sa['GTA-SA-EK/gta_sa.exe']['imports'],run['sa']); mk('VC',vc['GTA Vice City/gta-vc.exe']['imports'],run['vc']); mk('XXL',xx['GameModule.elb']['imports'],'Direct3DShaderValidatorCreate9 GetActiveWindow GetLastActivePopup')
