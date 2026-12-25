#!/usr/bin/env python3
"""Black-box tests: start the real server and talk to it through TCP sockets.

    python3 tests/integration.py ./webserv              run everything
    python3 tests/integration.py ./webserv cgi          only names with "cgi"
    python3 tests/integration.py ./webserv --valgrind   run under valgrind

Every function whose name starts with test_ is one test. Results:

    PASS  the server did what the test expects
    FAIL  it did not: a defect in the server
    SKIP  an optional program is missing, so nothing was tested
    ENV   this machine does not allow the check: nothing is known
"""

import os
import shutil
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

BIG_SIZE = 50 * 1024 * 1024
PYTHON = os.path.realpath(sys.executable)
PHP = shutil.which("php-cgi")
PERL = shutil.which("perl")

CONFIG = """
server {
    listen 127.0.0.1:%(port)d;
    root %(root)s;
    client_max_body_size 200m;
    error_page 400 /errors/400.html;
    error_page 404 /errors/404.html;
    cgi_path .py %(python)s;
    cgi_path .broken /nonexistent/interpreter;
    %(php)s
    %(perl)s
    location /getonly { allow_methods GET; }
    location /listing { autoindex on; }
    location /upload { allow_methods POST; upload_store %(root)s/uploads; }
    location /uploads { upload_store %(root)s/uploads; }
    location /kapouet { root %(root)s/listing; }
    location /old { return 301 /sub/; }
}
server {
    listen 127.0.0.1:%(port2)d;
    root %(root)s/sub;
    client_max_body_size 4;
    location /up { upload_store %(root)s/uploads; }
}
"""

SCRIPTS = {
    "hello.py": """
import os
print('Content-Type: text/plain')
print()
print('method=' + os.environ['REQUEST_METHOD'])
print('query=' + os.environ['QUERY_STRING'])
print('file=' + open('data.txt').read())
""",
    "echo.py": """
import os, sys
body = sys.stdin.buffer.read()
sys.stdout.write('Content-Type: a/b\\r\\nX-Length: %s\\r\\n\\r\\n'
                 % os.environ['CONTENT_LENGTH'])
sys.stdout.flush()
sys.stdout.buffer.write(body)
""",
    "early.py": """
import sys
sys.stdout.buffer.write(b'Content-Type: a/b\\n\\n' + b'x' * 1000000)
sys.stdout.flush()
print(len(sys.stdin.buffer.read()))
""",
    "deaf.py": "import os\nos.close(0)\nprint('A: b\\n\\nignored the body')",
    "big.py": "print('A: b\\n\\n' + 'x' * 5000000, end='')",
    "exactly.py": """
import os, sys
size = int(os.environ['QUERY_STRING'])
sys.stdout.write('A: b\\n\\n' + 'x' * (size - 6))
""",
    "bad.py": "print('this is not a header\\n\\nbody')",
    "syntax.py": "def (:",
    "crash.py": "import os\nos.abort()",
    "loop.py": "while True: pass",
    "sleep.py": "import time\ntime.sleep(60)",
    "short.py": "import time\ntime.sleep(1)\nprint('A: b\\n\\nslept')",
    "descriptors.py": """
import os
print('A: b\\n')
print([fd for fd in range(64) if os.path.exists('/dev/fd/%d' % fd)])
""",
    "hello.broken": "",
    "redirect.py": "print('Location: /\\n')",
    "teapot.py": "print('Status: 418 Teapot\\nSet-Cookie: a=1\\n"
                 "Set-Cookie: b=2\\n\\nshort and stout')",
    "session.py": """
import os
visits = 1 + int((os.environ.get('HTTP_COOKIE') or 'visits=0')[7:])
print('Set-Cookie: visits=%d; HttpOnly\\n\\nvisits=%d' % (visits, visits))
""",
    "hello.php": "<?php header('X-Language: php'); echo 'php ', "
                 "$_SERVER['REQUEST_METHOD'], ' ', $_GET['x'];",
    "hello.pl": "print \"X-Language: perl\\n\\nperl $ENV{REQUEST_METHOD}\";",
}


class Failure(Exception):
    """The server is wrong."""


class Skip(Exception):
    """An optional program is missing."""


