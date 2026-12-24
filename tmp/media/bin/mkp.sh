#!/bin/bash
# mkp.sh DIR PATCHFILE : a and b under DIR -> the diff part of PATCHFILE (its text at the head stays)
set -e
D=$1; P=$2; T=$(mktemp)
sed '/^--- a\//,$d' "$P" > "$T"
(cd "$D" && diff -u a b | sed 's/^--- a\/\([^\t]*\).*/--- a\/\1/; s/^+++ b\/\([^\t]*\).*/+++ b\/\1/; /^diff -u/d; /^Only in/d') >> "$T" || true
cat "$T" > "$P"; unlink "$T"; grep -c '^@@' "$P"
