#!/bin/bash
# cabhash.sh : sizes and md5 of every file in the cabinets of D:\O12 -> /tmp/office/cabhash.pkl
source /home/claude/out/office/env.sh; IMG="$VM/d351.raw@@$((63*512))"; T=/tmp/office/cabx; mkdir -p $T; : > $T/list.txt
for c in $(mdir -/ -b -i "$IMG" ::/O12 2>/dev/null | grep -i "\.cab$"); do
  rm -rf $T/x $T/c.cab; mkdir $T/x; mcopy -n -i "$IMG" "$c" $T/c.cab && nice -n 5 cabextract -q -d $T/x $T/c.cab 2>&1 | tail -2; rm -f $T/c.cab
  (cd $T/x && find . -type f -printf "%s %p\n" | while read s p; do echo "$s $(md5sum "$p" | cut -c1-32) $c$p"; done) >> $T/list.txt; echo "$c $(wc -l < $T/list.txt)"
done
rm -rf $T/x
python3 - <<'P'
import pickle; H={}
for l in open('/tmp/office/cabx/list.txt',errors='replace'):
    s,h,_=l.split(' ',2); H.setdefault(int(s),set()).add(h)
pickle.dump(H,open('/tmp/office/cabhash.pkl','wb')); print(sum(len(v) for v in H.values()),'files')
P
