#!/usr/bin/env python3
"""Echoes the request body, de-chunked by the server."""

import os
import sys

length = int(os.environ.get("CONTENT_LENGTH", "0"))
body = sys.stdin.buffer.read(length)

out = sys.stdout.buffer
out.write(b"Content-Type: application/octet-stream\r\n")
out.write(b"X-Body-Length: %d\r\n\r\n" % len(body))
out.write(body)
out.flush()
