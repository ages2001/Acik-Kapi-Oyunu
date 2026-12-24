# the pages of Java 1.4.2's set-up up to the last Next
. /tmp/games/n/j.sh; export DDISK=e351.raw
$V q rclick 283 472; sleep 1; $V q rclick 614 543; sleep 5; $V q rclick 298 397; sleep 1; $V q rclick 614 543; sleep 8
$V q rclick 708 490; sleep 5; $V q type 'D:\Java\j2re1.4.2_19\'; sleep 1; $V q rclick 614 543; sleep 5
$V q rclick 614 543; sleep 7; $V shot /tmp/java/a2.png
[ -z "$1" ] || { $V q rclick 614 543; sleep $1; $V shot /tmp/java/a3.png; }