class EnvironmentProblem(Exception):
    """This machine does not let the test look."""


def check(condition, message=""):
    if not condition:
        raise Failure(str(message)[:300])


def equal(actual, expected):
    check(actual == expected, "got %.120r, expected %.120r"
          % (actual, expected))


def all_processes():
    """Pairs (process, parent): from /proc, or from ps where it is missing."""
    if not os.path.exists("/proc/self/stat"):
        try:
            output = subprocess.run(["ps", "-A", "-o", "pid=,ppid="],
                                    capture_output=True, text=True, check=True)
        except (OSError, subprocess.CalledProcessError) as error:
            raise EnvironmentProblem("no /proc and no ps: %s" % error)
        return [line.split() for line in output.stdout.splitlines()]
    pairs = []
    for pid in filter(str.isdigit, os.listdir("/proc")):
        try:
            with open("/proc/%s/stat" % pid) as handle:
                pairs.append((pid, handle.read().rsplit(")", 1)[1].split()[1]))
        except OSError:
            pass
    return pairs


def free_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


class Response:
    def __init__(self, status, headers, body):
        self.status = status
        self.headers = headers
        self.body = body

    def header(self, name):
        return dict(self.headers).get(name)


class Connection:
    """One TCP connection that can read several responses."""

    def __init__(self, port, timeout=20):
        self.sock = socket.create_connection(("127.0.0.1", port), timeout)
        self.data = b""

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.sock.close()

    def send(self, data):
        self.sock.sendall(data)

    def receive(self):
        chunk = self.sock.recv(1 << 20)
        if not chunk:
            raise Failure("closed after %r" % self.data[:80])
        return chunk

    def fill(self):
        self.data += self.receive()

    def response(self, head_only=False):
        while b"\r\n\r\n" not in self.data:
            self.fill()
        head, self.data = self.data.split(b"\r\n\r\n", 1)
        lines = head.decode("latin-1").split("\r\n")
        headers = []
        for line in lines[1:]:
            name, value = line.split(": ", 1)
            headers.append((name.lower(), value))
        status = int(lines[0].split(" ")[1])
        if dict(headers).get("transfer-encoding") == "chunked":
            return Response(status, headers, self.chunked_body())
        length = int(dict(headers).get("content-length", 0))
        if head_only:
            length = 0
        body = bytearray(self.data)
        while len(body) < length:
            body += self.receive()
        self.data = bytes(body[length:])
        return Response(status, headers, bytes(body[:length]))

    def chunked_body(self):
        body = b""
        while True:
            while b"\r\n" not in self.data:
                self.fill()
            line, self.data = self.data.split(b"\r\n", 1)
            size = int(line, 16)
            while len(self.data) < size + 2:
                self.fill()
            body += self.data[:size]
            self.data = self.data[size + 2:]
            if size == 0:
                return body

    def is_closed(self):
        """True when the server ends the connection without more data."""
        try:
            return self.data == b"" and self.sock.recv(1) == b""
        except ConnectionResetError:
            return True


