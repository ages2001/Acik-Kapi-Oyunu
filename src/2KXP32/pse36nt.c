/*
 * PSE36NT - Windows 2000 / XP (32-bit) build of the NT kernel driver.
 *
 * Copyright (C) 2026 Retro Driver Consortium
 * Initial development by ages2001
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * The driver is the same source as the NT 3.1 - 4.0 one (../NT/pse36nt.c); this build is
 * linked as a 5.0 image (tools/mkdrv.sh 2KXP32) and carries its own version resource. On
 * 2000 / XP the memory map comes from the E820 table that NTDETECT.COM stores in the
 * registry, and the driver refuses to start under the PAE kernel (CR4.PAE set).
 */
#define P36_2KXP 1
#include "../NT/pse36nt.c"
