#!/bin/bash
# Wine with our DirectShow in my own prefix
exec env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/media/wpfx WINEARCH=win32 DISPLAY=:88 WINEDEBUG=${WD:--all} REX_TRACE=${RT:-} REX_WINETRACE=${RWT:-} WINEDLLOVERRIDES="quartz,devenum,msdmo,qedit,qcap,qasf,amstream,wmvcore,rexmedia,msvfw32,avifil32,msacm32,mciqtz32,mfplat,mf,mfreadwrite,rtworkq,rexmf,mp3dmod=n;mscoree,mshtml=" nice -n 10 /usr/lib/wine/wine "$@"
