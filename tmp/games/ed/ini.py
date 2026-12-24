import re
p='/home/claude/wt/games/src/shim/shimapi72.c'
s=open(p,encoding='latin-1',newline='').read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a[:70]); s=s.replace(a,b)
rep(''' *   a write keeps every other line as it is, comments and blank lines
 *   included, and the file stays UTF-16LE with its byte order mark.
 */''',''' *   a write keeps every other line as it is, comments and blank lines
 *   included, and the file stays UTF-16LE with its byte order mark.
 *
 * A file with a long name on a FAT drive of Windows NT 3.1 is opened by its
 * short one (shimapi90.c), like in every other file function: a game read
 * its settings from "rainbowsav.ini" beside it, and NT 3.1 had only the
 * defaults for it - no saved game could be chosen.
 */''')
rep('''static HANDLE open72(const WCHAR *file,''','''const WCHAR *rexsh_lfn(const WCHAR *in, WCHAR *out, int cap, int create);    /* shimapi90.c */
const char *rexsh_lfn_a(const char *in, char *out, int cap, int create);
int rexsh_lfn_active(void);
/* the name the system can open (b: room for MAX_PATH * 2) */
static const WCHAR *file72(const WCHAR *file, WCHAR *b, int create)
{
    WCHAR full[MAX_PATH * 2]; const WCHAR *r;
    if (!file || !rexsh_lfn_active()) return file;
    path72(file, full);
    r = rexsh_lfn(full, b, MAX_PATH * 2, create);
    return r == full ? file : r;                  /* (unchanged: as it was given, a bare name stays one) */
}
static const char *file72a(const char *file, char *b, int create)
{
    WCHAR w[MAX_PATH * 2], o[MAX_PATH * 2]; const WCHAR *r;
    if (!file || !rexsh_lfn_active() || !MultiByteToWideChar(CP_ACP, 0, file, -1, w, MAX_PATH * 2)) return file;
    r = file72(w, o, create);
    return r == w || !WideCharToMultiByte(CP_ACP, 0, r, -1, b, MAX_PATH * 2, NULL, NULL) ? file : b;
}
static HANDLE open72(const WCHAR *file,''')
# the five W functions: map before the first use
for name, create in (('GetPrivateProfileStringW',0),('GetPrivateProfileIntW',0),('GetPrivateProfileSectionW',0),('WritePrivateProfileStringW',1),('WritePrivateProfileSectionW',1)):
    m=re.search(r'(REXAPI \w+ WINAPI rex_'+name+r'\([^)]*\)\n\{\n)(    DWORD n = 0[^\n]*?)WCHAR \*t = load72\(file, &n\);\n',s)
    assert m,name
    s=s[:m.start()]+m.group(1)+m.group(2)+'WCHAR fb[MAX_PATH * 2], *t = load72(file = file72(file, fb, %d), &n);\n'%create+s[m.end():]
for name, create in (('GetPrivateProfileStringA',0),('GetPrivateProfileIntA',0),('GetPrivateProfileSectionA',0),('WritePrivateProfileStringA',1),('WritePrivateProfileSectionA',1)):
    m=re.search(r'(REXAPI \w+ WINAPI rex_'+name+r'\([^)]*\)\n\{\n)(    WCHAR [^\n]*?;)([^\n]*)\n',s)
    assert m,name
    line=m.group(2)+m.group(3)
    s=s[:m.start()]+m.group(1)+line+' char fb[MAX_PATH * 2];\n    file = file72a(file, fb, %d);\n'%create+s[m.end():]
open(p,'w',encoding='latin-1',newline='').write(s)
