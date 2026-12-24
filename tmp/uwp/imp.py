import sys,pefile
for f in sys.argv[1:]:
    p=pefile.PE(f,fast_load=True); p.parse_data_directories([0,1,13])
    print('==',f,hex(p.FILE_HEADER.TimeDateStamp),'dllch',hex(p.OPTIONAL_HEADER.DllCharacteristics),'sub',p.OPTIONAL_HEADER.MajorSubsystemVersion,p.OPTIONAL_HEADER.MinorSubsystemVersion)
    for d in list(getattr(p,'DIRECTORY_ENTRY_IMPORT',[]))+list(getattr(p,'DIRECTORY_ENTRY_DELAY_IMPORT',[])):
        print('  ',d.dll.decode(),' '.join((i.name.decode() if i.name else '#%d'%i.ordinal) for i in d.imports))
