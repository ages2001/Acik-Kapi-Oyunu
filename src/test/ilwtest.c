/* ILW.EXE by the Retro Driver Consortium (initial development: ages2001) (src/test/ilwtest.c): image lists of every depth written to a stream (ImageList_Write) and read again */
#define COBJMACROS
#include <windows.h>
#include <ole2.h>
#include <commctrl.h>
#include <stdio.h>
typedef BOOL (WINAPI *PW)(HIMAGELIST,LPSTREAM); typedef HIMAGELIST (WINAPI *PR)(LPSTREAM);
int main(int c,char**v){ FILE *o=fopen(c>1?v[1]:"ILW.TXT","w"); static const UINT F[]={0,1,4,5,8,9,16,17,24,25,32,33,0xFE,0xFF}; int i,n; HMODULE m; PW w; PR r;
 InitCommonControls(); m=GetModuleHandleA("COMCTL32.DLL"); w=(PW)GetProcAddress(m,"ImageList_Write"); r=(PR)GetProcAddress(m,"ImageList_Read"); fprintf(o,"version %lx, comctl32 %p write %p\n",GetVersion(),(void*)m,(void*)w);
 for(n=0;n<=5;n+=5) for(i=0;i<sizeof F/sizeof F[0];i++){ HIMAGELIST l=ImageList_Create(16,16,F[i],n?4:0,4),l2; IStream *s=NULL; IMAGEINFO f; BITMAP b,k; BOOL q; DWORD e; LARGE_INTEGER z; int j;
  for(j=0;j<n;j++) ImageList_AddIcon(l,LoadIcon(NULL,IDI_ASTERISK));
  memset(&f,0,sizeof f); memset(&b,0,sizeof b); memset(&k,0,sizeof k); ImageList_GetImageInfo(l,0,&f); if(f.hbmImage) GetObjectA(f.hbmImage,sizeof b,&b); if(f.hbmMask) GetObjectA(f.hbmMask,sizeof k,&k);
  CreateStreamOnHGlobal(NULL,TRUE,&s); SetLastError(0); q=w(l,(LPSTREAM)s); e=GetLastError();
  fprintf(o,"flags %02x, %d images, picture %ldx%ldx%d, mask %ldx%ldx%d: write %d (error %lu)",F[i],n,b.bmWidth,b.bmHeight,b.bmBitsPixel,k.bmWidth,k.bmHeight,k.bmBitsPixel,q,q?0:e);
  z.LowPart=0; z.HighPart=0; IStream_Seek(s,z,STREAM_SEEK_SET,NULL); l2=q?r((LPSTREAM)s):NULL; fprintf(o," read %d with %d images\n",l2!=NULL,l2?ImageList_GetImageCount(l2):0); fflush(o); IStream_Release(s); if(l2) ImageList_Destroy(l2); ImageList_Destroy(l); }
 fclose(o); return 0; }
