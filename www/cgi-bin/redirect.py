#!/usr/bin/env python3
"""CGI-driven redirect."""

print("Status: 302 Found")
print("Location: /")
print("Content-Type: text/plain")
print()
print("redirecting")
