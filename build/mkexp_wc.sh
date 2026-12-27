#!/usr/bin/env bash
# mkexp_wc.sh - Open Watcom wlink EXPORT directives from exports.txt (see mkexp.py)
# by the Retro Driver Consortium (initial development: ages2001)
# Usage: mkexp_wc.sh <exports.txt> <out.exp> <obj.obj...>
exec python3 -I "$(dirname "$0")/mkexp.py" wc "$@"
