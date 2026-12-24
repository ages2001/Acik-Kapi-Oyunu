#include <windows.h>
#include <stdio.h>
#include "/home/claude/wt/uwp/src/common/rexsbcs.h"
int main(void){int i,k;for(i=0;rexsb_cp[i];i++){int f=0;for(k=0;k<128;k++){char c=(char)(128+k);WCHAR w=0;if(!IsValidCodePage(rexsb_cp[i]))continue;MultiByteToWideChar(rexsb_cp[i],0,&c,1,&w,1);if(rexsb_up[i][k]&&w!=rexsb_up[i][k]){printf("%s0x%02X: 0x%04X",f?", ":"",k+128,w);if(!f)printf("");f=1;}}if(f)printf("  <- %u\n",rexsb_cp[i]);}return 0;}
