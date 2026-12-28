#!/bin/bash
# packs idle VM disks (made here), one after the other; the original goes after the packed one was tested. unpack: zstd -d --sparse --rm FILE.zst
cd /home/claude/vm
for f in V/d351.raw games/w31.raw java/w31.raw uwp/d351.raw M/w31.raw java/e351.raw uwp/w31.raw N/d351.raw games/d351.raw N/w31.raw V/w31.raw java/d351.raw office/d351.raw office/c4.raw; do
  [ -f "$f" ] || continue
  fuser "$f" >/dev/null 2>&1 && { echo "in use $f"; continue; }
  nice -n 15 zstd -q -3 -T1 "$f" -o "$f.zst" && zstd -q -t "$f.zst" && touch -r "$f" "$f.zst" && rm "$f" && echo "packed $f $(du -k "$f.zst" | cut -f1) KB" || { echo "failed $f"; rm -f "$f.zst"; }
done
echo done
