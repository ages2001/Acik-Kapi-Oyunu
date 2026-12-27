/*
 * shimapi203.c - RetroExtender shim, batch 203: the path functions of Windows 8
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   pathcch   PathAllocCanonicalize PathAllocCombine PathCchAddBackslash(Ex)
 *             PathCchAddExtension PathCchAppend(Ex) PathCchCanonicalize(Ex)
 *             PathCchCombine(Ex) PathCchFindExtension PathCchIsRoot
 *             PathCchRemoveBackslash(Ex) PathCchRemoveExtension
 *             PathCchRemoveFileSpec PathCchRenameExtension PathCchSkipRoot
 *             PathCchStripPrefix PathCchStripToRoot PathIsUNCEx
 *
 * They only compute; nothing asks the file system.  From Wine 11.0's
 * dlls/kernelbase/path.c (Copyright 2018 Nikolay Sivov, 2018 Zhiyi Zhang; GNU
 * LGPL 2.1 or later), which passes the checks of dlls/kernelbase/tests/path.c;
 * adapted to C89 and to systems without the wide functions of the C run time.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define PATHCCH_NONE 0
#define PATHCCH_ALLOW_LONG_PATHS 0x01
#define PATHCCH_FORCE_ENABLE_LONG_NAME_PROCESS 0x02
#define PATHCCH_FORCE_DISABLE_LONG_NAME_PROCESS 0x04
#define PATHCCH_DO_NOT_NORMALIZE_SEGMENTS 0x08
#define PATHCCH_ENSURE_IS_EXTENDED_LENGTH_PATH 0x10
#define PATHCCH_ENSURE_TRAILING_SLASH 0x20
#define PATHCCH_MAX_CCH 0x8000
#ifndef HRESULT_FROM_WIN32
#define HRESULT_FROM_WIN32(x) ((HRESULT)((x) | 0x80070000UL))
#endif

static int low203(WCHAR c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static BOOL alpha203(WCHAR c) { return low203(c) >= 'a' && low203(c) <= 'z'; }
static BOOL hex203(WCHAR c) { return (c >= '0' && c <= '9') || (low203(c) >= 'a' && low203(c) <= 'f'); }
static int nicmp203(const WCHAR *a, const WCHAR *b, int n)
{
    for (; n > 0; n--, a++, b++) { int d = low203(*a) - low203(*b); if (d) return d; if (!*a) break; }
    return 0;
}
static int ncmp203(const WCHAR *a, const WCHAR *b, int n)
{
    for (; n > 0; n--, a++, b++) { if (*a != *b) return (int)*a - (int)*b; if (!*a) break; }
    return 0;
}
static SIZE_T nlen203(const WCHAR *s, SIZE_T n) { SIZE_T i = 0; while (i < n && s[i]) i++; return i; }
static WCHAR *rchr203(WCHAR *s) { WCHAR *r = NULL; for (; *s; s++) if (*s == '\\') r = s; return r; }

REXAPI HRESULT WINAPI rex_PathAllocCanonicalize(const WCHAR *path_in, DWORD flags, WCHAR **path_out);
REXAPI HRESULT WINAPI rex_PathAllocCombine(const WCHAR *path1, const WCHAR *path2, DWORD flags, WCHAR **out);
REXAPI HRESULT WINAPI rex_PathCchAddBackslash(WCHAR *path, SIZE_T size);
REXAPI HRESULT WINAPI rex_PathCchAddBackslashEx(WCHAR *path, SIZE_T size, WCHAR **endptr, SIZE_T *remaining);
REXAPI HRESULT WINAPI rex_PathCchAddExtension(WCHAR *path, SIZE_T size, const WCHAR *extension);
REXAPI HRESULT WINAPI rex_PathCchAppend(WCHAR *path1, SIZE_T size, const WCHAR *path2);
REXAPI HRESULT WINAPI rex_PathCchAppendEx(WCHAR *path1, SIZE_T size, const WCHAR *path2, DWORD flags);
REXAPI HRESULT WINAPI rex_PathCchCanonicalize(WCHAR *out, SIZE_T size, const WCHAR *in);
REXAPI HRESULT WINAPI rex_PathCchCanonicalizeEx(WCHAR *out, SIZE_T size, const WCHAR *in, DWORD flags);
REXAPI HRESULT WINAPI rex_PathCchCombine(WCHAR *out, SIZE_T size, const WCHAR *path1, const WCHAR *path2);
REXAPI HRESULT WINAPI rex_PathCchCombineEx(WCHAR *out, SIZE_T size, const WCHAR *path1, const WCHAR *path2, DWORD flags);
REXAPI HRESULT WINAPI rex_PathCchFindExtension(const WCHAR *path, SIZE_T size, LPCWSTR *extension);
REXAPI BOOL WINAPI rex_PathCchIsRoot(const WCHAR *path);
REXAPI HRESULT WINAPI rex_PathCchRemoveBackslash(WCHAR *path, SIZE_T path_size);
REXAPI HRESULT WINAPI rex_PathCchRemoveBackslashEx(WCHAR *path, SIZE_T path_size, WCHAR **path_end, SIZE_T *free_size);
REXAPI HRESULT WINAPI rex_PathCchRemoveExtension(WCHAR *path, SIZE_T size);
REXAPI HRESULT WINAPI rex_PathCchRemoveFileSpec(WCHAR *path, SIZE_T size);
REXAPI HRESULT WINAPI rex_PathCchRenameExtension(WCHAR *path, SIZE_T size, const WCHAR *extension);
REXAPI HRESULT WINAPI rex_PathCchSkipRoot(const WCHAR *path, const WCHAR **root_end);
REXAPI HRESULT WINAPI rex_PathCchStripPrefix(WCHAR *path, SIZE_T size);
REXAPI HRESULT WINAPI rex_PathCchStripToRoot(WCHAR *path, SIZE_T size);
REXAPI BOOL WINAPI rex_PathIsUNCEx(const WCHAR *path, const WCHAR **server);

static BOOL drive203( const WCHAR *str )
{
    return alpha203( str[0] ) && str[1] == ':';
}

static BOOL unc203(const WCHAR *string)
{
    return !nicmp203(string, L"\\\\?\\UNC\\", 8 );
}

static BOOL disk203(const WCHAR *string)
{
    return !ncmp203(string, L"\\\\?\\", 4) && drive203( string + 4 );
}

static BOOL volume203(const WCHAR *string)
{
    const WCHAR *guid;
    INT i = 0;

    if (nicmp203( string, L"\\\\?\\Volume", 10 )) return FALSE;

    guid = string + 10;

    while (i <= 37)
    {
        switch (i)
        {
        case 0:
            if (guid[i] != '{') return FALSE;
            break;
        case 9:
        case 14:
        case 19:
        case 24:
            if (guid[i] != '-') return FALSE;
            break;
        case 37:
            if (guid[i] != '}') return FALSE;
            break;
        default:
            if (!hex203(guid[i])) return FALSE;
            break;
        }
        i++;
    }

    return TRUE;
}

/* Get the next character beyond end of the segment.
   Return TRUE if the last segment ends with a backslash */
