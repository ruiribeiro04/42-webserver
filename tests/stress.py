#!/usr/bin/env python3
"""Tries to break the server: random bytes, many slow clients, unreadable
files, no free descriptors, failing system calls, scripts with a lot of output
and thousands of requests to find leaks. Every test starts its own server.

    python3 tests/stress.py ./webserv          run everything
    python3 tests/stress.py ./webserv poll     only names with "poll"
"""

import os
import random
import resource
import shutil
import subprocess
import sys
import time

from integration import (CLOSE, Connection, EnvironmentProblem, Failure, Server,
                         Skip, check, equal, exit_status, run_test, summary)


def memory(server, field="VmRSS:"):
    """In kB: VmRSS is the memory in use now, VmHWM the highest so far."""
    try:
        with open("/proc/%d/status" % server.process.pid) as handle:
            for line in handle:
                if line.startswith(field):
                    return int(line.split()[1])
    except OSError as error:
        raise EnvironmentProblem(error)
    raise EnvironmentProblem("no %s in /proc" % field)


def cpu_seconds(server):
    try:
        with open("/proc/%d/stat" % server.process.pid) as handle:
            fields = handle.read().rsplit(")", 1)[1].split()
    except OSError as error:
        raise EnvironmentProblem(error)
    return (int(fields[11]) + int(fields[12])) / os.sysconf("SC_CLK_TCK")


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
        raise Skip("root can read everything")
    server.write("uploads/one", "")
    os.chmod(server.path("small.txt"), 0)
    os.chmod(server.path("uploads"), 0o500)
    os.chmod(server.path("listing"), 0)
    try:
        equal(server.get("/small.txt").status, 403)
        equal(server.get("/listing/").status, 403)
        equal(server.post("/uploads/x", b"x").status, 403)
        equal(server.ask(b"DELETE /uploads/one HTTP/1.1\r\nHost: x\r\n\r\n")
              .status, 403)
    finally:
        os.chmod(server.path("small.txt"), 0o644)
        os.chmod(server.path("uploads"), 0o755)
        os.chmod(server.path("listing"), 0o755)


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
    idle = [Connection(server.port) for _ in range(60)]
    before = cpu_seconds(server)
    time.sleep(2)
    check(cpu_seconds(server) - before < 0.5, "busy loop while accept() fails")
    for connection in idle:
        connection.sock.close()
    clients = [Connection(server.port) for _ in range(60)]
    for connection in clients:
        connection.send(b"GET /cgi/teapot.py HTTP/1.1\r\nHost: x\r\n\r\n")
    for connection in clients:
        connection.sock.close()
    server.wait_until(lambda: server.descriptors() < 10, "clients remain")
    equal(server.get("/small.txt").status, 200)


def stalled_body(server):
    """A body that stops arriving is given up after 30 seconds."""
    with Connection(server.port, timeout=40) as connection:
        start = time.monotonic()
        connection.send(b"POST /uploads/x HTTP/1.1\r\nHost: x\r\n"
                        b"Content-Length: 10\r\n\r\nhalf")
        equal(connection.response().status, 408)
        check(28 < time.monotonic() - start < 33, "not after 30 seconds")
    check(not os.path.exists(server.path("uploads/x")), "half a file")


def poll_fails(server):
    """poll() fails when it watches more descriptors than the limit."""
    idle = [Connection(server.port) for _ in range(50)]
    equal(server.get("/small.txt").status, 200)
    resource.prlimit(server.process.pid, resource.RLIMIT_NOFILE, (20, 4096))
    before = cpu_seconds(server)
    time.sleep(1.5)
    check(cpu_seconds(server) - before < 0.5, "busy loop while poll() fails")
    equal(server.get("/small.txt").status, 200)
    check(all(connection.is_closed() for connection in idle), "still open")


def many_big_scripts(server):
    """Slow readers must not make the server keep every output in memory."""
    server.write("cgi/60mb.py", "print('A: b\\n\\n' + 'x' * 60000000, end='')")
    clients = [Connection(server.port) for _ in range(30)]
    for connection in clients:
        connection.send(b"GET /cgi/60mb.py HTTP/1.1\r\nHost: x\r\n\r\n")
    time.sleep(1)
    results = []
    for connection in clients:
        response = connection.response()
        results.append((response.status, len(response.body)))
        connection.sock.close()
    check((200, 60000000) in results, results)
    check(all(status in (200, 504) for status, _ in results), results)
    peak = memory(server, "VmHWM:") // 1024
    check(peak < 1200, "the server used %d MB" % peak)
    server.wait_until(lambda: memory(server) < 150000, "memory not released")
    return "at most %d MB for 30 scripts of 60 MB" % peak


