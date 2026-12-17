#!/usr/bin/env bash
# mkexp_wc.sh - generate Open Watcom wlink EXPORT directives from exports.txt
# by ages2001
#
# Watcom decorates __stdcall as _name@N (shown by wdis). We map each clean
# Win32 export name to the decorated internal symbol so the DLL exports the
# exact names applications import.
#
# Usage: mkexp_wc.sh <exports.txt> <out.exp> <obj.obj...>
set -u
LIST="$1"; OUT="$2"; shift 2

# collect decorated symbols from every object via wdis
SYMS=""
for o in "$@"; do
    SYMS="$SYMS$(wdis "$o" 2>/dev/null | grep -oE '_[A-Za-z0-9_]+(@[0-9]+)?:' | tr -d ':')
"
done

: > "$OUT"
while read -r real internal rest; do
    case "$real" in ''|\#*) continue;; esac
    hit="$(printf '%s\n' $SYMS | grep -E "^_${internal}@[0-9]+$" | head -n1)"
    [ -z "$hit" ] && hit="$(printf '%s\n' $SYMS | grep -E "^_${internal}$" | head -n1)"
    if [ -z "$hit" ]; then
        echo "  WARN(wc): symbol for $internal not found" >&2
        continue
    fi
    case "${rest:-}" in
        @[0-9]*) ord="${rest%% *}"; printf "EXPORT '%s'.%s='%s'\n" "$real" "${ord#@}" "$hit" >> "$OUT";;
        *)       printf "EXPORT '%s'='%s'\n" "$real" "$hit" >> "$OUT";;
    esac
done < "$LIST"
