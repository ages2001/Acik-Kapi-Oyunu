#!/usr/bin/env bash
# mkdef.sh - a .def file from exports.txt and the compiled objects (see mkexp.py)
# by the Retro Driver Consortium (initial development: ages2001)
# Usage: mkdef.sh <nm-tool> <exports.txt> <dll-name> <out.def> <obj...>
exec python3 -I "$(dirname "$0")/mkexp.py" def "$@"
