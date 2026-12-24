import re
R='/home/claude/wt/office/'
src=open(R+'src/shim/shimapi171.c').read()
names=re.findall(r'^REXAPI .*?\brex_(\w+)\s*\(',src,re.M)
have='SHGetFileInfoW ExtractIconExW SHCreateItemFromParsingName'.split()
N=[]
for n in names:
    if n in have or n in N or '##' in n: continue
    N.append(n)
for b in re.findall(r'^DS2_171\((\w+),',src,re.M): N+= [b+'W',b+'A']
N=[n for n in N if not n.endswith('##')]
# LDAP functions added to shimapi55.c
L='ldap_abandon ldap_count_entries ldap_result ldap_get_values ldap_get_valuesW ldap_value_free ldap_value_freeW ldap_search_ext ldap_search_extW ldap_count_values ldap_count_valuesW ldap_result2error ldap_connect'.split()
p=R+'src/shim/shimapi55.c'; s=open(p,encoding='latin1').read()
if 'ldap_abandon' not in s:
    i=s.index("REXAPI ULONG __cdecl rex_ldap_msgfree(void *m)")
    s=s[:i]+'''/* what Outlook's address book asks for as well (batch 171) */
NULL55(ldap_get_values, (void *ld, void *e, const char *a), (ld, e, a))
NULL55(ldap_get_valuesW, (void *ld, void *e, const WCHAR *a), (ld, e, a))
CALL55(ldap_abandon, (void *ld, ULONG id), (ld, id))
CALL55(ldap_connect, (void *ld, void *timeout), (ld, timeout))
CALL55(ldap_result2error, (void *ld, void *res, ULONG freeit), (ld, res, freeit))
CALL55(ldap_search_ext, (void *ld, const char *base, ULONG scope, const char *flt, char **attrs, ULONG only, void *sc, void *cc, ULONG tl, ULONG sl, ULONG *id), (ld, base, scope, flt, attrs, only, sc, cc, tl, sl, id))
CALL55(ldap_search_extW, (void *ld, const WCHAR *base, ULONG scope, const WCHAR *flt, WCHAR **attrs, ULONG only, void *sc, void *cc, ULONG tl, ULONG sl, ULONG *id), (ld, base, scope, flt, attrs, only, sc, cc, tl, sl, id))
REXAPI ULONG __cdecl rex_ldap_result(void *ld, ULONG id, ULONG all, void *timeout, void **res)
{ typedef ULONG (__cdecl *P)(void *, ULONG, ULONG, void *, void **); P h = (P)L55("ldap_result"); if (h) return h(ld, id, all, timeout, res); if (res) *res = NULL; last55 = LDAP_PARAM_ERROR55; return 0xFFFFFFFFUL; }
REXAPI ULONG __cdecl rex_ldap_count_entries(void *ld, void *res)
{ typedef ULONG (__cdecl *P)(void *, void *); P h = (P)L55("ldap_count_entries"); if (h) return h(ld, res); return 0; }
REXAPI ULONG __cdecl rex_ldap_count_values(char **v)
{ typedef ULONG (__cdecl *P)(char **); P h = (P)L55("ldap_count_values"); ULONG n = 0; if (h) return h(v); while (v && v[n]) n++; return n; }
REXAPI ULONG __cdecl rex_ldap_count_valuesW(WCHAR **v)
{ typedef ULONG (__cdecl *P)(WCHAR **); P h = (P)L55("ldap_count_valuesW"); ULONG n = 0; if (h) return h(v); while (v && v[n]) n++; return n; }
REXAPI ULONG __cdecl rex_ldap_value_free(char **v)
{ typedef ULONG (__cdecl *P)(char **); P h = (P)L55("ldap_value_free"); if (h) return h(v); return LDAP_SUCCESS55; }
REXAPI ULONG __cdecl rex_ldap_value_freeW(WCHAR **v)
{ typedef ULONG (__cdecl *P)(WCHAR **); P h = (P)L55("ldap_value_freeW"); if (h) return h(v); return LDAP_SUCCESS55; }

'''+s[i:]
    open(p,'w',encoding='latin1').write(s)
