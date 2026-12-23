# Compliance notes

Mechanical checks live in `tools/compliance.sh`; this document explains the
decisions that a reviewer (or the evaluator) will ask about.

## External functions

The subject whitelists system interfaces. Our design keeps them in a small set
of classes (`Socket`, `Listener`, `PollSet`, `Signals`, `Clock`,
`CgiHandler`), so the audit stays short and reviewable.

| Function | Status | Where / why |
|---|---|---|
| `socket`, `bind`, `listen`, `accept`, `setsockopt`, `getsockname`, `getaddrinfo`, `freeaddrinfo`, `connect` | allowed | `Listener` |
| `poll`, `fcntl` (`F_SETFL`, `O_NONBLOCK`, `FD_CLOEXEC`) | allowed | `PollSet`, `Socket` |
| `read`, `write`, `send`, `recv`, `shutdown`, `close` | allowed | `Socket`, `PollSet`, CGI pipes |
| `fork`, `execve`, `pipe`, `dup`, `dup2`, `waitpid`, `kill`, `chdir` | allowed | `CgiHandler` |
| `signal`, `sig_atomic_t` | allowed | `Signals` (self-pipe wakeup) |
| `clock_gettime` (`CLOCK_MONOTONIC`) | allowed | `Clock`, for deadlines |
| `open`, `read`, `write`, `stat`, `access`, `opendir`, `readdir`, `closedir` | allowed | static files |
| `strerror`, `gai_strerror`, `errno` | allowed | error messages (not I/O control flow) |
| `sigaction`, `accept4`, `sendfile`, `mkstemp`, `SO_REUSEPORT` | **not used** | not whitelisted |
| `std::remove` (`<cstdio>`) | used for DELETE | `unlink()` is not whitelisted; `remove` is a standard C++ library call |
| `std::time`, `std::gmtime`, `std::strftime` (`<ctime>`) | used for `Date` | standard library; documented risk |
| `getenv`, `setenv` | **not used** | the CGI environment is built explicitly |

## errno

The evaluation sheet says `errno` may be logged but never used to drive control
flow after I/O. We go further: in the I/O paths there is no `errno` at all.

- `poll()` tells us a descriptor is ready.
- `Client` reads once per event: `> 0` progress, `0` = peer closed,
  `< 0` = drop the connection.
- `Client` writes once per writable event; the queue drains across iterations,
  so a slow reader never blocks the loop.

`errno` is only read for calls that are not readiness-driven I/O: `bind`,
`socket`, `poll` (`EINTR`), `waitpid`, `fork`, `execve` (child side, where we
exit with a status) and `pipe`/`signal` setup.

## Descriptors that must go through poll()

Listeners, accepted client sockets and CGI pipes. Regular disk files are exempt
by the subject, but they are still served in bounded chunks so the loop cannot
stall on a large file.

## Same `interface:port` twice

Rejected at startup with a clear message (the eval sheet accepts this unless
virtual hosts are implemented). A second `webserv` process on a taken port exits
cleanly instead of crashing.

## Configuration

Configuration files are read with `std::ifstream` (the standard library, not a
system-call wrapper), capped at 1 MiB, and fully lexed, parsed and validated
before the event loop starts. A malformed file exits with status 1 and a
`file:line:column: reason` message; no partial configuration ever reaches the
server. The accepted subset is documented in `docs/config-grammar.md`.

## Event loop

One `poll()` drives listeners, clients and the signal self-pipe; sockets are
non-blocking and `accept()` is re-armed until `EAGAIN`. Capacities are fixed
(`SERVER_MAX_LISTENERS`, `SERVER_MAX_CLIENTS`) and clients are reused slots, so
the loop performs no per-connection heap allocation and never calls
`new`/`delete`. A listener that cannot bind (taken port, unavailable address)
aborts startup with status 1; fd exhaustion is logged and the loop keeps
serving existing clients.

`SIGPIPE` is ignored and `SIGINT`/`SIGTERM` set `g_shutdown` and write one byte
to a self-pipe, so shutdown is immediate even inside a blocking `poll()`.
Every connection carries a monotonic deadline; idle clients are closed when it
expires. Body and keep-alive deadlines arrive with the HTTP parser in phase 4.

## Request parsing and framing

`RequestParser` is pure: it reads from a `Buffer`, never from a socket, and
throws `HttpError(status, reason)` for every protocol violation. Framing
follows RFC 9112 conservatively:

- CRLF only; a bare LF never terminates a line (a peer that sends only LF
  hits the header deadline and receives 408);
- no obs-fold, no whitespace before the colon, no control bytes in values;
- one `Content-Length` or one `Transfer-Encoding: chunked`, never both, never
  duplicated; any other transfer coding is 501;
- `Host` is mandatory on HTTP/1.1 for origin-form targets; an absolute-form
  target supplies the authority and must agree with `Host` when both are
  present;
- chunked bodies accept extensions, reject invalid sizes and missing CRLF,
  and consume (bounded) trailers without trusting them;
- the body limit comes from the matched location and is checked before the
  bytes are buffered (413), including the declared `Content-Length` before a
  `100 Continue` is sent.

Parser errors close the connection after the status response: the stream can
no longer be trusted to stay in sync, which closes the request-smuggling
class of bugs instead of guessing. `408 Request Timeout` is sent when the
header or body deadline expires.

## Build

`-std=c++98 -Wall -Wextra -Werror`, objects in `build/`, dependency files,
no relinking (checked by `make check-relink`). No external libraries.

## Style

The house style is normative in `docs/style.md`: zero project namespaces, no
`using namespace`/`using`/`friend`, `#ifndef` guards, Allman braces, tabs,
80 columns, and `headers/` + `srcs/`. `make style` (`tools/style_check.sh`)
enforces the mechanical part.