static BOOL next203(const WCHAR *next, const WCHAR **next_segment)
{
    while (*next && *next != '\\') next++;
    if (*next == '\\')
    {
        *next_segment = next + 1;
        return TRUE;
    }
    else
    {
        *next_segment = next;
        return FALSE;
    }
}

/* Find the last character of the root in a path, if there is one, without any segments */
static const WCHAR *root203(const WCHAR *path)
{
    /* Find path root */
    if (volume203(path))
        return path[48] == '\\' ? path + 48 : path + 47;
    else if (unc203(path))
        return path + 7;
    else if (disk203(path))
        return path[6] == '\\' ? path + 6 : path + 5;
    /* \\ */
    else if (path[0] == '\\' && path[1] == '\\')
        return path + 1;
    /* \ */
    else if (path[0] == '\\')
        return path;
    /* X:\ */
    else if (drive203( path ))
        return path[2] == '\\' ? path + 2 : path + 1;
    else
        return NULL;
}

REXAPI HRESULT WINAPI rex_PathAllocCanonicalize(const WCHAR *path_in, DWORD flags, WCHAR **path_out)
{
    WCHAR *buffer, *dst;
    const WCHAR *src;
    const WCHAR *root_end;
    SIZE_T buffer_size, length;

    if (!path_in || !path_out
        || ((flags & PATHCCH_FORCE_ENABLE_LONG_NAME_PROCESS) && (flags & PATHCCH_FORCE_DISABLE_LONG_NAME_PROCESS))
        || (flags & (PATHCCH_FORCE_ENABLE_LONG_NAME_PROCESS | PATHCCH_FORCE_DISABLE_LONG_NAME_PROCESS)
            && !(flags & PATHCCH_ALLOW_LONG_PATHS))
        || ((flags & PATHCCH_ENSURE_IS_EXTENDED_LENGTH_PATH) && (flags & PATHCCH_ALLOW_LONG_PATHS)))
    {
        if (path_out) *path_out = NULL;
        return E_INVALIDARG;
    }

    length = lstrlenW(path_in);
    if ((length + 1 > MAX_PATH && !(flags & (PATHCCH_ALLOW_LONG_PATHS | PATHCCH_ENSURE_IS_EXTENDED_LENGTH_PATH)))
        || (length + 1 > PATHCCH_MAX_CCH))
    {
        *path_out = NULL;
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    }

    /* PATHCCH_ENSURE_IS_EXTENDED_LENGTH_PATH implies PATHCCH_DO_NOT_NORMALIZE_SEGMENTS */
    if (flags & PATHCCH_ENSURE_IS_EXTENDED_LENGTH_PATH) flags |= PATHCCH_DO_NOT_NORMALIZE_SEGMENTS;

    /* path length + possible \\?\ addition + possible \ addition + NUL */
    buffer_size = (length + 6) * sizeof(WCHAR);
    buffer = LocalAlloc(LMEM_ZEROINIT, buffer_size);
    if (!buffer)
    {
        *path_out = NULL;
        return E_OUTOFMEMORY;
    }

    src = path_in;
    dst = buffer;

    root_end = root203(path_in);
    if (root_end) root_end = buffer + (root_end - path_in);

    /* Copy path root */
    if (root_end)
    {
        memcpy(dst, src, (root_end - buffer + 1) * sizeof(WCHAR));
        src += root_end - buffer + 1;
        if(rex_PathCchStripPrefix(dst, length + 6) == S_OK)
        {
            /* Fill in \ in X:\ if the \ is missing */
            if (drive203( dst ) && dst[2]!= '\\')
            {
                dst[2] = '\\';
                dst[3] = 0;
            }
            dst = buffer + lstrlenW(buffer);
            root_end = dst;
        }
        else
            dst += root_end - buffer + 1;
    }

    while (*src)
    {
        if (src[0] == '.')
        {
            if (src[1] == '.')
            {
                /* Keep one . after * */
                if (dst > buffer && dst[-1] == '*')
                {
                    *dst++ = *src++;
                    continue;
                }

                /* Keep the .. if not surrounded by \ */
                if ((src[2] != '\\' && src[2]) || (dst > buffer && dst[-1] != '\\'))
                {
                    *dst++ = *src++;
                    *dst++ = *src++;
                    continue;
                }

                /* Remove the \ before .. if the \ is not part of root */
                if (dst > buffer && dst[-1] == '\\' && (!root_end || dst - 1 > root_end))
                {
                    *--dst = '\0';
                    /* Remove characters until a \ is encountered */
                    while (dst > buffer)
                    {
                        if (dst[-1] == '\\')
                        {
                            *--dst = 0;
                            break;
                        }
                        else
                            *--dst = 0;
                    }
                }
                /* Remove the extra \ after .. if the \ before .. wasn't deleted */
                else if (src[2] == '\\')
                    src++;

                src += 2;
            }
            else
            {
                /* Keep the . if not surrounded by \ */
                if ((src[1] != '\\' && src[1]) || (dst > buffer && dst[-1] != '\\'))
                {
                    *dst++ = *src++;
                    continue;
                }

                /* Remove the \ before . if the \ is not part of root */
                if (dst > buffer && dst[-1] == '\\' && (!root_end || dst - 1 > root_end)) dst--;
                /* Remove the extra \ after . if the \ before . wasn't deleted */
                else if (src[1] == '\\')
                    src++;

                src++;
            }

            /* If X:\ is not complete, then complete it */
            if (drive203( buffer ) && buffer[2] != '\\')
            {
                root_end = buffer + 2;
                dst = buffer + 3;
                buffer[2] = '\\';
                /* If next character is \, use the \ to fill in */
                if (src[0] == '\\') src++;
            }
        }
        /* Copy over */
        else
            *dst++ = *src++;
    }
    /* End the path */
    *dst = 0;

    /* Strip multiple trailing . */
    if (!(flags & PATHCCH_DO_NOT_NORMALIZE_SEGMENTS))
    {
        while (dst > buffer && dst[-1] == '.')
        {
            /* Keep a . after * */
            if (dst - 1 > buffer && dst[-2] == '*')
                break;
            /* If . follow a : at the second character, remove the . and add a \ */
            else if (dst - 1 > buffer && dst[-2] == ':' && dst - 2 == buffer + 1)
                *--dst = '\\';
            else
                *--dst = 0;
        }
    }

    /* If result path is empty, fill in \ */
    if (!*buffer)
    {
        buffer[0] = '\\';
        buffer[1] = 0;
    }

    /* Extend the path if needed */
    length = lstrlenW(buffer);
    if (((length + 1 > MAX_PATH && drive203( buffer ))
         || (drive203( buffer ) && flags & PATHCCH_ENSURE_IS_EXTENDED_LENGTH_PATH))
        && !(flags & PATHCCH_FORCE_ENABLE_LONG_NAME_PROCESS))
    {
        memmove(buffer + 4, buffer, (length + 1) * sizeof(WCHAR));
        buffer[0] = '\\';
        buffer[1] = '\\';
        buffer[2] = '?';
        buffer[3] = '\\';
    }

    /* Add a trailing backslash to the path if needed */
    if (flags & PATHCCH_ENSURE_TRAILING_SLASH)
        rex_PathCchAddBackslash(buffer, buffer_size);

    *path_out = buffer;
    return S_OK;
}

