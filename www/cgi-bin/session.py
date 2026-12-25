#!/usr/bin/env python3
"""Cookie-backed session demo.

The browser gets a `sid` cookie; the visit counter lives in a small file under
a private temporary directory. The server only has to forward `Cookie` to the script
and `Set-Cookie` back, which the CGI environment already does.
"""

import html
import os
import re
import secrets
import tempfile
import time

STORE = os.path.join(tempfile.gettempdir(), "webserv-sessions-%d" % os.getuid())


def cookie_value(header, name):
    for part in header.split(";"):
        key, _, value = part.strip().partition("=")
        if key == name and value:
            return value
    return ""


def session_file(sid):
    return os.path.join(STORE, sid + ".txt")


def load(sid):
    try:
        with open(session_file(sid), "r", encoding="ascii") as handle:
            fields = handle.read().split()
            return int(fields[0]) if fields else 0
    except (OSError, ValueError):
        return 0


def save(sid, visits):
    os.makedirs(STORE, mode=0o700, exist_ok=True)
    with open(session_file(sid), "w", encoding="ascii") as handle:
        handle.write("%d %d\n" % (visits, int(time.time())))


cookie = os.environ.get("HTTP_COOKIE", "")
sid = cookie_value(cookie, "sid")
fresh = not bool(re.fullmatch(r"[A-Za-z0-9_-]{16,64}", sid or ""))
if fresh:
    sid = secrets.token_urlsafe(24)
    visits = 0
else:
    visits = load(sid)

query = os.environ.get("QUERY_STRING", "")
if "reset=1" in query:
    visits = 0
    fresh = True
visits += 1
save(sid, visits)

print("Content-Type: text/html; charset=utf-8")
print("Set-Cookie: sid=%s; Path=/; HttpOnly; SameSite=Lax" % sid)
print()
print("<!DOCTYPE html>")
print("<html><head><meta charset=\"utf-8\"><title>session</title>")
print("<link rel=\"stylesheet\" href=\"/style.css\"></head><body>")
print("<h1>Session demo</h1>")
print("<p>Session <code>%s</code>%s.</p>"
      % (html.escape(sid), " (new)" if fresh else ""))
print("<p>Visits in this session: <strong>%d</strong></p>" % visits)
print("<p><a href=\"/cgi-bin/session.py\">refresh</a> | "
      "<a href=\"/cgi-bin/session.py?reset=1\">reset</a> | "
      "<a href=\"/\">home</a></p>")
print("</body></html>")
