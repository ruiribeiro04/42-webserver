#!/usr/bin/env python3
"""Tries to break the server: random bytes, many slow clients, unreadable
files, no free descriptors, and thousands of requests to find leaks.

    python3 tests/stress.py ./webserv
"""

import os
import random
import resource
import subprocess
import sys
import time

from integration import CLOSE, Connection, Server, check, equal


def memory(server):
    with open("/proc/%d/status" % server.process.pid) as handle:
        for line in handle:
            if line.startswith("VmRSS:"):
                return int(line.split()[1])
    return 0


def random_input(server):
    random.seed(42)
    templates = [
        b"GET /small.txt?a=%20 HTTP/1.1\r\nHost: x\r\n\r\n",
        b"POST /uploads HTTP/1.1\r\nHost: x\r\nContent-Length: 1\r\n\r\nA",
        b"POST /upload HTTP/1.1\r\nHost: x\r\nContent-Length: 44\r\n"
        b"Content-Type: multipart/form-data; boundary=B\r\n\r\n"
        b"--B\r\nX: ; filename=\"a\"\r\n\r\ndata\r\n--B--\r\n1234567",
        b"POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n"
        b"4\r\nabcd\r\n0\r\n\r\n",
    ]
    for number in range(3000):
        data = bytearray(random.choice(templates))
        for _ in range(random.randrange(1, 6)):
            position = random.randrange(len(data))
            action = random.randrange(3)
            if action == 0:
                data[position] = random.randrange(256)
            elif action == 1:
                del data[position:position + random.randrange(1, 9)]
            else:
                data[position:position] = random.choice(
                    [b"\r\n", b"\0", b"%", b"..", b"--", b":", b"9" * 30])
        with Connection(server.port) as connection:
            try:
                connection.send(bytes(data))
            except OSError:
                pass
        check(server.process.poll() is None, "died on %r (case %d)"
              % (bytes(data), number))
    equal(server.get("/small.txt").status, 200)


def slow_clients(server):
    slow = [Connection(server.port) for _ in range(200)]
    for connection in slow:
        connection.send(b"GET / HTTP/1.1\r\nHost: x\r\nX: ")
    equal(server.get("/small.txt").status, 200)
    for connection in slow:
        connection.sock.close()


def more_clients_than_the_limit(server):
    """The extra ones must wait in the queue, not fail."""
    clients = [Connection(server.port) for _ in range(300)]
    for connection in clients:
        connection.send(b"GET /small.txt HTTP/1.1\r\nHost: x\r\n"
                        b"Connection: close\r\n\r\n")
    for connection in clients:
        equal(connection.response().status, 200)
        connection.sock.close()


def permissions(server):
    if os.geteuid() == 0:
        return "skipped: root can read everything"
    os.chmod(server.path("small.txt"), 0)
    os.chmod(server.path("uploads"), 0o500)
    try:
        equal(server.get("/small.txt").status, 403)
        equal(server.post("/uploads/x", b"x").status, 403)
        equal(server.ask(b"DELETE /uploads/one HTTP/1.1\r\nHost: x\r\n\r\n")
              .status, 404)
    finally:
        os.chmod(server.path("small.txt"), 0o644)
        os.chmod(server.path("uploads"), 0o755)
    return ""


def no_leaks(server):
    def round_of_requests(count):
        for _ in range(count):
            equal(server.get("/small.txt", CLOSE).status, 200)
            equal(server.get("/missing", CLOSE).status, 404)
            equal(server.post("/uploads", b"", "X: y\r\n").status, 201)

    round_of_requests(300)
    memory_before, descriptors = memory(server), server.descriptors()
    round_of_requests(1500)
    growth = memory(server) - memory_before
    server.wait_until(lambda: server.descriptors() <= descriptors,
                      "descriptors leaked")
    check(growth < 1024, "memory grew %d kB" % growth)
    return "memory grew %d kB in 4500 requests" % growth


def no_free_descriptors(server):
    """With 40 descriptors, accept(), pipe() and open() all start to fail."""
    resource.prlimit(server.process.pid, resource.RLIMIT_NOFILE, (40, 40))
    def cpu_seconds():
        with open("/proc/%d/stat" % server.process.pid) as handle:
            fields = handle.read().rsplit(")", 1)[1].split()
        return (int(fields[11]) + int(fields[12])) / os.sysconf("SC_CLK_TCK")

    idle = [Connection(server.port) for _ in range(60)]
    before = cpu_seconds()
    time.sleep(2)
    check(cpu_seconds() - before < 0.5, "busy loop while accept() fails")
    for connection in idle:
        connection.sock.close()
    clients = [Connection(server.port) for _ in range(60)]
    for connection in clients:
        connection.send(b"GET /cgi/teapot.py HTTP/1.1\r\nHost: x\r\n\r\n")
    for connection in clients:
        connection.sock.close()
    server.wait_until(lambda: server.descriptors() < 10, "clients remain")
    equal(server.get("/small.txt").status, 200)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    server = Server([os.path.abspath(sys.argv[1])])
    failed = 0
    for test in (random_input, slow_clients, more_clients_than_the_limit,
                 permissions, no_leaks, no_free_descriptors):
        try:
            print("ok   %-28s %s" % (test.__name__, test(server) or ""))
        except Exception as error:
            failed += 1
            print("FAIL %s: %r" % (test.__name__, error))
    server.process.terminate()
    equal(server.process.wait(), 0)
    subprocess.run(["rm", "-rf", server.directory], check=False)
    print("stress: %d failed" % failed)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