REXAPI HRESULT WINAPI rex_PathAllocCombine(const WCHAR *path1, const WCHAR *path2, DWORD flags, WCHAR **out)
{
    SIZE_T combined_length, length2;
    WCHAR *combined_path;
    BOOL add_backslash = FALSE;
    HRESULT hr;

    if ((!path1 && !path2) || !out)
    {
        if (out) *out = NULL;
        return E_INVALIDARG;
    }

    if (!path1 || !path2) return rex_PathAllocCanonicalize(path1 ? path1 : path2, flags, out);

    /* If path2 is fully qualified, use path2 only */
    if (drive203( path2 ) || (path2[0] == '\\' && path2[1] == '\\'))
    {
        path1 = path2;
        path2 = NULL;
        add_backslash = (drive203(path1) && !path1[2])
                        || (disk203(path1) && !path1[6]);
    }

    length2 = path2 ? lstrlenW(path2) : 0;
    /* path1 length + path2 length + possible backslash + NULL */
    combined_length = lstrlenW(path1) + length2 + 2;

    combined_path = HeapAlloc(GetProcessHeap(), 0, combined_length * sizeof(WCHAR));
    if (!combined_path)
    {
        *out = NULL;
        return E_OUTOFMEMORY;
    }

    lstrcpyW(combined_path, path1);
    rex_PathCchStripPrefix(combined_path, combined_length);
    if (add_backslash) rex_PathCchAddBackslashEx(combined_path, combined_length, NULL, NULL);

    if (path2 && path2[0])
    {
        if (path2[0] == '\\' && path2[1] != '\\')
        {
            rex_PathCchStripToRoot(combined_path, combined_length);
            path2++;
        }

        rex_PathCchAddBackslashEx(combined_path, combined_length, NULL, NULL);
        lstrcatW(combined_path, path2);
    }

    hr = rex_PathAllocCanonicalize(combined_path, flags, out);
    HeapFree(GetProcessHeap(), 0, combined_path);
    return hr;
}

