#!/usr/bin/env python3
"""ty.py 'COMMAND' - Start > Run with slow, checked typing (round.py's)"""
import sys
src=open('/tmp/os/round.py').read(); exec(src[:src.index('for a in sys.argv[1:]:')])
print('started' if typed(sys.argv[1]) else 'NOT STARTED')
