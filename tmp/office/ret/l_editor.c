#define STANDALONE
#include "windef.h"
#include "winbase.h"
#include "wine/test.h"
extern void func_editor(void);
const struct test winetest_testlist[]={{"editor",func_editor},{0,0}};