REXAPI HRESULT WINAPI rex_PathCchAddBackslash(WCHAR *path, SIZE_T size)
{
    return rex_PathCchAddBackslashEx(path, size, NULL, NULL);
}

REXAPI HRESULT WINAPI rex_PathCchAddBackslashEx(WCHAR *path, SIZE_T size, WCHAR **endptr, SIZE_T *remaining)
{
    BOOL needs_termination;
    SIZE_T length;

    length = lstrlenW(path);
    needs_termination = size && length && path[length - 1] != '\\';

    if (length >= (needs_termination ? size - 1 : size))
    {
        if (endptr) *endptr = NULL;
        if (remaining) *remaining = 0;
        return ((HRESULT)0x8007007AL);
    }

    if (!needs_termination)
    {
        if (endptr) *endptr = path + length;
        if (remaining) *remaining = size - length;
        return S_FALSE;
    }

    path[length++] = '\\';
    path[length] = 0;

    if (endptr) *endptr = path + length;
    if (remaining) *remaining = size - length;

    return S_OK;
}

REXAPI HRESULT WINAPI rex_PathCchAddExtension(WCHAR *path, SIZE_T size, const WCHAR *extension)
{
    const WCHAR *existing_extension, *next;
    SIZE_T path_length, extension_length, dot_length;
    BOOL has_dot;
    HRESULT hr;

    if (!path || !size || size > PATHCCH_MAX_CCH || !extension) return E_INVALIDARG;

    next = extension;
    while (*next)
    {
        if ((*next == '.' && next > extension) || *next == ' ' || *next == '\\') return E_INVALIDARG;
        next++;
    }

    has_dot = extension[0] == '.';

    hr = rex_PathCchFindExtension(path, size, &existing_extension);
    if (FAILED(hr)) return hr;
    if (*existing_extension) return S_FALSE;

    path_length = nlen203(path, size);
    dot_length = has_dot ? 0 : 1;
    extension_length = lstrlenW(extension);

    if (path_length + dot_length + extension_length + 1 > size) return ((HRESULT)0x8007007AL);

    /* If extension is empty or only dot, return S_OK with path unchanged */
    if (!extension[0] || (extension[0] == '.' && !extension[1])) return S_OK;

    if (!has_dot)
    {
        path[path_length] = '.';
        path_length++;
    }

    lstrcpyW(path + path_length, extension);
    return S_OK;
}

