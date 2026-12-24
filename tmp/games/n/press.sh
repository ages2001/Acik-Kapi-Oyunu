#!/bin/bash
# press.sh KEY TIMES EVERY PREFIX : a key again and again, a picture after each
source /tmp/games/n/g.sh; for i in $(seq 1 $2); do $Q hmp "sendkey $1 400" >/dev/null; sleep $3; $Q shot $4$i.png >/dev/null; done
