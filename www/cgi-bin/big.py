#!/usr/bin/env python3
"""Emits a large body in pieces to exercise chunked streaming."""

import sys

size = 2 * 1024 * 1024
out = sys.stdout.buffer
out.write(b"Content-Type: application/octet-stream\r\n")
out.write(b"X-Payload-Size: %d\r\n\r\n" % size)
chunk = b"x" * 8192
written = 0
while written < size:
    take = min(len(chunk), size - written)
    out.write(chunk[:take])
    written += take
out.flush()
