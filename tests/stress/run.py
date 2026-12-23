#!/usr/bin/env python3
"""Stress and robustness checks for webserv.

Covers the phase 8 gate: a malformed-input corpus, slowloris connections, a
10 MB upload, RSS stability across a request soak, SIGTERM during traffic, and
permission failures. The server must stay alive and keep answering the whole
time.

Usage: python3 tests/stress/run.py --root . --reports reports
"""

import argparse
import json
import os
import random
import signal
import socket
import subprocess
import sys
import tempfile
import time

BINARY = "webserv"
TIMEOUT = 5.0
TEN_MB = 10 * 1024 * 1024


class Failure(Exception):
    pass


def expect(condition, message):
    if not condition:
        raise Failure(message)


def free_port():
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    try:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]
    finally:
        sock.close()


def write_tree(document_root):
    with open(os.path.join(document_root, "index.html"), "w",
              encoding="ascii") as handle:
        handle.write("<!DOCTYPE html>\n<h1>stress</h1>\n")
    os.mkdir(os.path.join(document_root, "uploads"))
    with open(os.path.join(document_root, "big.bin"), "wb") as handle:
        handle.truncate(8 * 1024 * 1024)


def config_text(port, root):
    return (
        "server {\n"
        "\tlisten 127.0.0.1:%d;\n"
        "\troot %s;\n"
        "\tclient_max_body_size 10m;\n"
        "\tlocation / { allow_methods GET HEAD POST DELETE; }\n"
        "\tlocation /uploads { autoindex on; allow_methods GET HEAD POST "
        "DELETE; upload_store %s/uploads; }\n"
        "}\n" % (port, root, root)
    )


def request(port, raw, read=True):
    sock = socket.create_connection(("127.0.0.1", port), TIMEOUT)
    sock.settimeout(TIMEOUT)
    try:
        sock.sendall(raw)
        if not read:
            return b""
        data = b""
        while True:
            chunk = sock.recv(65536)
            if not chunk:
                return data
            data += chunk
    finally:
        sock.close()


def status_of(raw):
    parts = raw.split(b"\r\n", 1)[0].split()
    return int(parts[1]) if len(parts) >= 2 else 0


def rss_kb(pid):
    with open("/proc/%d/status" % pid, "r", encoding="ascii") as handle:
        for line in handle:
            if line.startswith("VmRSS:"):
                return int(line.split()[1])
    return 0


