#define STANDALONE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "wine/test.h"
extern void func_dsound(void), func_ds3d(void), func_ds3d8(void), func_propset(void);
const struct test winetest_testlist[] = { { "dsound", func_dsound }, { "ds3d", func_ds3d }, { "ds3d8", func_ds3d8 }, { "propset", func_propset }, { 0, 0 } };