class Server:
    def __init__(self, command):
        self.directory = tempfile.mkdtemp(prefix="webserv-it-")
        self.root = os.path.join(self.directory, "www")
        self.port = free_port()
        self.port2 = free_port()
        self.make_site()
        self.config = os.path.join(self.directory, "test.conf")
        with open(self.config, "w") as handle:
            handle.write(CONFIG % {
                "port": self.port, "port2": self.port2, "root": self.root,
                "python": PYTHON,
                "php": "cgi_path .php %s;" % PHP if PHP else "",
                "perl": "cgi_path .pl %s;" % PERL if PERL else ""})
        self.command = command
        self.log = os.path.join(self.directory, "server.log")
        self.process = subprocess.Popen(
            command + [self.config], stdout=subprocess.DEVNULL,
            stderr=open(self.log, "wb"))
        for _ in range(600):
            try:
                Connection(self.port2).sock.close()
                break
            except OSError:
                check(self.process.poll() is None, open(self.log).read())
                time.sleep(0.05)

    def make_site(self):
        for name in ("sub", "listing", "uploads", "cgi", "errors", "getonly"):
            os.makedirs(os.path.join(self.root, name))
        self.write("index.html", "<h1>first site</h1>")
        self.write("small.txt", "small payload")
        self.write("empty.txt", "")
        self.write("sub/index.html", "<h1>second site</h1>")
        self.write("listing/alpha.txt", "alpha")
        self.write("errors/400.html", "custom 400")
        self.write("errors/404.html", "custom 404")
        self.write("cgi/data.txt", "relative")
        for name, text in SCRIPTS.items():
            self.write("cgi/" + name, text)
        with open(self.path("big.bin"), "wb") as handle:
            handle.truncate(BIG_SIZE)

    def path(self, name):
        return os.path.join(self.root, name)

    def write(self, name, text):
        with open(self.path(name), "w") as handle:
            handle.write(text)

    def ask(self, request, port=None, **options):
        """Sends raw bytes on a new connection and reads one response."""
        with Connection(port or self.port) as connection:
            connection.send(request)
            return connection.response(**options)

    def get(self, target, headers="", port=None):
        return self.ask(("GET %s HTTP/1.1\r\nHost: t\r\n%s\r\n"
                         % (target, headers)).encode(), port)

    def post(self, target, body, headers="", port=None):
        return self.ask(("POST %s HTTP/1.1\r\nHost: t\r\n%s"
                         "Content-Length: %d\r\n\r\n"
                         % (target, headers, len(body))).encode() + body, port)

    def children(self):
        """The scripts that are running or were not collected (zombies)."""
        parent = str(self.process.pid)
        return [pid for pid, its_parent in all_processes()
                if its_parent == parent]

    def descriptors(self):
        try:
            return len(os.listdir("/proc/%d/fd" % self.process.pid))
        except OSError as error:
            raise EnvironmentProblem(error)

    def wait_until(self, condition, message):
        for _ in range(100):
            if condition():
                return
            time.sleep(0.05)
        raise Failure(message)


CLOSE = "Connection: close\r\n"


def test_two_ports_serve_two_sites(server):
    equal(server.get("/").body, b"<h1>first site</h1>")
    equal(server.get("/", port=server.port2).body, b"<h1>second site</h1>")


def test_file_headers(server):
    response = server.get("/small.txt")
    equal(response.status, 200)
    equal(response.body, b"small payload")
    equal(response.header("content-type"), "text/plain")
    check(response.header("date").endswith(" GMT"))
    check(response.header("last-modified").endswith(" GMT"))


def test_empty_file(server):
    response = server.get("/empty.txt")
    equal((response.status, response.header("content-length")), (200, "0"))


def test_missing_file_uses_the_configured_page(server):
    response = server.get("/missing")
    equal((response.status, response.body), (404, b"custom 404"))


def test_missing_file_uses_the_built_in_page(server):
    response = server.get("/missing", port=server.port2)
    equal(response.status, 404)
    check(b"404 Not Found" in response.body)


def test_location_root_replaces_the_prefix(server):
    equal(server.get("/kapouet/alpha.txt").body, b"alpha")


def test_traversal_is_refused(server):
    for target in ("/../test.conf", "/%2e%2e/test.conf",
                   "/kapouet/..%2f..%2ftest.conf", "/kapouet../test.conf"):
        check(server.get(target).status in (400, 404), target)


def test_directory_without_slash_redirects(server):
    response = server.get("/sub")
    equal((response.status, response.header("location")), (301, "/sub/"))


def test_directory_without_index_is_403(server):
    equal(server.get("/uploads/").status, 403)


def test_autoindex(server):
    check(b'href="./alpha.txt"' in server.get("/listing/").body)


def test_configured_redirect(server):
    response = server.get("/old")
    equal((response.status, response.header("location")), (301, "/sub/"))


def test_head_has_length_but_no_body(server):
    with Connection(server.port) as connection:
        connection.send(b"HEAD /small.txt HTTP/1.1\r\nHost: t\r\n"
                        b"Connection: close\r\n\r\n")
        response = connection.response(head_only=True)
        equal(response.header("content-length"), "13")
        check(connection.is_closed(), "HEAD sent a body")


def test_method_not_allowed(server):
    response = server.post("/getonly/", b"")
    equal((response.status, response.header("allow")), (405, "GET"))


