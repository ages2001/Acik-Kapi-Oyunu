#!/bin/sh
R=/home/claude/86box/pk/root
PKG_CONFIG_LIBDIR=$R/mingw32/lib/pkgconfig PKG_CONFIG_SYSROOT_DIR=$R exec /usr/bin/pkg-config "$@"
