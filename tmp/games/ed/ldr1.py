p='/home/claude/wt/games/src/loader/rexldr.c'
s=open(p,encoding='latin-1',newline='').read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a[:80])
    s=s.replace(a,b)
rep('''/* the original back over a prepared program, also one that is running (a
 * service started at boot, ImDisk's RAM disk starter on NT 3.1) */
static int restore_orig(const char *backup, const char *path, const char *bdir)
{
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    if (CopyFileA(backup, path, FALSE)) return 1;
''','''/* A big file goes from one place to the other by renaming it, not by a copy:
 * a game of 376 MB in one file (measured) needs the disk room and the time
 * for one more copy of itself then, not for two.  1: from is now to. */
#define BIG_FILE 0x800000UL
static int move_big(const char *from, const char *to)
{
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(from, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    FindClose(h);
    if (!fd.nFileSizeHigh && fd.nFileSizeLow < BIG_FILE) return 0;
    SetFileAttributesA(to, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(to);
    return MoveFileA(from, to);              /* (fails when it is in use, or to still exists: copied then) */
}

/* the original back over a prepared program, also one that is running (a
 * service started at boot, ImDisk's RAM disk starter on NT 3.1) */
static int restore_orig(const char *backup, const char *path, const char *bdir)
{
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    if (move_big(backup, path) || CopyFileA(backup, path, FALSE)) return 1;
''')
rep('''    SetFileAttributesA(backup, FILE_ATTRIBUTE_NORMAL);
    if (!CopyFileA(path, backup, FALSE) || !replace_file(tmp, path)) {
        DWORD e = GetLastError();
        DeleteFileA(tmp);
''','''    SetFileAttributesA(backup, FILE_ATTRIBUTE_NORMAL);
    rc = move_big(path, backup);
    if (rc ? !MoveFileA(tmp, path) : (!CopyFileA(path, backup, FALSE) || !replace_file(tmp, path))) {
        DWORD e = GetLastError();
        if (rc) MoveFileA(backup, path);
        DeleteFileA(tmp);
''')
open(p,'w',encoding='latin-1',newline='').write(s)
