def rep(p,a,b,n=1):
    s=open(p,encoding='latin-1',newline='').read()
    assert s.count(a)==n,(p,s.count(a),a[:70]); s=s.replace(a,b); open(p,'w',encoding='latin-1',newline='').write(s)
R='/home/claude/wt/games/'
rep(R+'src/shim/shimapi26.c','''REXAPI UINT WINAPI rex_GetTempFileNameW(LPCWSTR dir, LPCWSTR pre, UINT uniq, LPWSTR out)
{ PW(b, dir); return GetTempFileNameW(b_, pre, uniq, out); }
''','''/* A name that belongs to a folder: CreateFile(CREATE_NEW) answers "access
 * denied" for it on Windows NT 3.1 and not "file exists" as later, and
 * GetTempFileName gives up with 0 / ERROR_ACCESS_DENIED - the next call
 * looks at the next number (measured, src/test/tmptest.c).  The numbers
 * start again with every start of Windows, so a folder left behind by a
 * program that was cut off (a Multimedia Fusion game's C:\\TEMP\\MRT6.TMP)
 * kept that program from starting ever after: "Cannot create subdirectory
 * in temporary directory !". */
#define TEMPTRY(call) \\
    UINT r; int i = 0; \\
    do r = call; while (!r && !uniq && GetLastError() == ERROR_ACCESS_DENIED && ++i < 100); \\
    return r
REXAPI UINT WINAPI rex_GetTempFileNameW(LPCWSTR dir, LPCWSTR pre, UINT uniq, LPWSTR out)
{ PW(b, dir); { TEMPTRY(GetTempFileNameW(b_, pre, uniq, out)); } }
REXAPI UINT WINAPI rex_GetTempFileNameA(LPCSTR dir, LPCSTR pre, UINT uniq, LPSTR out)
{ PA(b, dir); { TEMPTRY(GetTempFileNameA(b_, pre, uniq, out)); } }
''')
rep(R+'src/shim/shimapi26.c',''' "SetCurrentDirectoryW", "GetTempFileNameW",
''',''' "SetCurrentDirectoryW", "GetTempFileNameW", "GetTempFileNameA",
''')
rep(R+'src/shim/shimapi26.c',''' *             GetTempFileNameW
''',''' *             GetTempFileNameW GetTempFileNameA
''')
rep(R+'src/common/rexhost.h','''        "GetDriveTypeW", "SetCurrentDirectoryW", "GetTempFileNameW",
''','''        "GetDriveTypeW", "SetCurrentDirectoryW", "GetTempFileNameW", "GetTempFileNameA",
''')
