import re
p='/home/claude/wt/office/include/rexordmap.h'; s=open(p,encoding='latin1').read()
spec=open('/tmp/office/spec/dlls/wldap32/wldap32.spec').read()
num={m[1]:int(m[0]) for m in re.findall(r'^\s*(\d+) cdecl (\w+)\(',spec,re.M)}
want='ldap_get_values ldap_count_values ldap_value_free ldap_count_valuesW ldap_search_ext ldap_connect ldap_result2error'.split()
add=''
for w in want:
    if w in num and ('"wldap32.dll", %d,'%num[w]) not in s: add+='    { "wldap32.dll", %d, "%s" },\n'%(num[w],w)
if '"winspool.drv", 201,' not in s: s=s.replace('    { "winspool.drv", 202, "SetDefaultPrinterA" },\n','    { "winspool.drv", 201, "GetDefaultPrinterA" },\n    { "winspool.drv", 202, "SetDefaultPrinterA" },\n')
i=s.index('    { "wldap32.dll", 13, "ldap_unbind" },'); s=s[:i]+add+s[i:]
open(p,'w',encoding='latin1').write(s); print(add)
