#define STANDALONE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "wine/test.h"
extern void func_ddraw1(void), func_ddraw2(void), func_ddraw4(void), func_ddraw7(void), func_ddrawmodes(void), func_dsurface(void), func_refcount(void);
const struct test winetest_testlist[] = { { "ddraw1", func_ddraw1 }, { "ddraw2", func_ddraw2 }, { "ddraw4", func_ddraw4 }, { "ddraw7", func_ddraw7 }, { "ddrawmodes", func_ddrawmodes }, { "dsurface", func_dsurface }, { "refcount", func_refcount }, { 0, 0 } };
