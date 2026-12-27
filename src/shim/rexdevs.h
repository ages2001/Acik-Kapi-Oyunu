/*
 * rexdevs.h - REXSHIM: the devices of this computer, one view for every function that is asked about them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows 2000 and later keep a tree of the devices that are there.  Windows NT
 * 3.x / 4.0 have none, Windows 95 / 98 / ME one that knows no disk interfaces.
 * REXSHIM makes such a tree of what the system and its drivers do tell:
 *
 *   shimapi320.c   the tree itself: nodes, their texts, names of interfaces
 *   shimapi321.c   what is in it on Windows NT 3.x / 4.0: PCI functions (REXK.SYS),
 *                  disks, CD drives, floppy drives, volumes, the USB driver's devices
 *   shimapi322.c   what is in it on Windows 95 / 98 / ME (Configuration Manager)
 *   shimapi323.c   USB hubs and controllers as devices programs talk to
 *   shimapi102.c, shimapi230.c   SETUPAPI and CFGMGR32 on it
 *
 * Everything in it comes from the system, a driver or the device.  What none
 * of them tells is not in it.
 */
#ifndef REXDEVS_H
#define REXDEVS_H

/* what a node is */
enum { DV_OTHER, DV_PCI, DV_HUB, DV_USB, DV_DISK, DV_CDROM, DV_FLOPPY, DV_FTDISK, DV_VOLUME };
/* its texts; the lists are of the kind "a\0b\0\0" */
enum { DVT_ID, DVT_DESC, DVT_FRIENDLY, DVT_MFG, DVT_SERVICE, DVT_CLASS, DVT_LOCATION, DVT_ENUM, DVT_HW, DVT_COMPAT, DVT_DRIVER, DVT_DOS, DVT_NT, DVT_PRODUCT, DVT_PATHS, DVT_N };
#define DVT_ISLIST(t) ((t) == DVT_HW || (t) == DVT_COMPAT || (t) == DVT_PATHS)
typedef struct {
    int kind, parent;              /* parent: a node's number, -1 the root */
    DWORD stamp; int here;         /* the last look round that has seen it; there now */
    int num;                       /* disk, CD drive: its number; volume, floppy drive: 0 is A: ; hub, USB device: see use */
    int use, use2;                 /* USB: number in the driver's list, controller; PCI: bus << 8 | device << 3 | function */
    DWORD has;                     /* which of these are known */
    DWORD caps, address, busno, removal, cls32;                      /* cls32: a PCI function's class code */
    GUID cls;
    char *t[DVT_N];
} DVNODE;
#define DVH_CAPS 1
#define DVH_ADDRESS 2
#define DVH_BUSNO 4
#define DVH_REMOVAL 8

/* the tree (shimapi320.c).  Between dv_lock and dv_unlock. */
void dv_lock(void);                /* made at its first use */
void dv_unlock(void);
void dv_scan(void);                /* look round again: nodes come, go (here = 0) and keep their numbers */
void dv_fresh(DWORD ms);           /* the same when the last look is older than this (a program asks many questions one after the other) */
int dv_count(void);
DVNODE *dv_node(int i);            /* NULL: no such node, or it is gone */
DVNODE *dv_any(int i);             /* also one that is gone */
int dv_add(int kind, int parent, const char *id, int *isnew);         /* the node with this id is there; -1: no memory */
void dv_set(int i, int t, const char *s);                             /* NULL or "": it has none */
void dv_more(int i, int t, const char *s);                            /* one more entry of a list */
void dv_class(int i, DWORD first, const char *name);                  /* {first-E325-11CE-BFC1-08002BE10318}, and the others by number: DVC_ */
void dv_clean(char *d, const char *s, int n, int pad);                /* the form ids have: n characters of s, what is not allowed as '_'; pad: filled up with '_' */
DWORD dv_hash(const char *s);
int dv_find(const char *id);                                          /* -1: none */
int dv_ifget(int i, const GUID *g, char *path);                       /* the node's interface of the class: its path (300), 0: it has none */
int dv_ifof(const char *path, GUID *g);                               /* the node with this interface, -1 */
int dv_iftarget(const char *path, char *out);                         /* a path that is an interface's name: 1 = out is what the system can open (64), 2 = a hub or controller, 0 = no interface */
#define DVC_USB 0x36FC9E60UL
#define DVC_VOLUME 0x71A27CDDUL
#define DVC_HID 0x745A17A0UL

