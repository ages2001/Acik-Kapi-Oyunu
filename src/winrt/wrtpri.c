/*
 * wrtpri.c - RetroExtender's Windows Runtime: resources.pri, the texts and pictures of a package
 * by ages2001
 */
#include "wrt.h"
HS wrt_resource(const char *dir, const char *name, const char *map) { (void)dir; (void)name; (void)map; wrt_once("resources.pri is not read yet:", name); return NULL; }
