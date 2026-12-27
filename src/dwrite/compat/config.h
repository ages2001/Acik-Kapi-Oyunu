/*
 * config.h - RetroExtender DirectWrite (REXDW): build configuration for Wine's dwrite sources
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine builds dlls/dwrite/freetype.c into a separate Unix library and finds
 * FreeType with dlopen().  Here the same file is compiled into the PE and
 * FreeType is linked statically; compat/dlfcn.h answers dlopen/dlsym from a
 * table (src/dwrite/rexdw.c).
 */
#ifndef REXDW_CONFIG_H
#define REXDW_CONFIG_H
#define HAVE_FT2BUILD_H 1
#define SONAME_LIBFREETYPE "freetype"
#endif