REXAPI HRESULT WINAPI rex_PathCchAppend(WCHAR *path1, SIZE_T size, const WCHAR *path2)
{
    return rex_PathCchAppendEx(path1, size, path2, PATHCCH_NONE);
}

REXAPI HRESULT WINAPI rex_PathCchAppendEx(WCHAR *path1, SIZE_T size, const WCHAR *path2, DWORD flags)
{
    HRESULT hr;
    WCHAR *result;

    if (!path1 || !size) return E_INVALIDARG;

    /* Create a temporary buffer for result because we need to keep path1 unchanged if error occurs.
     * And rex_PathCchCombineEx writes empty result if there is error so we can't just use path1 as output
     * buffer for rex_PathCchCombineEx */
    result = HeapAlloc(GetProcessHeap(), 0, size * sizeof(WCHAR));
    if (!result) return E_OUTOFMEMORY;

    /* Avoid the single backslash behavior with rex_PathCchCombineEx when appending */
    if (path2 && path2[0] == '\\' && path2[1] != '\\') path2++;

    hr = rex_PathCchCombineEx(result, size, path1, path2, flags);
    if (SUCCEEDED(hr)) memcpy(path1, result, size * sizeof(WCHAR));

    HeapFree(GetProcessHeap(), 0, result);
    return hr;
}

REXAPI HRESULT WINAPI rex_PathCchCanonicalize(WCHAR *out, SIZE_T size, const WCHAR *in)
{
    /* Not X:\ and path > MAX_PATH - 4, return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE) */
    if (lstrlenW(in) > MAX_PATH - 4 && !(drive203( in ) && in[2] == '\\'))
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);

    return rex_PathCchCanonicalizeEx(out, size, in, PATHCCH_NONE);
}

REXAPI HRESULT WINAPI rex_PathCchCanonicalizeEx(WCHAR *out, SIZE_T size, const WCHAR *in, DWORD flags)
{
    WCHAR *buffer;
    SIZE_T length;
    HRESULT hr;

    if (!size) return E_INVALIDARG;

    hr = rex_PathAllocCanonicalize(in, flags, &buffer);
    if (FAILED(hr)) return hr;

    length = lstrlenW(buffer);
    if (size < length + 1)
    {
        /* No root and path > MAX_PATH - 4, return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE) */
        if (length > MAX_PATH - 4 && !(in[0] == '\\' || (drive203( in ) && in[2] == '\\')))
            hr = HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
        else
            hr = ((HRESULT)0x8007007AL);
    }

    if (SUCCEEDED(hr))
    {
        memcpy(out, buffer, (length + 1) * sizeof(WCHAR));

        /* Fill a backslash at the end of X: */
        if (drive203( out ) && !out[2] && size > 3)
        {
            out[2] = '\\';
            out[3] = 0;
        }
    }

    LocalFree(buffer);
    return hr;
}

