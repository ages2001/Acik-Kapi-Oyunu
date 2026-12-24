import subprocess,re,sys
for n in sys.argv[1:]:
    r=subprocess.run(['curl','-sS','--max-time','60','-G','https://community.chocolatey.org/api/v2/FindPackagesById()','--data-urlencode',"id='%s'"%n],capture_output=True,text=True).stdout
    v=re.findall(r'<d:Version>([^<]+)</d:Version>',r); s=re.findall(r'<d:PackageSize[^>]*>(\d+)<',r)
    print(n,[(a,int(b)>>10) for a,b in zip(v,s)][-8:],flush=True)
