#!/bin/bash
# wshot.sh OUT.png SECONDS java-args... : a Java window under Wine, its picture after SECONDS, then closed
o=$1; n=$2; shift 2; case $o in /*) ;; *) o=$PWD/$o;; esac; cd /tmp/java/tc
J=${JAVAEXE:-'Z:\tmp\java\j8\zulu8.98.0.201-ca-jre8.0.514-win_i686\bin\java.exe'}
/tmp/java/wine.sh "$J" -Xmx100m -Djava.net.preferIPv4Stack=true "$@" > ${o%.png}.txt 2>&1 & p=$!
python3 -c "import time; time.sleep($n)"; import -display :85 -window root $o; kill $p; wait $p 2>/dev/null
