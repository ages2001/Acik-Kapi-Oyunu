#!/bin/bash
# dlnew.sh : downloads of the new programs, official places only, one after the other; log in /tmp/apps/dl/new/log.txt
D=/tmp/apps/dl/new; L=$D/log.txt; : > $L
g() { # NAME FILE URL
  mkdir -p "$D/$1"; c=$(nice -n 10 curl -sS -g -L -m 900 --retry 2 -o "$D/$1/$2" -w '%{http_code} %{size_download} %{url_effective}' "$3" 2>&1 | tail -1)
  echo "$1/$2: $c" >> $L; }
g cdi index.html https://crystalmark.info/download/archive/CrystalDiskInfo/
g cdm CrystalDiskMark8_0_6.zip https://crystalmark.info/download/archive/CrystalDiskMark/CrystalDiskMark8_0_6.zip
g cdm3 CrystalDiskMark3_0_4.zip https://crystalmark.info/download/archive/CrystalDiskMark/CrystalDiskMark3_0_4.zip
g hwmon hwmonitor_1.68.zip https://www.cpuid.com/downloads/hwmonitor/hwmonitor_1.68.zip
g hdtune hdtune_255.exe https://www.hdtune.com/files/hdtune_255.exe
g hdtunepro HDTunePro_610_trial.exe https://www.hdtune.com/files/HDTunePro_610_trial.exe
g coretemp CoreTemp32.zip https://www.alcpu.com/CoreTemp/CoreTemp32.zip
g prime95 p95v3019b20.win32.zip https://download.mersenne.ca/gimps/v30/30.19/p95v3019b20.win32.zip
g cm2004 CrystalMark2004R7.zip https://crystalmark.info/download/archive/CrystalMark/CrystalMark2004R7.zip
g victoria Victoria537.zip https://hdd.by/Victoria/Victoria537.zip
g hddscan download.html https://hddscan.com/download.html
g speccy spsetup132.exe https://download.ccleaner.com/spsetup132.exe
g atto page.html https://www.atto.com/download/atto-disk-benchmark-windows/
g cb115 CINEBENCH_11.529.zip https://http.maxon.net/pub/cinebench/CINEBENCH_11.529.zip
g cb10 CB10_page.html https://www.maxon.net/en/downloads/cinebench-downloads
g sandra lite.html https://www.sisoftware.co.uk/download-lite/
g furmark page.html https://www.geeks3d.com/20250105/furmark-2-5-0-gpu-stress-test-and-graphics-benchmark-download/
g furmark v1.html https://geeks3d.com/20180123/furmark-1-20-0-gpu-stress-test-download/
g hwinfo page.html https://www.hwinfo.com/download/
g diskspd page.html https://www.microsoft.com/en-us/download/details.aspx?id=103774
echo done >> $L
