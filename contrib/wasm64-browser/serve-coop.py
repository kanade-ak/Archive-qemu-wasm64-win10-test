#!/usr/bin/env python3
"""Serve a browser pack with COOP/COEP headers for wasm64 smoke tests."""

from __future__ import annotations

import argparse
import http.server
import os
import socketserver
from http import HTTPStatus


class Handler(http.server.SimpleHTTPRequestHandler):
    _range: tuple[int, int] | None = None

    def log_request(self, code="-", size="-") -> None:  # noqa: ANN001
        range_header = self.headers.get("Range")
        if not range_header:
            super().log_request(code, size)
            return

        resolved = "-" if self._range is None else f"{self._range[0]}-{self._range[1]}"
        self.log_message(
            '"%s" %s %s Range:%s Resolved:%s',
            self.requestline,
            str(code),
            str(size),
            range_header,
            resolved,
        )

    def end_headers(self) -> None:
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        self.send_header("Cross-Origin-Resource-Policy", "cross-origin")
        self.send_header("Accept-Ranges", "bytes")
        if self.path.split("?", 1)[0].endswith((".html", ".js", ".wasm", ".data")):
            self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def send_head(self):  # noqa: ANN201 - matches SimpleHTTPRequestHandler API
        self._range = None
        path = self.translate_path(self.path)
        if os.path.isdir(path):
            return super().send_head()

        try:
            file = open(path, "rb")
        except OSError:
            self.send_error(HTTPStatus.NOT_FOUND, "File not found")
            return None

        size = os.fstat(file.fileno()).st_size
        ctype = self.guess_type(path)
        range_header = self.headers.get("Range")

        if range_header:
            parsed = self._parse_range(range_header, size)
            if parsed is None:
                file.close()
                self.send_response(HTTPStatus.REQUESTED_RANGE_NOT_SATISFIABLE)
                self.send_header("Content-Range", f"bytes */{size}")
                self.send_header("Content-Length", "0")
                self.end_headers()
                return None

            start, end = parsed
            self._range = (start, end)
            file.seek(start)
            self.send_response(HTTPStatus.PARTIAL_CONTENT)
            self.send_header("Content-type", ctype)
            self.send_header("Content-Range", f"bytes {start}-{end}/{size}")
            self.send_header("Content-Length", str(end - start + 1))
            self.send_header("Last-Modified", self.date_time_string(os.path.getmtime(path)))
            self.end_headers()
            return file

        self.send_response(HTTPStatus.OK)
        self.send_header("Content-type", ctype)
        self.send_header("Content-Length", str(size))
        self.send_header("Last-Modified", self.date_time_string(os.path.getmtime(path)))
        self.end_headers()
        return file

    @staticmethod
    def _parse_range(header: str, size: int) -> tuple[int, int] | None:
        unit, sep, spec = header.partition("=")
        if sep != "=" or unit.strip().lower() != "bytes" or "," in spec:
            return None

        start_text, dash, end_text = spec.strip().partition("-")
        if dash != "-":
            return None

        try:
            if start_text:
                start = int(start_text)
                end = int(end_text) if end_text else size - 1
            else:
                suffix = int(end_text)
                if suffix <= 0:
                    return None
                start = max(size - suffix, 0)
                end = size - 1
        except ValueError:
            return None

        if start < 0 or end < start or start >= size:
            return None
        return start, min(end, size - 1)

    def copyfile(self, source, outputfile) -> None:  # noqa: ANN001
        if self._range is None:
            super().copyfile(source, outputfile)
            return

        start, end = self._range
        remaining = end - start + 1
        while remaining > 0:
            chunk = source.read(min(1024 * 1024, remaining))
            if not chunk:
                break
            outputfile.write(chunk)
            remaining -= len(chunk)


class Server(socketserver.ThreadingMixIn, socketserver.TCPServer):
    allow_reuse_address = True
    daemon_threads = True


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--directory", required=True)
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, required=True)
    args = parser.parse_args()

    os.chdir(args.directory)
    with Server((args.host, args.port), Handler) as httpd:
        httpd.serve_forever()


if __name__ == "__main__":
    main()