# exports.txt
p=R+'src/shim/exports.txt'; s=open(p,encoding='latin1').read()
blk='# shimapi171.c: what the programs of Office 2007 ask of DLLs the older systems lack\n'+''.join('%-40s rex_%s\n'%(n,n) for n in N)+'# shimapi55.c: the rest of LDAP Outlook asks for\n'+''.join('%-40s rex_%s\n'%(n,n) for n in L)
i=s.index('# shimapi188.c: window properties named by a global atom')
if 'shimapi171.c' not in s: s=s[:i]+blk+s[i:]
open(p,'w',encoding='latin1').write(s)
# rexapis.h
p=R+'include/rexapis.h'; s=open(p,encoding='latin1').read()
i=s.index('    /* batch 166: dates, times, locales')
if 'batch 171' not in s:
    out='    /* batch 171: what the programs of Office 2007 ask of DLLs the older systems lack */\n'; A=N+L
    for k in range(0,len(A),8): out+='    '+' '.join('"%s",'%x for x in A[k:k+8])+'\n'
    s=s[:i]+out+s[i:]
open(p,'w',encoding='latin1').write(s)
# rexdlls.h
p=R+'include/rexdlls.h'; s=open(p,encoding='latin1').read()
if 't2embed.dll' not in s:
    s=s.replace('''    { "winsta.dll",   "REXSHIM.DLL" }    /* Terminal Services: NT 4.0 TSE / 2000+ (shimapi78.c) */
''','''    { "winsta.dll",   "REXSHIM.DLL" },   /* Terminal Services: NT 4.0 TSE / 2000+ (shimapi78.c) */
    /* shimapi171.c: font embedding, directory services, dial-up networking, tracing, file protection */
    { "t2embed.dll",  "REXSHIM.DLL" }, { "ntdsapi.dll",  "REXSHIM.DLL" }, { "activeds.dll", "REXSHIM.DLL" },
    { "rasdlg.dll",   "REXSHIM.DLL" }, { "rasapi32.dll", "REXSHIM.DLL" }, { "mprapi.dll",   "REXSHIM.DLL" },
    { "rtutils.dll",  "REXSHIM.DLL" }, { "snmpapi.dll",  "REXSHIM.DLL" }, { "sfc.dll",      "REXSHIM.DLL" }, { "sfc_os.dll", "REXSHIM.DLL" }
''')
open(p,'w',encoding='latin1').write(s)
# ordinals
p=R+'include/rexordmap.h'; s=open(p,encoding='latin1').read()
if '"shell32.dll", 743,' not in s:
    i=s.index('    /* WLDAP32 (shimapi55.c)')
    s=s[:i]+'''    { "winspool.drv", 202, "SetDefaultPrinterA" },
    { "winspool.drv", 204, "SetDefaultPrinterW" },
    /* SHELL32 6.0: OneNote 2007 and Office's shell extension import it by number */
    { "shell32.dll", 743, "SHCreateFileExtractIconW" },
    /* ACTIVEDS (shimapi171.c): it has no names for the linker */
    { "activeds.dll", 3, "ADsGetObject" }, { "activeds.dll", 7, "ADsBuildVarArrayStr" }, { "activeds.dll", 8, "ADsBuildVarArrayInt" }, { "activeds.dll", 9, "ADsOpenObject" },
    { "activeds.dll", 12, "ADsSetLastError" }, { "activeds.dll", 13, "ADsGetLastError" }, { "activeds.dll", 14, "AllocADsMem" }, { "activeds.dll", 15, "FreeADsMem" },
    { "activeds.dll", 16, "ReallocADsMem" }, { "activeds.dll", 17, "AllocADsStr" }, { "activeds.dll", 18, "FreeADsStr" }, { "activeds.dll", 19, "ReallocADsStr" },
'''+s[i:]
    i=s.index('    { "wldap32.dll", 13, "ldap_unbind" },')
    s=s[:i]+'''    { "wldap32.dll", 10, "ldap_abandon" }, { "wldap32.dll", 36, "ldap_count_entries" }, { "wldap32.dll", 40, "ldap_result" },
    { "wldap32.dll", 140, "ldap_get_valuesW" }, { "wldap32.dll", 194, "ldap_search_extW" }, { "wldap32.dll", 224, "ldap_value_freeW" },
'''+s[i:]
open(p,'w',encoding='latin1').write(s)
print(len(N),'functions,',len(L),'LDAP')
