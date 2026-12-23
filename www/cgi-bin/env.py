#!/usr/bin/env python3
"""Prints the CGI environment, for manual inspection."""

import os

print("Content-Type: text/plain")
print()
for name in sorted(os.environ):
    if name.startswith(("HTTP_", "SERVER_", "REQUEST_", "QUERY_", "SCRIPT_",
                        "PATH_", "DOCUMENT_", "CONTENT_", "GATEWAY_",
                        "REMOTE_", "REDIRECT_")):
        print("%s=%s" % (name, os.environ[name]))
