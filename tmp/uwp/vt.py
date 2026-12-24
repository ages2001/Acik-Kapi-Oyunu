import re,sys
def vt(h,iface):
    s=open('/usr/i686-w64-mingw32/include/'+h).read()
    m=re.search(r'typedef struct %sVtbl \{(.*?)\} %sVtbl;'%(iface,iface),s,re.S)
    r=[]
    for x in re.finditer(r'(\w[\w ]*?)\s*\(STDMETHODCALLTYPE \*(\w+)\)\((.*?)\);',m.group(1),re.S):
        a=re.sub(r'\s+',' ',x.group(3)).strip(); r.append((x.group(1).strip(),x.group(2),a))
    return r
if __name__=='__main__':
    for x in vt(sys.argv[1],sys.argv[2]): print(x[0],x[1],'('+x[2].replace(sys.argv[2]+' *This','T')+')')
