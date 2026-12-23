#!/usr/bin/env python3
"""Minimal CGI script: proves the environment and the query string arrive."""

import os
import sys

method = os.environ.get("REQUEST_METHOD", "")
query = os.environ.get("QUERY_STRING", "")
length = os.environ.get("CONTENT_LENGTH", "0")
body = sys.stdin.read(int(length)) if length.isdigit() else ""

print("Content-Type: text/plain")
print("X-Cgi-Method: " + method)
print()
print("hello from cgi")
print("method=" + method)
print("query=" + query)
print("body=" + body)