def test_unknown_method(server):
    equal(server.ask(b"BREW / HTTP/1.1\r\nHost: t\r\n\r\n").status, 501)


def test_conditional_get(server):
    etag = server.get("/small.txt").header("etag")
    response = server.get("/small.txt", "If-None-Match: %s\r\n" % etag)
    equal((response.status, response.body), (304, b""))
    equal(response.header("etag"), etag)
    equal(response.header("content-length"), None)


def test_conditional_get_with_a_star(server):
    equal(server.get("/small.txt", "If-None-Match: *\r\n").status, 304)
    equal(server.get("/", "If-None-Match: *\r\n").status, 304)
    equal(server.get("/missing", "If-None-Match: *\r\n").status, 404)
    with Connection(server.port) as connection:
        connection.send(b"HEAD / HTTP/1.1\r\nHost: t\r\n"
                        b"If-None-Match: *\r\n\r\n"
                        b"GET /small.txt HTTP/1.1\r\nHost: t\r\n\r\n")
        equal(connection.response().status, 304)
        equal(connection.response().body, b"small payload")


def test_keep_alive_and_close(server):
    with Connection(server.port) as connection:
        for _ in range(3):
            connection.send(b"GET /small.txt HTTP/1.1\r\nHost: t\r\n\r\n")
            response = connection.response()
            equal(response.header("connection"), "keep-alive")
        connection.send(b"GET / HTTP/1.1\r\nHost: t\r\n"
                        b"Connection: close\r\n\r\n")
        equal(connection.response().header("connection"), "close")
        check(connection.is_closed())


def test_keep_alive_is_fast(server):
    """Headers and file in two small send() cost 40 ms: TCP waits for an ACK."""
    with Connection(server.port) as connection:
        start = time.monotonic()
        for _ in range(50):
            connection.send(b"GET /small.txt HTTP/1.1\r\nHost: t\r\n\r\n")
            equal(connection.response().body, b"small payload")
        check(time.monotonic() - start < 1, "too slow for 50 small files")


def test_a_404_keeps_the_connection(server):
    with Connection(server.port) as connection:
        for status in (404, 404):
            connection.send(b"GET /no HTTP/1.1\r\nHost: t\r\n\r\n")
            equal(connection.response().status, status)


def test_http_1_0(server):
    with Connection(server.port) as connection:
        connection.send(b"GET / HTTP/1.0\r\n\r\n")
        equal(connection.response().status, 200)
        check(connection.is_closed())


def test_pipelined_requests(server):
    with Connection(server.port) as connection:
        connection.send(b"GET /small.txt HTTP/1.1\r\nHost: t\r\n\r\n"
                        b"GET /cgi/teapot.py HTTP/1.1\r\nHost: t\r\n\r\n"
                        b"GET /listing/alpha.txt HTTP/1.1\r\nHost: t\r\n\r\n")
        equal(connection.response().body, b"small payload")
        equal(connection.response().status, 418)
        equal(connection.response().body, b"alpha")


def test_request_in_many_pieces(server):
    request = (b"POST /uploads/pieces HTTP/1.1\r\nHost: t\r\n"
               b"Transfer-Encoding: chunked\r\n\r\n"
               b"5\r\nhello\r\n6\r\n world\r\n0\r\n\r\n")
    with Connection(server.port) as connection:
        connection.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        for byte in request:
            connection.send(bytes([byte]))
            time.sleep(0.001)
        equal(connection.response().status, 201)
    equal(server.get("/uploads/pieces").body, b"hello world")


def test_client_that_closes_its_sending_side(server):
    with Connection(server.port) as connection:
        connection.send(b"GET /small.txt HTTP/1.1\r\nHost: t\r\n\r\n")
        connection.sock.shutdown(socket.SHUT_WR)
        equal(connection.response().body, b"small payload")


def test_slow_reader_gets_everything(server):
    """The socket fills up, so the server needs many partial send()."""
    with Connection(server.port) as connection:
        connection.sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 65536)
        connection.send(b"GET /cgi/big.py HTTP/1.1\r\nHost: t\r\n\r\n")
        time.sleep(1)
        equal(len(connection.response().body), 5000000)


