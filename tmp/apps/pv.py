# pv.py FILE... : version resource, machine, needed Windows version and imported DLLs of PE files
import pefile,sys
for f in sys.argv[1:]:
    p=pefile.PE(f,fast_load=True); p.parse_data_directories([1,2,13]); d={}
    for l in getattr(p,'FileInfo',[]) or []:
        for i in l:
            for t in getattr(i,'StringTable',[]) or []:
                for k,v in t.entries.items(): d[k.decode('latin1')]=v.decode('utf-8','replace').strip()
    print(f.split('/')[-1],hex(p.FILE_HEADER.Machine),'subsystem %d.%d'%(p.OPTIONAL_HEADER.MajorSubsystemVersion,p.OPTIONAL_HEADER.MinorSubsystemVersion),'|',d.get('ProductName'),d.get('FileVersion'),d.get('ProductVersion'),'|',d.get('CompanyName'))
    print('   ',', '.join(e.dll.decode() for e in getattr(p,'DIRECTORY_ENTRY_IMPORT',[])),'| delayed:',', '.join(e.dll.decode() for e in getattr(p,'DIRECTORY_ENTRY_DELAY_IMPORT',[])))
    p.close()
