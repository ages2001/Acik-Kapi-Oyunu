/*
 * msi_undo.c - what an installation that fails puts back (additions to Wine's msi)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine's Windows Installer undoes a failed installation by removing what the
 * package installs.  Files, registry values and services that were there
 * before went with it: the set-up of .NET Framework 4 failed on NT 3.1 and took
 * the MSCOREE.DLL of the .NET Framework 3.5 along.  Windows Installer keeps
 * what it replaces until the end, in <drive>:\Config.Msi\*.rbf.  Here, too:
 *
 *   msi_undo_file    before a file is written over or deleted: the old one is
 *                    moved to Config.Msi; also says which files were not there
 *   msi_undo_value   before a registry value is written
 *   msi_undo_note    a service or a registry key that existed already
 *   msi_undo_restore after the rollback script: everything as it was
 *   msi_undo_commit  after success: the old files go
 */
#include <stdarg.h>
#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winuser.h"
#include "wine/debug.h"
#include "msipriv.h"

WINE_DEFAULT_DEBUG_CHANNEL(msi);

enum { U_CREATED, U_SAVED, U_KEPT };                   /* not there before; moved away; there and could not be saved */
struct ufile { struct ufile *prev; DWORD hash; int what; WCHAR *backup; WCHAR path[1]; };
struct uvalue { struct uvalue *prev; HKEY root; REGSAM view; WCHAR *name; DWORD type, size; BYTE *data; int was; WCHAR key[1]; };
struct unote { struct unote *next; WCHAR kind; WCHAR name[1]; };
struct undo { int off; struct ufile *files; struct uvalue *values; struct unote *notes; DWORD serial; };

static struct undo *undo_of( MSIPACKAGE *package )
{
    struct undo *u = package->undo;

    if (!u && (u = calloc( 1, sizeof(*u) )))
    {
        package->undo = u;
        u->off = msi_get_property_int( package->db, L"RollbackDisabled", 0 ) != 0;
        u->serial = GetTickCount();
    }
    return u;
}
static BOOL recording( MSIPACKAGE *package )
{
    struct undo *u;
    return !package->need_rollback && (u = undo_of( package )) && !u->off;
}
static DWORD hash_of( const WCHAR *s )
{
    DWORD h = 2166136261u;
    for (; *s; s++) h = (h ^ (*s >= 'a' && *s <= 'z' ? *s - 32 : *s == '/' ? '\\' : *s)) * 16777619u;
    return h;
}
static struct ufile *find_file( struct undo *u, const WCHAR *path )
{
    DWORD h = hash_of( path );
    struct ufile *f;
    for (f = u ? u->files : NULL; f; f = f->prev) if (f->hash == h && !wcsicmp( f->path, path )) return f;
    return NULL;
}
static WCHAR *folder_of( const WCHAR *path )           /* <drive>:\Config.Msi, else the file's own folder */
{
    WCHAR *d = malloc( (lstrlenW( path ) + 16) * sizeof(WCHAR) ), *p;

    if (!d) return NULL;
    if (path[0] && path[1] == ':')
    {
        d[0] = path[0]; lstrcpyW( d + 1, L":\\Config.Msi" );
        if (CreateDirectoryW( d, NULL )) SetFileAttributesW( d, FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM );
        if (GetFileAttributesW( d ) != INVALID_FILE_ATTRIBUTES) return d;
    }
    lstrcpyW( d, path );
    if ((p = wcsrchr( d, '\\' ))) *p = 0;
    return d;
}

/* keep: the file stays where it is as well (what comes next reads it) */
void msi_undo_file( MSIPACKAGE *package, const WCHAR *path, BOOL keep )
{
    struct undo *u;
    struct ufile *f;
    WCHAR *dir;
    int n;

    if (!path || !recording( package ) || find_file( (u = package->undo), path )) return;
    if (!(f = calloc( 1, sizeof(*f) + lstrlenW( path ) * sizeof(WCHAR) ))) return;
    lstrcpyW( f->path, path );
    f->hash = hash_of( path );
    f->what = U_CREATED;
    msi_disable_fs_redirection( package );
    if (GetFileAttributesW( path ) != INVALID_FILE_ATTRIBUTES)
    {
        f->what = U_KEPT;
        if ((dir = folder_of( path )) && (f->backup = malloc( (lstrlenW( dir ) + 16) * sizeof(WCHAR) )))
        {
            for (n = 0; n < 1000; n++)
            {
                swprintf( f->backup, lstrlenW( dir ) + 16, L"%s\\%08X.rbf", dir, u->serial++ );
                if (GetFileAttributesW( f->backup ) == INVALID_FILE_ATTRIBUTES) break;
            }
            if ((!keep && MoveFileW( path, f->backup )) || CopyFileW( path, f->backup, TRUE )) f->what = U_SAVED;
            else
            {
                WARN( "%s cannot be saved (%lu)\n", debugstr_w(path), GetLastError() );
                free( f->backup ); f->backup = NULL;
            }
        }
        free( dir );
    }
    msi_revert_fs_redirection( package );
    TRACE( "%s: %d %s\n", debugstr_w(path), f->what, debugstr_w(f->backup) );
    f->prev = u->files; u->files = f;
}
/* did this installation write the file? */
BOOL msi_undo_wrote( MSIPACKAGE *package, const WCHAR *path )
{
    struct ufile *f = path ? find_file( package->undo, path ) : NULL;
    return f && f->what != U_KEPT;
}