def test_big_transfer_does_not_block_others(server):
    with Connection(server.port) as big:
        big.send(b"GET /big.bin HTTP/1.1\r\nHost: t\r\n\r\n")
        time.sleep(0.2)
        start = time.monotonic()
        equal(server.get("/small.txt").status, 200)
        check(time.monotonic() - start < 2, "the small request waited")
        received = 0
        while received < BIG_SIZE:
            chunk = big.sock.recv(1 << 20)
            check(chunk, "big transfer stopped at %d" % received)
            received += len(chunk)


def test_a_hundred_clients_at_once(server):
    connections = [Connection(server.port) for _ in range(100)]
    for connection in connections:
        connection.send(b"GET /small.txt HTTP/1.1\r\nHo")
    for connection in reversed(connections):
        connection.send(b"st: t\r\n\r\n")
    for connection in connections:
        equal(connection.response().body, b"small payload")
        connection.sock.close()


def test_client_reset_in_the_middle_of_a_download(server):
    for _ in range(10):
        connection = Connection(server.port)
        connection.send(b"GET /big.bin HTTP/1.1\r\nHost: t\r\n\r\n")
        connection.sock.recv(1000)
        connection.sock.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER,
                                   struct.pack("ii", 1, 0))
        connection.sock.close()
    equal(server.get("/").status, 200)


def test_malformed_requests(server):
    for request in (b"GET / HTTP/1.1\r\n\r\n",
                    b"GET /\r\n\r\n",
                    b"\x00\x01\x02\r\n\r\n",
                    b"GET / HTTP/1.1\r\nHost: t\r\nbroken\r\n\r\n",
                    b"POST / HTTP/1.1\r\nHost: t\r\nContent-Length: x\r\n\r\n",
                    b"POST / HTTP/1.1\r\nHost: t\r\n"
                    b"Transfer-Encoding: chunked\r\n\r\nzz\r\n"):
        with Connection(server.port) as connection:
            connection.send(request)
            response = connection.response()
            equal((response.status, response.body), (400, b"custom 400"))
            check(connection.is_closed(), "still open after a 400")


def test_header_limits(server):
    equal(server.ask(b"GET /" + b"a" * 20000).status, 414)
    equal(server.ask(b"GET / HTTP/1.1\r\nA: " + b"a" * 20000).status, 431)


def test_version_not_supported(server):
    equal(server.ask(b"GET / HTTP/3.0\r\nHost: t\r\n\r\n").status, 505)


def test_body_limit(server):
    equal(server.post("/up/ok", b"1234", port=server.port2).status, 201)
    equal(server.post("/up/no", b"12345", port=server.port2).status, 413)
    equal(server.ask(b"POST /up HTTP/1.1\r\nHost: t\r\n"
                     b"Transfer-Encoding: chunked\r\n\r\n5\r\n",
                     server.port2).status, 413)


def test_413_arrives_while_the_client_is_still_sending(server):
    for _ in range(5):
        with Connection(server.port2) as connection:
            try:
                connection.send(b"POST /up HTTP/1.1\r\nHost: t\r\n"
                                b"Content-Length: 5000000\r\n\r\n"
                                + b"x" * 5000000)
            except OSError as error:
                raise Failure("reset while sending: %s" % error)
            equal(connection.response().status, 413)


def multipart(name, content):
    return ("Content-Type: multipart/form-data; boundary=XyZ\r\n",
            b"--XyZ\r\nContent-Disposition: form-data; name=\"file\"; "
            b"filename=\"" + name + b"\"\r\nContent-Type: a/b\r\n\r\n"
            + content + b"\r\n--XyZ--\r\n")


def test_multipart_upload_get_delete(server):
    content = bytes(range(256)) * 100
    headers, body = multipart(b"report.bin", content)
    response = server.post("/upload", body, headers)
    equal(response.status, 201)
    check(b"report.bin" in response.body)
    equal(server.get("/uploads/report.bin").body, content)
    delete = b"DELETE /uploads/report.bin HTTP/1.1\r\nHost: t\r\n\r\n"
    equal(server.ask(delete).status, 204)
    equal(server.ask(delete).status, 404)
    equal(server.get("/uploads/report.bin").status, 404)