/* what a disk or CD drive says about itself (shimapi321.c, 322.c) */
typedef struct {
    int bus;                       /* STORAGE_BUS_TYPE: 0 not known, 1 SCSI, 2 ATAPI, 3 ATA, 7 USB, 8 RAID, 10 SAS, 11 SATA, 12 SD, 17 NVMe */
    int type;                      /* SCSI peripheral device type; 0 disk, 5 CD, -1 not known */
    int removable;                 /* the medium: 1, 0, -1 not known */
    int port, path, target, lun;   /* on a SCSI port; -1: on none */
    int ctl;                       /* the controller: a node's number, -1 not known */
    int slot;                      /* the USB driver's place for a disk, -1 */
    int empty;                     /* 1: a place without a disk */
    char vendor[12], product[44], rev[12], serial[64];                /* without blanks around them */
} DVFACT;
int dv_facts(HANDLE h, DVFACT *f);                                    /* 0: not a disk-like device */

/* the back ends */
void dvnt_scan(void);
void dv9x_scan(void);
int dvnt_pci(int bus, int dev, int fn);                               /* a PCI function's node, -1 */
int dv9x_pci(int bus, int dev, int fn);
int dv9x_bus(int disk);                                              /* its STORAGE_BUS_TYPE there, 0: not known */
int dv9x_fact(int disk, DVFACT *f);                                   /* \\.\PhysicalDriveN on Windows 9x: 1 = a disk whose USB driver has told what it is */

/* the USB driver's devices on Windows NT 3.x / 4.0 (shimapi323.c): what a driver has told, in one form for all of them */
#define DU_HC 16
#define DU_DEV 64
#define DU_SLOT 16
typedef struct { int type, bus, dev, fn, ports, on, ven, did, node, hub; } DUHC;                       /* type: 0 UHCI, 1 OHCI, 2 EHCI, 3 xHCI; node: of the controller, hub: of its root hub */
typedef struct {
    int on, hc, parent, port, speed, addr;                                                              /* parent: -1 = the root hub; speed: 0 low, 1 full, 2 high, 3 super */
    int ver, vid, pid, rev, cls, sub, prot, ishub, ports, power, nif, storage;
    char man[40], prod[56], serial[40];
    int node;
} DUDEV;
typedef struct { int on, dev, lun, uas, ready, wp; char vendor[12], product[20], rev[8]; int type; } DUSLOT;
typedef struct { int ok, scsiport, nhc, nslot; DWORD changes; DUHC hc[DU_HC]; DUDEV d[DU_DEV]; DUSLOT s[DU_SLOT]; } DUTREE;
DUTREE *du_tree(void);                                                /* as of the last look round; ok 0: no USB driver */
void du_scan(void);                                                   /* asks the driver, makes the nodes */
HANDLE du_open(int node, DWORD acc);                                  /* a hub or a controller as a program opens it */
const char *du_letters(int slot);                                     /* WINUSB on Windows 9x: the drive letters of a place for a disk */
void du_hasletters(int dev, const char *let);                          /* ... which the registry knows, not the driver */
int du_byname(const char *name);                                      /* ... and the device behind its entry in the registry, -1 */

/* systems with a SETUPAPI.DLL that knows no disks (Windows 98, ME, NT 4.0): shimapi327.c */
DWORD dv_dnbase(void);                                                /* what our numbers of devices begin with there; 0: they are the only ones */
#endif
