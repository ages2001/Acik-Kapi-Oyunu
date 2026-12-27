/*
 * dlfcn.h - RetroExtender DirectWrite (REXDW): dlopen/dlsym over the statically linked FreeType
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#ifndef REXDW_DLFCN_H
#define REXDW_DLFCN_H
#define RTLD_NOW 2
void *rexdw_dlopen(const char *name, int mode);
void *rexdw_dlsym(void *handle, const char *symbol);
int   rexdw_dlclose(void *handle);
#define dlopen  rexdw_dlopen
#define dlsym   rexdw_dlsym
#define dlclose rexdw_dlclose
#endif