REXAPI HRESULT WINAPI rex_PathCchCombine(WCHAR *out, SIZE_T size, const WCHAR *path1, const WCHAR *path2)
{
    return rex_PathCchCombineEx(out, size, path1, path2, PATHCCH_NONE);
}

REXAPI HRESULT WINAPI rex_PathCchCombineEx(WCHAR *out, SIZE_T size, const WCHAR *path1, const WCHAR *path2, DWORD flags)
{
    HRESULT hr;
    WCHAR *buffer;
    SIZE_T length;

    if (!out || !size || size > PATHCCH_MAX_CCH) return E_INVALIDARG;

    hr = rex_PathAllocCombine(path1, path2, flags, &buffer);
    if (FAILED(hr))
    {
        out[0] = 0;
        return hr;
    }

    length = lstrlenW(buffer);
    if (length + 1 > size)
    {
        out[0] = 0;
        LocalFree(buffer);
        return ((HRESULT)0x8007007AL);
    }
    else
    {
        memcpy(out, buffer, (length + 1) * sizeof(WCHAR));
        LocalFree(buffer);
        return S_OK;
    }
}

REXAPI HRESULT WINAPI rex_PathCchFindExtension(const WCHAR *path, SIZE_T size, LPCWSTR *extension)
{
    const WCHAR *lastpoint = NULL;
    SIZE_T counter = 0;

    if (!path || !size || size > PATHCCH_MAX_CCH)
    {
        *extension = NULL;
        return E_INVALIDARG;
    }

    while (*path)
    {
        if (*path == '\\' || *path == ' ')
            lastpoint = NULL;
        else if (*path == '.')
            lastpoint = path;

        path++;
        counter++;
        if (counter == size || counter == PATHCCH_MAX_CCH)
        {
            *extension = NULL;
            return E_INVALIDARG;
        }
    }

    *extension = lastpoint ? lastpoint : path;
    return S_OK;
}

REXAPI BOOL WINAPI rex_PathCchIsRoot(const WCHAR *path)
{
    const WCHAR *root_end;
    const WCHAR *next;
    BOOL is_unc;

    if (!path || !*path) return FALSE;

    root_end = root203(path);
    if (!root_end) return FALSE;

    if ((is_unc = unc203(path)) || (path[0] == '\\' && path[1] == '\\' && path[2] != '?'))
    {
        next = root_end + 1;
        /* No extra segments */
        if ((is_unc && !*next) || (!is_unc && !*next)) return TRUE;

        /* Has first segment with an ending backslash but no remaining characters */
        if (next203(next, &next) && !*next) return FALSE;
        /* Has first segment with no ending backslash */
        else if (!*next)
            return TRUE;
        /* Has first segment with an ending backslash and has remaining characters*/
        else
        {
            /* Second segment must have no backslash and no remaining characters */
            return !next203(next, &next) && !*next;
        }
    }
    else if (*root_end == '\\' && !root_end[1])
        return TRUE;
    else
        return FALSE;
}

REXAPI HRESULT WINAPI rex_PathCchRemoveBackslash(WCHAR *path, SIZE_T path_size)
{
    WCHAR *path_end;
    SIZE_T free_size;

    return rex_PathCchRemoveBackslashEx(path, path_size, &path_end, &free_size);
}

REXAPI HRESULT WINAPI rex_PathCchRemoveBackslashEx(WCHAR *path, SIZE_T path_size, WCHAR **path_end, SIZE_T *free_size)
{
    const WCHAR *root_end;
    SIZE_T path_length;

    if (!path_size || !path_end || !free_size)
    {
        if (path_end) *path_end = NULL;
        if (free_size) *free_size = 0;
        return E_INVALIDARG;
    }

    path_length = nlen203(path, path_size);
    if (path_length == path_size && !path[path_length]) return E_INVALIDARG;

    root_end = root203(path);
    if (path_length > 0 && path[path_length - 1] == '\\')
    {
        *path_end = path + path_length - 1;
        *free_size = path_size - path_length + 1;
        /* If the last character is beyond end of root */
        if (!root_end || path + path_length - 1 > root_end)
        {
            path[path_length - 1] = 0;
            return S_OK;
        }
        else
            return S_FALSE;
    }
    else
    {
        *path_end = path + path_length;
        *free_size = path_size - path_length;
        return S_FALSE;
    }
}

