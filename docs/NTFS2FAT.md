# NTFS2FAT.EXE - TEST version

**by the Retro Driver Consortium (initial development: ages2001)**, GPL-2.0, source in `src/ntfs2fat`

Converts an NTFS volume to FAT32 or FAT16 on Windows NT 3.1 to XP. It needs nothing of RetroExtender.
It also takes the volumes of Windows NT 3.1 (NTFS 1.1), which a converter of today turned into an empty volume while reporting success.

    NTFS2FAT X: /LOOK               looks only, writes nothing
    NTFS2FAT X: D:\COPY             the whole conversion; D:\COPY is a new folder on another volume
    NTFS2FAT X: D:\COPY /COPYONLY   stops after the compared copy
    NTFS2FAT /RESUME D:\COPY        goes on after a power cut or an error
    /32 /16                         FAT32 or FAT16 (else FAT32 from Windows 2000 on, FAT16 before)
    /LOSE                           lets extra streams and OS/2 attributes go

## Steps

1. Look. Stops with a list: files of 4 GB and more, encrypted files, links, extra streams, names FAT cannot hold, files that cannot be read.
2. Copy all files out with Windows' own calls, under numbers; `LIST.TXT` says which is which, with the SHA-256 of each.
3. Read the copy back past the cache and compare.
4. Ask ("No" is the default), look whether anything has changed since, lock the volume, write it anew, read it back. The boot sector comes last.
5. Mount it and compare every file through Windows.
6. The copy stays until you delete it.

Up to the "Yes" nothing is written to the volume. After it a power cut leaves an unfinished volume: do not format it, use `/RESUME`.

Refused: the volume of Windows, of its boot files, of a paging file, of the copy, of the program; dynamic and GPT disks; sectors other than 512 bytes.
Lost in any case: permissions, owners, compression, hard links (each name becomes a file).

It stays a TEST version until power cuts in steps 4 and 5 have been passed on Windows NT 3.1, 3.51, 4.0 and XP.
A file that changes between the last look and the lock (a moment) would not be noticed: close all programs first.
