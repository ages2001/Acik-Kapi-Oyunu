libmad 0.15.1b - MPEG audio decoder library
===========================================
Copyright (C) 2000-2004 Underbit Technologies, Inc.
GNU General Public License, version 2 or later (COPYRIGHT.TXT; the text of the
license is in the LICENSE file of RetroExtender).

RetroExtender uses it in REXSHIM.DLL for MPEG audio layer 3 in the Audio
Compression Manager (src/shim/shimapi121.c, src/shim/shimapi54.c).

Where it comes from: libmad_0.15.1b.orig.tar.gz of the Ubuntu archive
(pool/universe/libm/libmad), SHA-256
bbfac3ed6bfbc2823d3775ebb931087371e142bb0e9bb1bee51a76a6e0078690,
with two of Debian's patches:
  md_size.diff         the room for the main data of a frame (CVE-2017-8372, -8373)
  length-check.patch   no reads behind the end of a frame (CVE-2017-8374, 2018-7263)
Not taken: decoder.c, version.c, the assembler files, the build files.

Changed for RetroExtender (all marked there):
  fixed.h    a fixed point multiplication FPM_REX: the functions come from
             shimapi121.c, sums of products are exact 64 bit numbers
  layer3.c   the requantization table is computed at the first use instead of
             8207 lines of rq_table.dat; all values are the same as in that
             file (compared when this was written)
