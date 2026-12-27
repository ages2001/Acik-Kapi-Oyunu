/*
 * msi_ids.c - the class ids of Windows Installer (msiserver.idl): Wine's
 *             build writes them into a library of its own
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <objbase.h>
#include <initguid.h>
#include "msiserver.h"
