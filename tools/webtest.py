#!/usr/bin/env python3
# webtest.py - the little server for src/test/webtest.cpp and src/test/uwp/httpapp.cpp
# by the Retro Driver Consortium (initial development: ages2001)
#
#   python3 -I tools/webtest.py PORT      serves 127.0.0.1:PORT
#   python3 -I tools/webtest.py -         one connection on stdin / stdout (QEMU: guestfwd=tcp:10.0.2.100:80-cmd:...)
import sys, os
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
class H(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def log_message(self, *a): pass
    def out(self, body, typ='text/plain; charset=utf-8', code=200, more=()):
        self.send_response(code); self.send_header('Content-Type', typ); self.send_header('Content-Length', str(len(body)))
        for k, v in more: self.send_header(k, v)
        self.end_headers()
        if self.command != 'HEAD': self.wfile.write(body)
    def any(self):
        n = int(self.headers.get('Content-Length') or 0); body = self.rfile.read(n) if n else b''; p = self.path.split('?')[0]
        if p == '/hello': self.out('Merhaba D\u00fcnya, \u015f\u0131k g\u00fcn!'.encode(), more=[('X-Test', 'one'), ('X-Test', 'two')])
        elif p == '/iso': self.out('\u011eg\u0130\u0131\u015e\u015f'.encode('iso-8859-9'), 'text/html; charset=ISO-8859-9')
        elif p == '/echo': self.out(('%s %s\n' % (self.command, self.path)).encode() + b''.join(('%s: %s\n' % (k.lower(), v)).encode('latin-1') for k, v in self.headers.items()) + b'body: ' + body)
        elif p == '/redir': self.out(b'moved', code=302, more=[('Location', 'hello')])
        elif p == '/setcookie': self.out(b'set', more=[('Set-Cookie', 'k=v1; Path=/'), ('Set-Cookie', 'path2=yes; HttpOnly'), ('Set-Cookie', 'far=1; Domain=example.com'), ('Set-Cookie', 'old=1; Expires=Thu, 01 Jan 1998 00:00:00 GMT'), ('Set-Cookie', 'safe=1; Secure; Path=/x')])
        elif p == '/big':
            b = bytes((i * 7 + (i >> 8)) & 255 for i in range(300000)); self.send_response(200); self.send_header('Content-Type', 'application/octet-stream'); self.send_header('Transfer-Encoding', 'chunked'); self.end_headers()
            for i in range(0, len(b), 7001): q = b[i:i + 7001]; self.wfile.write(b'%X\r\n' % len(q) + q + b'\r\n')
            self.wfile.write(b'0\r\n\r\n')
        else: self.out(b'nothing here', code=404)
    do_GET = do_POST = do_PUT = do_DELETE = do_OPTIONS = do_HEAD = any
if sys.argv[1] == '-':
    class S(H):
        def __init__(self):
            self.rfile = os.fdopen(0, 'rb'); self.wfile = os.fdopen(1, 'wb', 0); self.client_address = ('guest', 0); self.server = None; self.close_connection = False
            while not self.close_connection: self.handle_one_request()
    S()
else: ThreadingHTTPServer(('127.0.0.1', int(sys.argv[1])), H).serve_forever()
