#!/usr/bin/env python3
"""storeget.py PRODUCTID [ls|get DIR] [ARCH] [PART OF THE NAME] - the packages of a free Microsoft Store program, asked for as winget (MIT) does:
   displaycatalog.mp.microsoft.com -> WuCategoryId -> api.cdp.microsoft.com (contents of "storeapps"), no account, no licence.
   TLS is checked with Microsoft's own roots (ms-ca.pem), the files with the SHA-256 the service names."""
import sys,json,subprocess,os,base64,hashlib
CA='/home/claude/sr/tools/store/ms-ca.pem'
def http(u,body=None):
    a=['curl','-sS','-m','120','--cacert',CA,'-w','\n%{http_code}',u]
    if body is not None: a+=['-X','POST','-H','Content-Type: application/json','--data-binary',body]
    r=subprocess.run(a,capture_output=True,text=True); t,_,c=r.stdout.rpartition('\n')
    return c,t,r.stderr
pid=sys.argv[1]; mode=sys.argv[2] if len(sys.argv)>2 else 'ls'
c,t,e=http('https://displaycatalog.mp.microsoft.com/v7.0/products/%s?market=US&languages=en-US'%pid); p=json.loads(t)['Product']
print(p['LocalizedProperties'][0]['ProductTitle'])
cats={}
for s in p['DisplaySkuAvailabilities']:
    f=s['Sku']['Properties'].get('FulfillmentData') or {}
    for k in s['Sku']['Properties'].get('Packages') or []:
        w=(k.get('FulfillmentData') or f or {}).get('WuCategoryId')
        if w: cats.setdefault(w,[]).append((k.get('PackageFullName'),k.get('Architectures')))
B='https://api.cdp.microsoft.com/api/v2/contents/storeapps/namespaces/default/names/'
for w in cats:
    c,t,e=http(B+w+'/versions/latest?action=select',json.dumps({'TargetingAttributes':{}}))
    print(w,c,e[:200]); 
    if c!='200': print(t[:300]); continue
    j=json.loads(t); jobs=[(j['ContentId']['Name'],j['ContentId']['Version'])]+[(q['Name'],q['Version']) for q in j.get('Prerequisites') or []]
    for n,v in jobs:
        c,t,e=http(B+n+'/versions/'+v+'/files?action=GenerateDownloadInfo','')
        if c!='200': print(n,v,c,t[:200]); continue
        for f in json.loads(t):
            d=f.get('ApplicabilityDetails') or {}; print('  ',f.get('SizeInBytes'),f.get('FileMoniker'),d.get('Architectures'),d.get('PlatformApplicabilityForPackage'))
            if mode=='get':
                arch=sys.argv[4] if len(sys.argv)>4 else 'x86'
                if len(sys.argv)>5 and sys.argv[5] not in f.get('FileMoniker','') and n==j['ContentId']['Name']: continue
                if f['FileId'].lower().endswith(('.eappxbundle','.eappx','.emsixbundle','.emsix')): continue        # encrypted: not ours to open
                if arch.lower() not in [x.lower() for x in d.get('Architectures') or []] and 'None' not in (d.get('Architectures') or []): continue
                o=os.path.join(sys.argv[3],(f.get('FileMoniker') or f['FileId'])+os.path.splitext(f['FileId'])[1]); os.makedirs(sys.argv[3],exist_ok=True)
                r=subprocess.run(['curl','-sS','-f','-L','-m','1500','--cacert',CA,'-o',o,f['Url']],capture_output=True,text=True)
                if r.returncode: print('     ',f['Url'][:120],r.stderr[:200]); continue
                h=base64.b64encode(hashlib.sha256(open(o,'rb').read()).digest()).decode(); print('     ',o,'SHA-256','right' if h==f['Hashes'].get('Sha256') else 'WRONG')