def test_upload_name_cannot_escape(server):
    headers, body = multipart(b"../../escape.txt", b"x")
    equal(server.post("/upload", body, headers).status, 201)
    check(os.path.isfile(server.path("uploads/escape.txt")))
    check(not os.path.exists(os.path.join(server.directory, "escape.txt")))


def test_malformed_multipart_does_not_kill_the_server(server):
    boundary = "Content-Type: multipart/form-data; boundary=x\r\n"
    equal(server.post("/upload", b"hello", boundary).status, 400)
    equal(server.post("/upload", b"--x\r\n", boundary).status, 400)
    equal(server.post("/upload", b"--x",
                      "Content-Type: multipart/form-data\r\n").status, 400)
    equal(server.get("/").status, 200)


def test_raw_uploads(server):
    for name, content in (("zero", b""), ("one", b"a"),
                          ("mega", os.urandom(3 << 20))):
        equal(server.post("/uploads/" + name, content).status, 201)
        equal(server.get("/uploads/" + name).body, content)
    equal(server.post("/uploads/one", b"b").status, 409)
    equal(server.get("/uploads/one").body, b"a")


def test_upload_needs_a_store(server):
    equal(server.post("/listing/x", b"x").status, 403)


def test_delete_a_directory(server):
    equal(server.ask(b"DELETE /sub HTTP/1.1\r\nHost: t\r\n\r\n").status, 409)


def test_expect_continue(server):
    with Connection(server.port) as connection:
        connection.send(b"POST /uploads/continue HTTP/1.1\r\nHost: t\r\n"
                        b"Expect: 100-continue\r\nContent-Length: 4\r\n\r\n")
        equal(connection.response().status, 100)
        connection.send(b"data")
        equal(connection.response().status, 201)
    equal(server.ask(b"POST /uploads/old HTTP/1.0\r\nExpect: 100-continue\r\n"
                     b"Content-Length: 1\r\n\r\nx").status, 201)
    with Connection(server.port2) as connection:
        connection.send(b"POST /up HTTP/1.1\r\nHost: t\r\n"
                        b"Expect: 100-continue\r\nContent-Length: 5\r\n\r\n")
        equal(connection.response().status, 413)


def test_cgi_get(server):
    response = server.get("/cgi/hello.py?a=1&b=%20")
    equal(response.status, 200)
    equal(response.body, b"method=GET\nquery=a=1&b=%20\nfile=relative\n")


def test_cgi_post(server):
    body = os.urandom(3 << 20)
    response = server.post("/cgi/echo.py", body)
    check(response.body == body, "the script received another body")
    equal(response.header("x-length"), str(len(body)))


def test_cgi_chunked_post(server):
    response = server.ask(b"POST /cgi/echo.py HTTP/1.1\r\nHost: t\r\n"
                          b"Transfer-Encoding: chunked\r\n\r\n"
                          b"5\r\nhello\r\n6\r\n world\r\n0\r\n\r\n")
    equal((response.header("x-length"), response.body),
          ("11", b"hello world"))


def test_cgi_that_writes_before_reading(server):
    """Both pipes are full at the same time: no deadlock allowed."""
    response = server.post("/cgi/early.py", b"y" * 1000000)
    equal(response.status, 200)
    equal(response.body[-8:], b"1000000\n")


def test_cgi_that_ignores_its_input(server):
    response = server.post("/cgi/deaf.py", b"y" * 1000000)
    equal(response.body, b"ignored the body\n")


def test_cgi_keep_alive(server):
    with Connection(server.port) as connection:
        for _ in range(3):
            connection.send(b"GET /cgi/teapot.py HTTP/1.1\r\nHost: t\r\n\r\n")
            response = connection.response()
            equal((response.status, response.body),
                  (418, b"short and stout\n"))
            equal([value for name, value in response.headers
                   if name == "set-cookie"], ["a=1", "b=2"])


def test_cgi_http_1_0(server):
    response = server.ask(b"GET /cgi/teapot.py HTTP/1.0\r\n\r\n")
    equal(response.header("transfer-encoding"), None)
    equal(response.body, b"short and stout\n")


