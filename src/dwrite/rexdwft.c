/*
 * rexdwft.c - RetroExtender DirectWrite (REXDW.DLL): FreeType's system interface
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Replaces FreeType's src/base/ftsystem.c.  dwrite hands FreeType fonts as
 * memory blocks only (FT_New_Memory_Face), so there is no file access here;
 * memory comes from the process heap.
 */
#include <windows.h>
#include <ft2build.h>
#include FT_CONFIG_CONFIG_H
#include <freetype/internal/ftdebug.h>
#include <freetype/internal/ftstream.h>
#include <freetype/ftsystem.h>
#include <freetype/fterrors.h>
#include <freetype/fttypes.h>

static void *rexdw_ft_alloc(FT_Memory memory, long size)
{
    (void)memory;
    return HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(size > 0 ? size : 1));
}

static void *rexdw_ft_realloc(FT_Memory memory, long cur_size, long new_size, void *block)
{
    (void)memory; (void)cur_size;
    if (!block) return HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(new_size > 0 ? new_size : 1));
    return HeapReAlloc(GetProcessHeap(), 0, block, (SIZE_T)(new_size > 0 ? new_size : 1));
}

static void rexdw_ft_free(FT_Memory memory, void *block)
{
    (void)memory;
    if (block) HeapFree(GetProcessHeap(), 0, block);
}

FT_BASE_DEF( FT_Error )
FT_Stream_Open( FT_Stream stream, const char *filepathname )
{
    (void)stream; (void)filepathname;
    return FT_Err_Cannot_Open_Resource;
}

FT_BASE_DEF( FT_Memory )
FT_New_Memory( void )
{
    FT_Memory memory = (FT_Memory)HeapAlloc(GetProcessHeap(), 0, sizeof *memory);
    if (memory) {
        memory->user    = NULL;
        memory->alloc   = rexdw_ft_alloc;
        memory->realloc = rexdw_ft_realloc;
        memory->free    = rexdw_ft_free;
    }
    return memory;
}

FT_BASE_DEF( void )
FT_Done_Memory( FT_Memory memory )
{
    if (memory) HeapFree(GetProcessHeap(), 0, memory);
}
