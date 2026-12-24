#!/bin/bash
# dikeys.sh : the same small piece of typing and mouse moving for one part of DITEST in the guest (window at 40,40, 460 x 200)
source /tmp/games/bin/v.sh
q() { $V q hmp "$1" >/dev/null; python3 -c "import time; time.sleep($2)"; }
$V q rclick 250 150 >/dev/null; python3 -c "import time; time.sleep(0.5)"
q "sendkey a 150" 0.5; q "sendkey shift-b 200" 0.6; q "sendkey right 150" 0.5; q "sendkey kp_4 150" 0.5; q "sendkey ctrl_r 150" 0.5; q "sendkey ret 150" 0.5; q "sendkey kp_enter 150" 0.5
q "mouse_move 20 0" 0.3; q "mouse_move 0 10" 0.3; q "mouse_move -10 -5" 0.3; q "mouse_button 1" 0.3; q "mouse_button 0" 0.3; q "mouse_button 4" 0.3; q "mouse_button 0" 0.4
q "sendkey esc 200" 1.5