def test_cgi_head(server):
    with Connection(server.port) as connection:
        connection.send(b"HEAD /cgi/big.py HTTP/1.1\r\nHost: t\r\n"
                        b"Connection: close\r\n\r\n")
        equal(connection.response(head_only=True).header("content-length"),
              "5000000")
        check(connection.is_closed(), "HEAD sent a body")


def test_cgi_redirect(server):
    response = server.get("/cgi/redirect.py")
    equal((response.status, response.header("location")), (302, "/"))


def test_cgi_session_cookie(server):
    cookie = server.get("/cgi/session.py").header("set-cookie")
    response = server.get("/cgi/session.py",
                          "Cookie: %s\r\n" % cookie.split(";")[0])
    equal(response.body, b"visits=2\n")


def test_cgi_broken_scripts(server):
    for name in ("bad.py", "syntax.py", "crash.py"):
        equal(server.get("/cgi/" + name).status, 502)


def test_cgi_missing_script_or_interpreter(server):
    equal(server.get("/cgi/nothing.py").status, 404)
    equal(server.get("/cgi/hello.broken").status, 502)


def test_cgi_timeout(server):
    start = time.monotonic()
    results = []
    threads = [threading.Thread(target=lambda path=path: results.append(
        server.get(path).status)) for path in ("/cgi/loop.py",
                                               "/cgi/sleep.py")]
    for thread in threads:
        thread.start()
    time.sleep(0.3)
    equal(server.get("/small.txt").status, 200)
    check(time.monotonic() - start < 2, "a script blocked the server")
    for thread in threads:
        thread.join()
    equal(results, [504, 504])
    check(time.monotonic() - start < 10, "the timeout is too late")
    equal(server.children(), [])


def test_cgi_client_disconnects(server):
    with Connection(server.port) as connection:
        connection.send(b"GET /cgi/short.py HTTP/1.1\r\nHost: t\r\n\r\n")
        server.wait_until(server.children, "the script did not start")
    server.wait_until(lambda: not server.children(), "the script is a zombie")
    equal(server.get("/").status, 200)


def test_cgi_inherits_no_descriptor(server):
    with Connection(server.port) as big:
        big.send(b"GET /big.bin HTTP/1.1\r\nHost: t\r\n\r\n")
        big.sock.recv(1000)
        equal(server.get("/cgi/descriptors.py").body, b"[0, 1, 2]\n")


def test_cgi_scripts_run_in_parallel(server):
    connections = [Connection(server.port) for _ in range(10)]
    start = time.monotonic()
    for connection in connections:
        connection.send(b"GET /cgi/short.py HTTP/1.1\r\nHost: t\r\n\r\n")
    for connection in connections:
        equal(connection.response().body, b"slept\n")
        connection.sock.close()
    check(time.monotonic() - start < 5, "the scripts waited for each other")


def test_cgi_output_limit(server):
    """128 MB of output are accepted and one more byte is not."""
    limit = 128 * 1024 * 1024
    response = server.get("/cgi/exactly.py?%d" % limit)
    equal((response.status, len(response.body)), (200, limit - 6))
    equal(server.get("/cgi/exactly.py?%d" % (limit + 1)).status, 502)
    equal(server.children(), [])


def test_cgi_php(server):
    if not PHP:
        raise Skip("php-cgi is not installed")
    response = server.get("/cgi/hello.php?x=7")
    equal((response.header("x-language"), response.body),
          ("php", b"php GET 7"))


def test_cgi_perl(server):
    if not PERL:
        raise Skip("perl is not installed")
    equal(server.get("/cgi/hello.pl").body, b"perl GET")


def test_timeout_of_a_slow_request(server):
    """One header byte per second must not keep the connection forever."""
    with Connection(server.port) as slow, Connection(server.port) as idle:
        start = time.monotonic()
        slow.send(b"GET / HTTP/1.1\r\nHost: t\r\nX: ")
        while time.monotonic() - start < 7:
            slow.send(b"a")
            time.sleep(1)
        equal(slow.response().status, 408)
        check(8 < time.monotonic() - start < 13, "not after 10 seconds")
        check(idle.is_closed(), "the idle connection got data")