def small_scripts_never_wait(server):
    """Three readers that stop reading hold more than the shared memory."""
    readers = [Connection(server.port) for _ in range(3)]
    for reader in reversed(readers):
        reader.send(b"GET /cgi/exactly.py?100000000 HTTP/1.1\r\nHost: x\r\n\r\n")
        reader.sock.recv(1)
    check(memory(server) > 256000, "the memory is not full")
    start = time.monotonic()
    equal(server.get("/cgi/hello.py").status, 200)
    check(time.monotonic() - start < 2, "a small script had to wait")
    for reader in readers:
        reader.sock.close()


def failed_system_calls(server):
    """Makes one call fail at a time, with strace. Whatever the call, the
    server either refuses to start or loses one request, never more."""
    probe = ["strace", "-o", "/dev/null", "-e", "inject=socket:error=EIO", "true"]
    if not shutil.which("strace"):
        raise Skip("strace is not installed")
    if subprocess.run(probe, capture_output=True).returncode != 0:
        raise EnvironmentProblem("strace is not allowed to trace here")
    cases = [(call, error, number) for call, error, last in
             (("socket", "EMFILE", 2), ("setsockopt", "EPERM", 2),
              ("bind", "EACCES", 2), ("listen", "EACCES", 2),
              ("fcntl", "EPERM", 17), ("accept", "EMFILE", 3),
              ("pipe", "EMFILE", 2), ("clone", "EAGAIN", 1),
              ("poll", "EINTR", 6), ("poll", "ENOMEM", 6))
             for number in range(1, last + 1)]
    for call, error, number in cases:
        name = "%s number %d fails with %s" % (call, number, error)
        command = ["strace", "-D", "-qq", "-o", "/dev/null", "-e",
                   "trace=" + call, "-e", "inject=%s:error=%s:when=%d"
                   % (call, error, number)] + server.command
        try:
            noticed = check_recovery(command)
            check(noticed or call != "fcntl", "nobody noticed")
        except Exception as failure:
            raise Failure("%s: %r" % (name, failure))
    return "%d failures" % len(cases)


def check_recovery(command):
    """Returns True when the failure had a visible, limited consequence."""
    noticed = False
    try:
        server = Server(command)
    except Failure as refusal:
        check("webserv: " in str(refusal), "no message: %r" % refusal)
        return True
    try:
        for target in ("/small.txt", "/cgi/hello.py", "/cgi/hello.py"):
            try:
                status = server.get(target, CLOSE).status
                check(status in (200, 500), status)
                noticed = noticed or status == 500
            except OSError:
                noticed = True
            except Failure as failure:
                check("closed after" in str(failure), failure)
                noticed = True
        try:
            equal(server.get("/cgi/hello.py", CLOSE).status, 200)
        except OSError:
            equal(server.process.wait(timeout=5), 1)
            with open(server.log) as log:
                check("webserv: poll: " in log.read(), "stopped in silence")
            return True
        server.wait_until(lambda: server.descriptors() == 5,
                          "%d descriptors" % server.descriptors())
        equal(server.children(), [])
        with open(server.log) as log:
            return noticed or "client refused" in log.read()
    finally:
        server.process.kill()
        server.process.wait()
        shutil.rmtree(server.directory, ignore_errors=True)


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    wanted = sys.argv[2] if len(sys.argv) == 3 else ""
    counts = {"PASS": 0, "FAIL": 0, "SKIP": 0, "ENV": 0}
    for test in (random_input, slow_clients, more_clients_than_the_limit,
                 permissions, no_leaks, no_free_descriptors, stalled_body,
                 poll_fails, many_big_scripts, small_scripts_never_wait,
                 failed_system_calls):
        if wanted not in test.__name__:
            continue
        server = Server([os.path.abspath(sys.argv[1])])
        result, reason = run_test(test, server)
        counts[result] += 1
        print("%-4s %s%s" % (result, test.__name__, reason))
        server.process.terminate()
        if server.process.wait() != 0:
            counts["FAIL"] += 1
            print("FAIL the server stopped with an error:\n"
                  + open(server.log).read()[-1000:])
        shutil.rmtree(server.directory, ignore_errors=True)
    print("stress: " + summary(counts))
    sys.exit(exit_status(counts))


if __name__ == "__main__":
    main()
