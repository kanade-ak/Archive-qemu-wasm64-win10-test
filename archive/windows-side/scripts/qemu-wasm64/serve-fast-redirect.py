#!/usr/bin/env python3
"""Local redirect helper for long QEMU wasm64 launch URLs."""

from __future__ import annotations

import argparse
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path


class RedirectHandler(BaseHTTPRequestHandler):
    launch_url = ""

    def do_GET(self) -> None:  # noqa: N802 - http.server API
        if self.path in {"/", "/fast"}:
            self.send_response(HTTPStatus.FOUND)
            self.send_header("Location", self.launch_url)
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            return

        body = b"not found\n"
        self.send_response(HTTPStatus.NOT_FOUND)
        self.send_header("Content-Type", "text/plain; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, format: str, *args: object) -> None:
        return


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--url-file", required=True)
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=9330)
    args = parser.parse_args()

    RedirectHandler.launch_url = Path(args.url_file).read_text(encoding="utf-8").strip()
    with ThreadingHTTPServer((args.host, args.port), RedirectHandler) as server:
        server.serve_forever()


if __name__ == "__main__":
    main()