def test_second_server_on_the_same_port_fails(server):
    result = subprocess.run(server.command + [server.config],
                            capture_output=True, timeout=30)
    equal(result.returncode, 1)
    check(b"Address already in use" in result.stderr, result.stderr)


def test_bad_arguments_and_files(server):
    invalid = os.path.join(os.path.dirname(__file__), "../configs/invalid")
    cases = [["a", "b"], ["/nonexistent"], ["/tmp"], ["/dev/null"]]
    cases += [[os.path.join(invalid, name)] for name in os.listdir(invalid)]
    for arguments in cases:
        result = subprocess.run(server.command + arguments,
                                capture_output=True, timeout=30)
        check(result.returncode in (1, 2) and result.stderr, arguments)


def test_zz1_nothing_leaks(server):
    """Runs after the others: every client is gone, so are its resources."""
    baseline = server.descriptors()
    for _ in range(50):
        server.get("/small.txt", CLOSE)
        server.get("/cgi/teapot.py", CLOSE)
    server.wait_until(lambda: server.descriptors() <= baseline,
                      "descriptors: %d, then %d"
                      % (baseline, server.descriptors()))
    equal(server.children(), [])


def test_zz2_sigterm_stops_everything(server):
    with Connection(server.port) as connection:
        connection.send(b"GET /cgi/sleep.py HTTP/1.1\r\nHost: t\r\n\r\n")
        server.wait_until(server.children, "the script did not start")
        child = server.children()
        server.process.send_signal(signal.SIGTERM)
        equal(server.process.wait(timeout=30), 0)
        alive = [pid for pid, _ in all_processes()]
        check(child[0] not in alive, "the script survived")


def test_zz3_sigint_and_restart_on_the_same_port(server):
    for _ in range(2):
        process = subprocess.Popen(server.command + [server.config],
                                   stdout=subprocess.PIPE)
        check(b"listening" in process.stdout.readline())
        equal(server.get("/small.txt", CLOSE).status, 200)
        process.send_signal(signal.SIGINT)
        equal(process.wait(timeout=30), 0)


def run_test(function, *arguments):
    """Returns the result and, when it is not a success, the reason."""
    try:
        note = function(*arguments)
        return "PASS", " (%s)" % note if note else ""
    except Skip as reason:
        return "SKIP", ": %s" % reason
    except EnvironmentProblem as problem:
        return "ENV", ": %s" % problem
    except Exception as error:
        return "FAIL", ": %s: %s" % (type(error).__name__, error)


def summary(counts):
    return "%(PASS)d passed, %(FAIL)d failed, %(SKIP)d skipped, " \
           "%(ENV)d not checked on this machine" % counts


def exit_status(counts):
    """1: the server is wrong. 2: some checks were not possible here."""
    return 1 if counts["FAIL"] else 2 if counts["ENV"] else 0


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    command = [os.path.abspath(sys.argv[1])]
    wanted = ""
    for argument in sys.argv[2:]:
        if argument == "--valgrind":
            command = ["valgrind", "--quiet", "--leak-check=full",
                       "--errors-for-leak-kinds=all", "--error-exitcode=99",
                       "--track-fds=yes"] + command
        else:
            wanted = argument
    server = Server(command)
    counts = {"PASS": 0, "FAIL": 0, "SKIP": 0, "ENV": 0}
    names = [name for name in globals() if name.startswith("test_")]
    names = [name for name in sorted(names, key=lambda n: n[:7] == "test_zz")
             if wanted in name]
    for name in names:
        result, reason = run_test(globals()[name], server)
        counts[result] += 1
        print("%-4s %s%s" % (result, name[5:], reason))
        if server.process.poll() is not None and "test_zz" not in name:
            print("the server died, starting it again\n"
                  + open(server.log).read())
            server = Server(command)
    if server.process.poll() is None:
        server.process.terminate()
        server.process.wait()
    log = open(server.log).read()
    if log:
        print("server log:\n" + log[-3000:])
    shutil.rmtree(server.directory, ignore_errors=True)
    print("integration: " + summary(counts))
    sys.exit(exit_status(counts))


if __name__ == "__main__":
    main()
