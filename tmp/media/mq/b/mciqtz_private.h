/*
 * DirectShow MCI Driver
 *
 * Copyright 2009 Christian Costa
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#ifndef __WINE_PRIVATE_MCIQTZ_H
#define __WINE_PRIVATE_MCIQTZ_H

#define COBJMACROS

#include "dshow.h"

#define MCIQTZ_SIGNALS 8

typedef struct {
    MCIDEVICEID    wDevID;
    BOOL           avi;                 /* opened as "avivideo": positions are pictures until the program says otherwise */
    BOOL           opened;              /* there is a file */
    BOOL           uninit;
    WCHAR         *file;
    IGraphBuilder* pgraph;
    IMediaControl* pmctrl;
    IMediaSeeking* seek;
    IMediaEvent*   mevent;
    IVideoWindow*  vidwin;
    IBasicVideo*   vidbasic;
    IBasicAudio*   audio;
    DWORD          time_format;
    DWORD          mode;                /* MCI_MODE_STOP, _PLAY, _PAUSE */
    DWORD          mci_flags;           /* of the last MCI_PLAY */
    BOOL           fullscreen;
    BOOL           shown;               /* the picture of pos is in the window */
    LONG           width, height;       /* of the picture, 0: sound only */
    REFERENCE_TIME frame;               /* time of one picture */
    REFERENCE_TIME length;
    REFERENCE_TIME pos;                 /* while stopped */
    REFERENCE_TIME segment;             /* where the graph's stream time begins */
    REFERENCE_TIME seek_start;
    REFERENCE_TIME seek_stop;
    BOOL           sound_off, video_off, exact;
    BOOL           side_off[2];
    DWORD          volume[2];           /* left, right: 0 - 1000 */
    DWORD          speed;               /* 1000: as it was made */
    RECT           dest;                /* the picture's place in the window */
    UINT           command_table;
    HWND           parent;              /* the window the film is in */
    HWND           window;              /* the driver's own one */
    MCIDEVICEID    notify_devid;
    HANDLE         callback;
    HANDLE         thread;
    HANDLE         stop_event;
    HANDLE         lock;                /* a mutex: whoever waits for it goes on answering messages */
    struct { HWND wnd; DWORD at, every, user; BOOL on, position; REFERENCE_TIME next; } sig[MCIQTZ_SIGNALS];
} WINE_MCIQTZ;

#endif  /* __WINE_PRIVATE_MCIQTZ_H */
