#define STANDALONE
#include "windef.h"
#include "winbase.h"
#include "wine/test.h"
extern void func_txtsrv(void);
const struct test winetest_testlist[]={{"txtsrv",func_txtsrv},{0,0}};
