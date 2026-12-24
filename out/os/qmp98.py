#!/usr/bin/env python3
"""qmp.py SOCK cmd...   shot FILE.png | hmp "text" | quit | key k1 k2... | type "text" | click X Y | wait N"""
import socket, json, sys, time, os
def conn(p):
    s = socket.socket(socket.AF_UNIX); s.connect(p); f = s.makefile('rw')
    f.readline(); f.write('{"execute":"qmp_capabilities"}\n'); f.flush(); f.readline(); return f
def cmd(f, ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
KEYS = {' ': 'spc', '.': 'dot', ',': 'comma', '-': 'minus', '/': 'slash', '\\': 'backslash', ':': 'shift-semicolon',
        ';': 'semicolon', '=': 'equal', '\n': 'ret', '_': 'shift-minus', '"': 'shift-apostrophe', "'": 'apostrophe',
        '*': 'shift-8', '(': 'shift-9', ')': 'shift-0', '%': 'shift-5', '&': 'shift-7', '!': 'shift-1', '>': 'shift-dot',
        '<': 'shift-comma', '?': 'shift-slash', '+': 'shift-equal', '@': 'shift-2', '#': 'shift-3', '$': 'shift-4',
        '[': 'bracket_left', ']': 'bracket_right', '~': 'shift-grave_accent', '|': 'shift-backslash', '{': 'shift-bracket_left', '}': 'shift-bracket_right', '^': 'shift-6'}
def sendkey(f, k):
    cmd(f, "human-monitor-command", **{"command-line": "sendkey " + k}); time.sleep(0.06)
def main():
    f = conn(sys.argv[1]); a = sys.argv[2:]; i = 0
    while i < len(a):
        c = a[i]
        if c == 'shot':
            ppm = a[i+1] + '.ppm'; cmd(f, "screendump", filename=ppm)
            from PIL import Image
            im = Image.open(ppm); im.save(a[i+1]); os.unlink(ppm); print(im.size); i += 2
        elif c == 'hmp': print(cmd(f, "human-monitor-command", **{"command-line": a[i+1]}).get('return', '')); i += 2
        elif c == 'quit':
            try: cmd(f, "quit")
            except Exception: pass
            i += 1
        elif c == 'key':
            i += 1
            while i < len(a) and a[i] not in ('shot', 'hmp', 'quit', 'type', 'click', 'wait', 'dclick', 'move', 'rclick', 'rdclick', 'rmove', 'rdrag'): sendkey(f, a[i]); i += 1
        elif c == 'type':
            for ch in a[i+1]:
                if ch in KEYS: k = KEYS[ch]
                elif ch.isupper(): k = 'shift-' + ch.lower()
                else: k = ch
                sendkey(f, k)
            i += 2
        elif c in ('click', 'dclick', 'move'):
            x, y = int(a[i+1]), int(a[i+2]); w, h = (int(v) for v in os.environ.get('SCR', '1024x768').split('x'))
            ev = [{"type": "abs", "data": {"axis": "x", "value": x * 32767 // w}}, {"type": "abs", "data": {"axis": "y", "value": y * 32767 // h}}]
            cmd(f, "input-send-event", events=ev); time.sleep(0.15)
            for n in range({'click': 1, 'dclick': 2, 'move': 0}[c]):
                cmd(f, "input-send-event", events=[{"type": "btn", "data": {"down": True, "button": "left"}}]); time.sleep(0.05)
                cmd(f, "input-send-event", events=[{"type": "btn", "data": {"down": False, "button": "left"}}]); time.sleep(0.08)
            i += 3
        elif c in ('rclick', 'rdclick', 'rmove'):   # PS/2 (relative) pointer: home to 0,0, then walk in small steps
            x, y = int(a[i+1]), int(a[i+2])
            def rel(dx, dy):
                cmd(f, "input-send-event", events=[{"type": "rel", "data": {"axis": "x", "value": dx}}, {"type": "rel", "data": {"axis": "y", "value": dy}}]); time.sleep(0.02)
            for n in range(40): rel(-100, -100)
            time.sleep(0.2)
            cx = cy = 0
            while cx < x or cy < y:
                dx = min(2, x - cx); dy = min(2, y - cy); rel(dx, dy); time.sleep(0.015); cx += dx; cy += dy
            time.sleep(0.2)
            for n in range({'rclick': 1, 'rdclick': 2, 'rmove': 0}[c]):
                cmd(f, "input-send-event", events=[{"type": "btn", "data": {"down": True, "button": "left"}}]); time.sleep(0.05)
                cmd(f, "input-send-event", events=[{"type": "btn", "data": {"down": False, "button": "left"}}]); time.sleep(0.08)
            i += 3
        elif c == 'rdrag':   # rdrag x1 y1 x2 y2: relative pointer, left button held from (x1,y1) to (x2,y2)
            x1, y1, x2, y2 = (int(v) for v in a[i+1:i+5])
            def rel2(dx, dy):
                cmd(f, "input-send-event", events=[{"type": "rel", "data": {"axis": "x", "value": dx}}, {"type": "rel", "data": {"axis": "y", "value": dy}}]); time.sleep(0.02)
            for n in range(40): rel2(-100, -100)
            time.sleep(0.2)
            cx = cy = 0
            while cx < x1 or cy < y1:
                dx = min(4, x1 - cx); dy = min(4, y1 - cy); rel2(dx, dy); cx += dx; cy += dy
            time.sleep(0.3)
            cmd(f, "input-send-event", events=[{"type": "btn", "data": {"down": True, "button": "left"}}]); time.sleep(0.3)
            while cx != x2 or cy != y2:
                dx = max(-4, min(4, x2 - cx)); dy = max(-4, min(4, y2 - cy)); rel2(dx, dy); cx += dx; cy += dy
                time.sleep(0.01)
            time.sleep(0.4)
            cmd(f, "input-send-event", events=[{"type": "btn", "data": {"down": False, "button": "left"}}]); time.sleep(0.2)
            i += 5
        elif c == 'wait': time.sleep(float(a[i+1])); i += 2
        else: sys.exit('unknown ' + c)
main()