class Runner:
    def __init__(self, root, reports):
        self.root = root
        self.reports = reports
        self.directory = tempfile.mkdtemp(prefix="webserv-stress-")
        self.document_root = os.path.join(self.directory, "www")
        os.mkdir(self.document_root)
        write_tree(self.document_root)
        self.port = free_port()
        self.config = os.path.join(self.directory, "stress.conf")
        with open(self.config, "w", encoding="ascii") as handle:
            handle.write(config_text(self.port, self.document_root))
        self.process = None
        self.results = []

    def start(self):
        self.process = subprocess.Popen(
            [os.path.join(self.root, BINARY), self.config],
            cwd=self.root,
            stdout=subprocess.DEVNULL,
            stderr=open(os.path.join(self.directory, "server.log"), "wb"),
        )
        deadline = time.time() + TIMEOUT
        while time.time() < deadline:
            if self.process.poll() is not None:
                raise Failure("server exited during startup")
            try:
                probe = socket.create_connection(("127.0.0.1", self.port), 0.2)
                probe.close()
                return
            except OSError:
                time.sleep(0.02)
        raise Failure("server did not start")

    def stop(self):
        if self.process is not None and self.process.poll() is None:
            self.process.send_signal(signal.SIGTERM)
            self.process.wait(timeout=TIMEOUT)
        self.process = None

    def get(self, path, extra=b""):
        return request(self.port, b"GET " + path
                       + b" HTTP/1.1\r\nHost: stress\r\n"
                       b"Connection: close\r\n" + extra + b"\r\n")

    # -- checks ----------------------------------------------------------

    def test_malformed_corpus(self):
        random.seed(42)
        corpus = []
        for _ in range(400):
            corpus.append(bytes(random.randrange(256)
                                for _ in range(random.randrange(1, 400))))
        bases = [
            b"GET / HTTP/1.1\r\nHost: x\r\n\r\n",
            b"POST /uploads/x HTTP/1.1\r\nHost: x\r\n"
            b"Content-Length: 1\r\n\r\nA",
            b"GET /../../etc/passwd HTTP/1.1\r\nHost: x\r\n\r\n",
            b"GET / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n"
            b"zz\r\n",
        ]
        for base in bases:
            for _ in range(150):
                data = bytearray(base)
                for _ in range(random.randrange(1, 6)):
                    position = random.randrange(len(data) + 1)
                    data[position:position] = bytes(
                        [random.randrange(256)])
                corpus.append(bytes(data))
        for index, payload in enumerate(corpus):
            if self.process.poll() is not None:
                raise Failure("server died on fuzz case %d" % index)
            try:
                sock = socket.create_connection(("127.0.0.1", self.port),
                                                TIMEOUT)
                sock.sendall(payload)
                sock.close()
            except OSError:
                pass
        expect(status_of(self.get(b"/")) == 200,
               "server is not serving after the corpus")

    def test_slowloris_does_not_block_small_requests(self):
        slow = []
        try:
            for _ in range(100):
                sock = socket.create_connection(("127.0.0.1", self.port),
                                                TIMEOUT)
                sock.sendall(b"GET / HTTP/1.1\r\nHost: slow\r\nX-Pad: ")
                slow.append(sock)
            time.sleep(0.2)
            start = time.monotonic()
            raw = self.get(b"/")
            elapsed = time.monotonic() - start
            expect(status_of(raw) == 200,
                   "normal request failed under slowloris")
            expect(elapsed < 1.0,
                   "normal request took %.2fs under slowloris" % elapsed)
        finally:
            for sock in slow:
                sock.close()

    def test_ten_megabyte_upload(self):
        payload = b"x" * TEN_MB
        raw = request(
            self.port,
            b"POST /uploads/ten.bin HTTP/1.1\r\nHost: stress\r\n"
            b"Content-Length: " + str(len(payload)).encode("ascii")
            + b"\r\nConnection: close\r\n\r\n" + payload,
        )
        expect(status_of(raw) == 201,
               "10 MB upload status was %d" % status_of(raw))
        fetched = self.get(b"/uploads/ten.bin")
        expect(status_of(fetched) == 200, "10 MB file is not retrievable")
        expect(b"Content-Length: %d\r\n" % TEN_MB in fetched,
               "10 MB file has the wrong length")

    def test_rss_is_stable(self):
        for _ in range(50):
            self.get(b"/")
        before = rss_kb(self.process.pid)
        for index in range(1500):
            path = b"/" if index % 3 else b"/missing"
            self.get(path)
        after = rss_kb(self.process.pid)
        growth = after - before
        expect(growth < 16384,
               "RSS grew by %d KiB across the soak" % growth)

    def test_sigterm_during_traffic(self):
        sock = socket.create_connection(("127.0.0.1", self.port), TIMEOUT)
        sock.sendall(b"GET /big.bin HTTP/1.1\r\nHost: stress\r\n"
                     b"Connection: close\r\n\r\n")
        sock.recv(4096)
        self.process.send_signal(signal.SIGTERM)
        code = self.process.wait(timeout=TIMEOUT)
        sock.close()
        self.process = None
        expect(code == 0, "shutdown during traffic exited %d" % code)

    def test_permission_failures(self):
        if os.geteuid() == 0:
            return
        path = os.path.join(self.document_root, "index.html")
        os.chmod(path, 0o000)
        try:
            expect(status_of(self.get(b"/")) == 403,
                   "unreadable file was not 403")
        finally:
            os.chmod(path, 0o644)
        store = os.path.join(self.document_root, "uploads")
        os.chmod(store, 0o500)
        try:
            raw = request(self.port,
                          b"POST /uploads/blocked HTTP/1.1\r\nHost: stress\r\n"
                          b"Content-Length: 1\r\nConnection: close\r\n\r\nA")
            expect(status_of(raw) in (403, 500),
                   "read-only upload store answered %d" % status_of(raw))
        finally:
            os.chmod(store, 0o755)

    def run(self):
        cases = [
            ("malformed_corpus", self.test_malformed_corpus),
            ("slowloris", self.test_slowloris_does_not_block_small_requests),
            ("ten_megabyte_upload", self.test_ten_megabyte_upload),
            ("rss_stable", self.test_rss_is_stable),
            ("sigterm_during_traffic", self.test_sigterm_during_traffic),
            ("permission_failures", self.test_permission_failures),
        ]
        passed = 0
        failed = 0
        try:
            self.start()
            for name, case in cases:
                if self.process is None:
                    self.start()
                try:
                    case()
                    passed += 1
                    self.results.append({"name": name, "status": "pass"})
                    print("ok   %s" % name)
                except Exception as error:  # noqa: BLE001
                    failed += 1
                    self.results.append({"name": name, "status": "fail",
                                         "message": str(error)})
                    print("FAIL %s: %s" % (name, error))
        finally:
            self.stop()

        if self.reports:
            os.makedirs(self.reports, exist_ok=True)
            with open(os.path.join(self.reports, "stress.json"), "w",
                      encoding="ascii") as handle:
                json.dump({"suite": "stress", "passed": passed,
                           "failed": failed, "cases": self.results},
                          handle, indent=2)
                handle.write("\n")
        print("stress: %d passed, %d failed" % (passed, failed))
        return 0 if failed == 0 else 1


def main():
    parser = argparse.ArgumentParser(description="webserv stress checks")
    parser.add_argument("--root", default=".")
    parser.add_argument("--reports", default="reports")
    arguments = parser.parse_args()
    runner = Runner(os.path.abspath(arguments.root), arguments.reports)
    return runner.run()


if __name__ == "__main__":
    sys.exit(main())
