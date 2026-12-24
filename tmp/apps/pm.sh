#!/bin/bash
# pm.sh : after an installer: minimize the group Program Manager shows so that "Main" is in front again (the boot check knows that picture)
source /tmp/apps/env.sh; $V q rclick 420 256 wait 1 key ctrl-f4 >/dev/null; $V settle 2 20 >/dev/null
