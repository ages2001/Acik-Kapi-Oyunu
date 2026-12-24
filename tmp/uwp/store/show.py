import json,sys
for f in sys.argv[1:]:
    w=json.load(open(f))
    for p in w.get('Products',[]):
        lp=p['LocalizedProperties'][0]
        print('==',p['ProductId'],lp['ProductTitle'],lp['PublisherName'],p['LastModifiedDate'],p['Properties'].get('PackageFamilyName'))
        seen=set()
        for s in p['DisplaySkuAvailabilities']:
            sk=s['Sku']
            print(' SKU',sk['SkuId'],[ (a['Actions'],[c['Platforms'] for c in [a['Conditions']['ClientConditions']] if 1 and 'Platforms' in c] ) for a in s['Availabilities']][:1])
            for k in sk['Properties'].get('Packages') or []:
                key=k['PackageFullName']
                if key in seen: continue
                seen.add(key)
                v=lambda n:'.'.join(str((int(n)>>x)&0xffff) for x in (48,32,16,0))
                print('  ',k['PackageFullName'],k.get('Architectures'),k['PackageFormat'],k['MaxDownloadSizeInBytes'],[(d['PlatformName'],v(d['MinVersion'])) for d in k['PlatformDependencies']],[(d['PackageIdentity'],v(d['MinVersion'])) for d in k.get('FrameworkDependencies') or []],'caps',k.get('Capabilities'),'hw',k.get('HardwareDependencies'),k.get('HardwareRequirements'),'key',k.get('KeyId'))