REXAPI HRESULT WINAPI rex_PathCchRemoveExtension(WCHAR *path, SIZE_T size)
{
    const WCHAR *extension;
    WCHAR *next;
    HRESULT hr;

    if (!path || !size || size > PATHCCH_MAX_CCH) return E_INVALIDARG;

    hr = rex_PathCchFindExtension(path, size, &extension);
    if (FAILED(hr)) return hr;

    next = path + (extension - path);
    while (next - path < size && *next) *next++ = 0;

    return next == extension ? S_FALSE : S_OK;
}

REXAPI HRESULT WINAPI rex_PathCchRemoveFileSpec(WCHAR *path, SIZE_T size)
{
    WCHAR *last, *root_end;

    if (!path || !size || size > PATHCCH_MAX_CCH) return E_INVALIDARG;

    if (FAILED(rex_PathCchSkipRoot(path, (const WCHAR **)&root_end)))
        root_end = path;

    /* The backslash at the end of UNC and \\* are not considered part of root in this case */
    if (root_end > path && root_end[-1] == '\\' && ((unc203(path) && path[8])
        || (path[0] == '\\' && path[1] == '\\' && path[2] && path[2] != '?')))
        root_end--;

    if (!(last = rchr203(root_end))) last = root_end;
    if (last > root_end && last[-1] == '\\' && last[1] != '?') --last;
    if (last - path >= size) return E_INVALIDARG;
    if (!*last) return S_FALSE;
    *last = 0;
    return S_OK;
}

REXAPI HRESULT WINAPI rex_PathCchRenameExtension(WCHAR *path, SIZE_T size, const WCHAR *extension)
{
    HRESULT hr;

    hr = rex_PathCchRemoveExtension(path, size);
    if (FAILED(hr)) return hr;

    hr = rex_PathCchAddExtension(path, size, extension);
    return FAILED(hr) ? hr : S_OK;
}

REXAPI HRESULT WINAPI rex_PathCchSkipRoot(const WCHAR *path, const WCHAR **root_end)
{
    if (!path || !path[0] || !root_end
        || (!nicmp203(path, L"\\\\?", 3) && !volume203(path) && !unc203(path)
            && !disk203(path)))
        return E_INVALIDARG;

    *root_end = root203(path);
    if (*root_end)
    {
        (*root_end)++;
        if (unc203(path))
        {
            next203(*root_end, root_end);
            next203(*root_end, root_end);
        }
        else if (path[0] == '\\' && path[1] == '\\' && path[2] != '?')
        {
            /* Skip share server */
            next203(*root_end, root_end);
            /* If mount point is empty, don't skip over mount point */
            if (**root_end != '\\') next203(*root_end, root_end);
        }
    }

    return *root_end ? S_OK : E_INVALIDARG;
}

REXAPI HRESULT WINAPI rex_PathCchStripPrefix(WCHAR *path, SIZE_T size)
{
    if (!path || !size || size > PATHCCH_MAX_CCH) return E_INVALIDARG;

    if (unc203(path))
    {
        /* \\?\UNC\a -> \\a */
        if (size < lstrlenW(path + 8) + 3) return E_INVALIDARG;
        lstrcpyW(path + 2, path + 8);
        return S_OK;
    }
    else if (disk203(path))
    {
        /* \\?\C:\ -> C:\ */
        if (size < lstrlenW(path + 4) + 1) return E_INVALIDARG;
        lstrcpyW(path, path + 4);
        return S_OK;
    }
    else
        return S_FALSE;
}

