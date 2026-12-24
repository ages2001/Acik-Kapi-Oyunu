#include <stdio.h>
#include "/home/claude/RetroExtender/src/shim/rexlocin.h"
#define NL (int)(sizeof LI_LCID / sizeof LI_LCID[0])
#define NT (int)(sizeof LI_TYPE / sizeof LI_TYPE[0])
int main(void){ int i,t; int ls[]={9,0x1f,0x409,12,7,4,0x7f}; int k; for(k=0;k<7;k++) for(i=0;i<NL;i++) if(LI_LCID[i]==ls[k]){ printf("%x:",ls[k]); for(t=0;t<NT;t++) if(LI_TYPE[t]>=0x5b&&LI_TYPE[t]<0x80){ unsigned v=LI_VAL[LI_VALOFS[t]+(t<LI_NSMALL?LI_B[t*NL+i]:LI_W[(t-LI_NSMALL)*NL+i])]; printf(" %x=%s",LI_TYPE[t],v==0xffff?"-":(const char*)LI_POOL+v);} printf("\n"); } return 0; }
