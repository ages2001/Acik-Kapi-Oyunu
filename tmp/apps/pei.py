import pefile,sys,re
G={'e2011457-1546-43c5-a5fe-008deee3d3f0':'Vista','35138b9a-5d96-4fbd-8e2d-a2440225f93a':'7','4a2f28e3-53b9-4441-ba9c-d69d4a4a6e38':'8','1f676c76-80e1-4239-95bb-83d0f6d0da78':'8.1','8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a':'10'}
for f in sys.argv[1:]:
    p=pefile.PE(f,fast_load=True); o=p.OPTIONAL_HEADER
    p.parse_data_directories([2])
    man=[]
    def walk(d,l,path):
        for e in d.entries:
            q=path+[e.id if e.id is not None else str(e.name)]
            if hasattr(e,'directory'): walk(e.directory,l+1,q)
            else:
                if q[0]==24: man.append((q,p.get_data(e.data.struct.OffsetToData,e.data.struct.Size)))
    if hasattr(p,'DIRECTORY_ENTRY_RESOURCE'): walk(p.DIRECTORY_ENTRY_RESOURCE,0,[])
    print(f.split('/')[-1],'subsys %d.%d os %d.%d machine %x'%(o.MajorSubsystemVersion,o.MinorSubsystemVersion,o.MajorOperatingSystemVersion,o.MinorOperatingSystemVersion,p.FILE_HEADER.Machine),[s.Name.rstrip(b'\0').decode('latin1') for s in p.sections])
    for q,m in man:
        t=m.decode('utf-8','replace')
        ids=[G.get(x.lower(),x) for x in re.findall(r'supportedOS\s+Id\s*=\s*["\']\{([^}]+)\}',t)]
        print('   manifest',q,len(m),'supportedOS',ids, 'dpi' if 'dpiAware' in t else '', 'v6' if 'Common-Controls' in t else '', re.findall(r'level="(\w+)"',t))
