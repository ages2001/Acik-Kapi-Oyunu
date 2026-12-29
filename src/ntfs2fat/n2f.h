/*
 * n2f.h - NTFS2FAT: an NTFS volume becomes a FAT volume, with a verified copy of all files in between
 * by the Retro Driver Consortium (initial development: ages2001).  GPL-2.0
 */
#ifndef N2F_H
#define N2F_H
#include <windows.h>
typedef unsigned __int64 U64;
/* a file or folder; entry 0 is the root.  The children of a folder lie one after the other (first, count) */
typedef struct {
    DWORD parent, name, first, count;                 /* name: place in the names, in letters */
    DWORD size, attr; FILETIME cr, ac, wr;
    BYTE sn[11], lfn, sha[32];                        /* the short name as FAT holds it; lfn: entries of the long name, 0 = none needed */
    DWORD clu, nclu, no;                              /* first cluster, how many, number of the copy (0: an empty file, or a folder) */
} ENT;
typedef struct { ENT *e; WCHAR *nm; DWORD n, nn; } LST;
/* the FAT volume to be made; all in sectors of 512 bytes */
typedef struct { DWORD type, spc, rsv, nroot, fatsz, data, nclu, total, used, hidden, serial; WORD spt, heads; BYTE label[11], ptype; } LAY;
/* what is known after a power cut: two places in STATE.N2F, written in turn */
typedef struct {
    char magic[8]; DWORD seq, stage, drive, flags; BYTE id[16], listsha[32]; DWORD ntserial, oldtype; U64 start, length; LAY l; DWORD sum;
} STATE;
#define ST_COPYING 1
#define ST_COPIED  2                                  /* every file of the copy was read back and is right */
#define ST_WRITING 3                                  /* the volume is no NTFS any more, or may be none */
#define ST_WRITTEN 4                                  /* the FAT volume is complete on the disk */
#define ST_DONE    5
extern char g_copy[MAX_PATH]; extern BYTE *g_io; extern volatile LONG g_break;
#define IOSZ 65536UL
void say(const char *f, ...); void progress(const char *what, U64 at, U64 all);
void copyname(DWORD no, char *b);
int  fat_layout(LAY *l, const LST *a, DWORD total, int type, char *why);         /* 1: it fits */
int  fat_names(LST *a, char *why);                    /* short names and the entries of the long ones */
int  fat_stream(HANDLE v, const LAY *l, LST *a, int check);                      /* everything but the boot sector; 1: done / the same on the disk */
void fat_boot(const LAY *l, BYTE *s);
#endif
