#define STANDALONE
#include "windef.h"
#include "winbase.h"
#include "wine/test.h"
extern void func_richole(void);
const struct test winetest_testlist[]={{"richole",func_richole},{0,0}};
