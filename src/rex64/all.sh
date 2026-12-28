#!/bin/bash
# all.sh: everything of REX64 (build64.sh, then the C runtime DLLs)    by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
S="$(cd "$(dirname "$0")" && pwd)"; bash "$S/build64.sh" 2>&1 | grep -E "error|undefined|not in any" && exit 1; bash "$S/../../tools/mkcrt64.sh" "$S/../../bin/x86/SYSTEM64" 2>&1 | grep -E "rror|undefined|cannot" && exit 1; echo built
