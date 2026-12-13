#!/usr/bin/env python3
"""Preview server for the CyberGuard showcase site (docs/).

Unlike plain `python -m http.server`, this one:
  * prints a heartbeat every 10s so the process never looks idle/asleep
  * answers /healthz with a plain 200 for proxy health checks
  * disables caching so a wake never serves a stale page
  * logs every request
"""
import os
import sys
import time
import threading
import http.server
import socketserver

PORT = 8080
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "docs")


class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=ROOT, **kwargs)

    def do_GET(self):
        if self.path.split("?")[0] == "/healthz":
            body = b"ok"
            self.send_response(200)
            self.send_header("Content-Type", "text/plain")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        super().do_GET()

    def end_headers(self):
        self.send_header("Cache-Control", "no-store, max-age=0")
        super().end_headers()

    def log_message(self, fmt, *args):
        sys.stdout.write("%s - %s\n" % (self.address_string(), fmt % args))
        sys.stdout.flush()


def heartbeat():
    while True:
        time.sleep(10)
        sys.stdout.write("heartbeat - docs/ served on 0.0.0.0:%d, %s\n"
                         % (PORT, time.strftime("%H:%M:%S")))
        sys.stdout.flush()


if __name__ == "__main__":
    threading.Thread(target=heartbeat, daemon=True).start()
    socketserver.ThreadingTCPServer.allow_reuse_address = True
    with http.server.ThreadingHTTPServer(("0.0.0.0", PORT), Handler) as httpd:
        print("serving %s at 0.0.0.0:%d" % (ROOT, PORT), flush=True)
        httpd.serve_forever()
