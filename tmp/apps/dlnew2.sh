#!/bin/bash
D=/tmp/apps/dl/new; L=$D/log.txt
g() { mkdir -p "$D/$1"; c=$(nice -n 10 curl -sS -g -L -m 900 --retry 2 -o "$D/$1/$2" -w '%{http_code} %{size_download} %{url_effective}' "$3" 2>&1 | tail -1); echo "$1/$2: $c" >> $L; }
g cdi CrystalDiskInfo8_17_14.zip https://crystalmark.info/download/archive/CrystalDiskInfo/CrystalDiskInfo8_17_14.zip
g hwmon hwmonitor_1.68.zip https://download.cpuid.com/hwmonitor/hwmonitor_1.68.zip
g hddscan HDDScan.zip https://hddscan.com/download/HDDScan.zip
g asssd page.html https://www.alex-is.de/PHP/fusion/downloads.php
echo done2 >> $L
