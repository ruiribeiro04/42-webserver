#!/usr/bin/env python3
"""Sleeps well past the CGI timeout; the server must kill it and answer 504."""

import time

print("Content-Type: text/plain")
print()
time.sleep(30)
print("too late")
