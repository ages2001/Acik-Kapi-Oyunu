import sys,json,subprocess
for i in sys.argv[1:]:
    r=subprocess.run(['curl','-sS','-m','60','https://displaycatalog.mp.microsoft.com/v7.0/products/%s?market=US&languages=en-US'%i],capture_output=True,text=True)
    try: j=json.loads(r.stdout)
    except Exception: print(i,'?',r.stdout[:200],r.stderr[:200]); continue
    p=j.get('Product')
    if not p: print(i,j); continue
    print(i,p['LocalizedProperties'][0]['ProductTitle'],'|',p['LocalizedProperties'][0].get('PublisherName'))
    seen=set()
    for s in p['DisplaySkuAvailabilities']:
        for k in s['Sku']['Properties'].get('Packages') or []:
            t=(k.get('PackageFullName'),tuple(k.get('Architectures') or []),k.get('PackageFormat'),k.get('MaxDownloadSizeInBytes'),tuple((d.get('PlatformName'),'.'.join(str((d.get('MinVersion')>>x)&65535) for x in (48,32,16,0))) for d in k.get('PlatformDependencies') or []),tuple(f.get('PackageIdentity') for f in k.get('FrameworkDependencies') or []))
            if t not in seen: seen.add(t); print('   ',t)