void msi_undo_value( MSIPACKAGE *package, HKEY root, REGSAM view, const WCHAR *key, const WCHAR *name, HKEY open )
{
    struct uvalue *v;
    struct undo *u;

    if (!key || !recording( package ) || !(v = calloc( 1, sizeof(*v) + lstrlenW( key ) * sizeof(WCHAR) ))) return;
    u = package->undo;
    lstrcpyW( v->key, key );
    v->root = root; v->view = view;
    v->name = name ? wcsdup( name ) : NULL;
    if (!RegQueryValueExW( open, name, NULL, &v->type, NULL, &v->size ))
    {
        v->was = 1;
        if (v->size && (!(v->data = malloc( v->size )) || RegQueryValueExW( open, name, NULL, &v->type, v->data, &v->size ))) v->was = 2;      /* (not read: left alone) */
    }
    v->prev = u->values; u->values = v;
}

/* kind: 'S' a service, 'K' a registry key with all that is below */
void msi_undo_note( MSIPACKAGE *package, WCHAR kind, const WCHAR *name )
{
    struct unote *n;
    if (!name || !recording( package ) || !(n = calloc( 1, sizeof(*n) + lstrlenW( name ) * sizeof(WCHAR) ))) return;
    n->kind = kind; lstrcpyW( n->name, name );
    n->next = ((struct undo *)package->undo)->notes; ((struct undo *)package->undo)->notes = n;
}
BOOL msi_undo_noted( MSIPACKAGE *package, WCHAR kind, const WCHAR *name )
{
    struct undo *u = package->undo;
    struct unote *n;
    for (n = u ? u->notes : NULL; n; n = n->next) if (n->kind == kind && !wcsicmp( n->name, name )) return TRUE;
    return FALSE;
}
BOOL msi_undo_any( MSIPACKAGE *package )
{
    struct undo *u = package->undo;
    return u && (u->files || u->values);
}

static void end_folder( const WCHAR *backup )          /* Config.Msi goes when it is empty */
{
    WCHAR d[] = L"?:\\Config.Msi";
    if (!backup || backup[1] != ':') return;
    d[0] = backup[0];
    RemoveDirectoryW( d );
}
static void free_all( MSIPACKAGE *package )
{
    struct undo *u = package->undo;
    struct ufile *f; struct uvalue *v; struct unote *n;

    if (!u) return;
    while ((f = u->files)) { u->files = f->prev; free( f->backup ); free( f ); }
    while ((v = u->values)) { u->values = v->prev; free( v->name ); free( v->data ); free( v ); }
    while ((n = u->notes)) { u->notes = n->next; free( n ); }
    package->undo = NULL;
    free( u );
}

void msi_undo_restore( MSIPACKAGE *package )
{
    struct undo *u = package->undo;
    struct ufile *f; struct uvalue *v;
    HKEY hkey;

    if (!u) return;
    msi_disable_fs_redirection( package );
    for (f = u->files; f; f = f->prev)                 /* (the last one first) */
    {
        if (f->what == U_KEPT) continue;
        if (GetFileAttributesW( f->path ) != INVALID_FILE_ATTRIBUTES)
        {
            SetFileAttributesW( f->path, FILE_ATTRIBUTE_NORMAL );
            if (!DeleteFileW( f->path ) && f->what == U_SAVED) msi_move_aside( package, f->path );
            else if (GetFileAttributesW( f->path ) != INVALID_FILE_ATTRIBUTES && f->what == U_CREATED) MoveFileExW( f->path, NULL, MOVEFILE_DELAY_UNTIL_REBOOT );
        }
        if (f->what != U_SAVED) continue;
        if (!MoveFileW( f->backup, f->path ))
        {
            WCHAR *dir = wcsdup( f->path ), *p;
            if (dir && (p = wcsrchr( dir, '\\' ))) { *p = 0; msi_create_full_path( package, dir ); }
            free( dir );
            if (!MoveFileW( f->backup, f->path ) && !MoveFileExW( f->backup, f->path, MOVEFILE_DELAY_UNTIL_REBOOT | MOVEFILE_REPLACE_EXISTING ))
                ERR( "%s could not be put back, it is %s (%lu)\n", debugstr_w(f->path), debugstr_w(f->backup), GetLastError() );
        }
        end_folder( f->backup );
    }
    msi_revert_fs_redirection( package );
    for (v = u->values; v; v = v->prev)
    {
        if (v->was == 2) continue;
        if (v->was)
        {
            if (RegCreateKeyExW( v->root, v->key, 0, NULL, 0, KEY_SET_VALUE | v->view, NULL, &hkey, NULL )) continue;
            RegSetValueExW( hkey, v->name, 0, v->type, v->data, v->size );
        }
        else
        {
            if (RegOpenKeyExW( v->root, v->key, 0, KEY_SET_VALUE | v->view, &hkey )) continue;
            RegDeleteValueW( hkey, v->name );
        }
        RegCloseKey( hkey );
    }
    free_all( package );
}

void msi_undo_commit( MSIPACKAGE *package )
{
    struct undo *u = package->undo;
    struct ufile *f;

    if (!u) return;
    for (f = u->files; f; f = f->prev)
    {
        if (f->what != U_SAVED) continue;
        SetFileAttributesW( f->backup, FILE_ATTRIBUTE_NORMAL );
        if (!DeleteFileW( f->backup )) MoveFileExW( f->backup, NULL, MOVEFILE_DELAY_UNTIL_REBOOT );      /* (a program that runs, a DLL in use) */
        end_folder( f->backup );
    }
    free_all( package );
}
