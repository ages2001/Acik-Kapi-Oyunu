/* rxshview.h - what Wine's shell view asks of a folder, answered by the folder itself (rxshview.c)
 * RetroExtender - a project of the Retro Driver Consortium; initial development by ages2001.  GNU GPL version 2. */
#include "shobjidl.h"
#include "shellfolder.h"
BOOL rxv_folder(IShellFolder *folder, const ITEMIDLIST *item);                      /* is it one to look into? */
BOOL rxv_browses(const ITEMIDLIST *at, const ITEMIDLIST *item);                    /* the same of an item in the folder at */
void rxv_filetype(IShellFolder *folder, const ITEMIDLIST *item, WCHAR *type);      /* its key in HKEY_CLASSES_ROOT, MAX_PATH letters */
HRESULT rxv_helper(IShellFolder *folder, ISFHelper **out);                         /* new folder, delete */
void rxv_dirsize(const WCHAR *path, WCHAR *out, UINT cap);                          /* what a folder holds, in words */