REXAPI HRESULT WINAPI rex_PathCchStripToRoot(WCHAR *path, SIZE_T size)
{
    const WCHAR *root_end;
    WCHAR *segment_end;

    if (!path || !*path || !size || size > PATHCCH_MAX_CCH) return E_INVALIDARG;

    if (rex_PathCchSkipRoot(path, &root_end) == S_OK)
    {
        if (root_end && root_end > path && root_end[-1] == '\\'
            && ((unc203(path) && path[8]) || (path[0] == '\\' && path[1] == '\\' && path[2] && path[2] != '?')))
            root_end--;
        if (root_end - path >= size) return E_INVALIDARG;

        segment_end = path + (root_end - path);
        if (!*segment_end) return S_FALSE;

        *segment_end = 0;
        return S_OK;
    }
    else
    {
        *path = 0;
        return E_INVALIDARG;
    }
}

REXAPI BOOL WINAPI rex_PathIsUNCEx(const WCHAR *path, const WCHAR **server)
{
    const WCHAR *result = NULL;

    if (unc203(path))
        result = path + 8;
    else if (path[0] == '\\' && path[1] == '\\' && path[2] != '?')
        result = path + 2;

    if (server) *server = result;
    return !!result;
}

/* ---- the older names, as KERNELBASE of Windows 8 and later has them ------------------ */
/* (SHLWAPI.DLL, where the system or REX's runtime has it, keeps its own.)  From
 * Wine 11.0, dlls/kernelbase/path.c, too. */
REXAPI BOOL WINAPI rex_PathIsRootW(const WCHAR *path) { return rex_PathCchIsRoot(path); }
REXAPI BOOL WINAPI rex_PathIsRootA(const char *path)
{
    WCHAR w[MAX_PATH];
    if (!path || !MultiByteToWideChar(CP_ACP, 0, path, -1, w, MAX_PATH)) return FALSE;
    if (unc203(w) || disk203(w) || volume203(w)) return FALSE;
    return rex_PathCchIsRoot(w);
}
REXAPI BOOL WINAPI rex_PathStripToRootW(WCHAR *path) { return SUCCEEDED(rex_PathCchStripToRoot(path, PATHCCH_MAX_CCH)); }
REXAPI BOOL WINAPI rex_PathStripToRootA(char *path)
{
    WCHAR w[MAX_PATH];
    if (!path || !MultiByteToWideChar(CP_ACP, 0, path, -1, w, MAX_PATH)) return FALSE;
    *path = 0;
    if (unc203(w) || disk203(w) || volume203(w)) return FALSE;
    if (!rex_PathStripToRootW(w)) return FALSE;
    return !!WideCharToMultiByte(CP_ACP, 0, w, -1, path, MAX_PATH, 0, 0);
}
/* where the part that stays begins: "\\", "\\\\", "\\\\C:", "\\x" */
static WCHAR *specroot203(WCHAR *path)
{
    WCHAR *r = NULL;
    if (volume203(path)) r = path + 48;
    else if (disk203(path)) r = path + 6;
    else if (drive203(path)) r = path + 2;
    if (r) return *r == '\\' ? r + 1 : r;
    r = path;
    if (*r == '\\') r++;
    if (r[0] && r[1] == '?') return r;
    if (*r == '\\') r++;
    if (r - path > 1 && drive203(r)) r += 2;
    if (*r == '\\' && r[1] && r[1] != '\\') r++;
    return r;
}
REXAPI BOOL WINAPI rex_PathRemoveFileSpecW(WCHAR *path)
{
    WCHAR *r, *p;
    if (!path || !*path) return FALSE;
    r = specroot203(path); p = rchr203(r);
    if (p && p != r) { if (p[-1] == '\\') p--; *p = 0; return TRUE; }
    if (!*r) return FALSE;
    *r = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_PathRemoveFileSpecA(char *path)
{
    char *r = path, *p = NULL, *q;
    if (!path || !*path) return FALSE;
    if (alpha203((WCHAR)(BYTE)path[0]) && path[1] == ':') { r += 2; if (*r == '\\') r++; }
    else {
        if (*r == '\\') r++;
        if (!(r[0] && r[1] == '?')) {
            if (*r == '\\') r++;
            if (r - path > 1 && alpha203((WCHAR)(BYTE)r[0]) && r[1] == ':') r += 2;
            if (*r == '\\' && r[1] && r[1] != '\\') r++;
        }
    }
    for (q = r; *q; q = CharNextA(q)) if (*q == '\\') p = q;
    if (p && p != r) { if (p[-1] == '\\') p--; *p = 0; return TRUE; }
    if (!*r) return FALSE;
    *r = 0;
    return TRUE;
}
