#!/bin/bash
# mkall.sh : builds every binary of the release into bin/NT and bin/2KXP32.
set -e
cd "$(dirname "$0")/.."
for f in NT 2KXP32; do mkdir -p bin/$f; tools/mkapps.sh bin/$f $f; done
tools/mkdrv.sh bin/NT/PSE36NT.SYS NT
tools/mkdrv.sh bin/2KXP32/PSE36NT.SYS 2KXP32
