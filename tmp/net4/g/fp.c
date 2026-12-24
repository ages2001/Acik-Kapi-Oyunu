#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
typedef uint32_t DWORD; typedef unsigned char BYTE; typedef uint16_t WORD;
#include "/home/claude/RetroExtender/src/shim/fewpic.h"
int main(int c,char**v){ int w,h,x,y; FILE*f=fopen(v[1],"rb"); fscanf(f,"P6 %d %d 255",&w,&h); fgetc(f); DWORD*p=malloc(w*h*4); for(x=0;x<w*h;x++){int r=fgetc(f),g=fgetc(f),b=fgetc(f);p[x]=r<<16|g<<8|b;}
 int bw=FP_BLOCKS(w),bh=FP_BLOCKS(h); BYTE*F=calloc(bw*bh,2); 
 for(y=0;y<bh;y++){FPSTAT*st=calloc(bw,sizeof*st);for(int k=y*16;k<y*16+16&&k<h;k++)fp_look(p+k*w,w,st);for(x=0;x<bw;x++)F[y*bw+x]=fp_kind(st+x); if(y%4==0)for(x=0;x<bw;x++){int n=0;for(int i=0;i<8;i++)n+=fp_bits(st[x].set[i]);printf("%d/%d ",n,st[x].flat*100/st[x].all);} if(y%4==0)puts("");}
 BYTE*G=malloc(bw*bh);memcpy(G,F,bw*bh);fp_spread(F,F+bw*bh,bw,bh); for(y=0;y<bh;y++){for(x=0;x<bw;x++)putchar(G[y*bw+x]&FP_SURE?'S':G[y*bw+x]&FP_MAYBE?'m':G[y*bw+x]&FP_EVEN?'e':'.');printf("   ");for(x=0;x<bw;x++)putchar(F[y*bw+x]&FP_PIC?'#':'-');puts("");}}
