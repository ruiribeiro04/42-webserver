# Compliance notes

Mechanical checks live in `tools/compliance.sh`; this document explains the
decisions that a reviewer (or the evaluator) will ask about.

## External functions

The subject whitelists system interfaces. Our design keeps them in a small set
of classes (`Socket`, `Listener`, `PollSet`, `Signals`, `Clock`, `File`,
`Directory`, `Multipart`, `UploadHandler`, `CgiHandler`, `CgiProcess`), so
the audit stays short and reviewable.

| Function | Status | Where / why |
|---|---|---|
| `socket`, `bind`, `listen`, `accept`, `setsockopt`, `getsockname`, `getaddrinfo`, `freeaddrinfo`, `connect` | allowed | `Listener` |
| `poll`, `fcntl` (`F_SETFL`, `O_NONBLOCK`, `FD_CLOEXEC`) | allowed | `PollSet`, `Socket`, `File` |
| `read`, `write`, `send`, `recv`, `shutdown`, `close` | allowed | `Socket`, `PollSet`, `File`, CGI pipes |
| `fork`, `execve`, `_exit`, `pipe`, `dup2`, `waitpid`, `kill`, `chdir` | allowed | `CgiProcess` |
| `signal`, `sig_atomic_t` | allowed | `Signals` (self-pipe wakeup) |
| `clock_gettime` (`CLOCK_MONOTONIC`) | POSIX extension | `Clock`; not in the literal subject list, kept for a monotonic deadline |
| `open` (`O_RDONLY`; `O_WRONLY|O_CREAT|O_EXCL`), `read`, `write`, `close` | allowed | `File`, static files and uploads |
| `lstat`, `fstat` | POSIX `stat` family | `File`; `lstat` rejects symlinks, `fstat` validates the opened descriptor |
| `access` (`W_OK`) | allowed | `UploadHandler`, upload_store sanity check |
| `opendir`, `readdir`, `closedir` | allowed | `Directory`, autoindex |
| `strerror`, `gai_strerror`, `errno` | allowed | error messages (not I/O control flow) |
| `sigaction`, `accept4`, `sendfile`, `mkstemp`, `SO_REUSEPORT` | **not used** | not whitelisted |
| `getnameinfo`, `sysconf`, `close_range` | **not used** | peer formatting and descriptor hygiene are done manually |
| `std::remove` (`<cstdio>`) | used for DELETE | `unlink()` is not whitelisted; `remove` is a standard C++ library call |
| `std::time`, `std::gmtime`, `std::strftime` (`<ctime>`) | used for `Date` | standard library; documented risk |
| `getenv`, `setenv` | **not used** | the CGI environment is built explicitly |

## errno

The evaluation sheet says `errno` may be logged but never used to drive control
flow after `read`/`recv`/`write`/`send`. The code does not read `errno` after
those calls at all.

- `poll()` tells us a descriptor is ready.
- `Client` reads once per event: `> 0` progress, `0` = peer closed,
  `< 0` = drop the connection.
- `Client` writes once per writable event; `< 0` closes the connection and
  `0` is simply no progress.
- `CgiProcess` distinguishes `0` (EOF) from `< 0` (a fatal pipe error) through
  return values and explicit flags, never `errno`.
- `File::read`/`File::write` (regular disk files) report a generic `EIO`
  instead of inspecting `errno`.

`errno` is only read for calls that are not readiness-driven I/O: `bind`,
`socket`, `poll` (`EINTR`), `waitpid`, `fork`, `execve` (child side),
`pipe`/`signal`/`fcntl` setup, `open`, and the `stat` family.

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
the code never calls `new`/`delete`; the bookkeeping maps and socket buffers
still allocate normally. A listener that cannot bind (taken port, unavailable
address) aborts startup with status 1. On fd exhaustion, or when the client
table is full, the listener is removed from the poll set until a connection
closes and frees a slot, so the loop does not spin on `accept()`.

`SIGPIPE` is ignored and `SIGINT`/`SIGTERM` set `g_shutdown` and write one byte
to a self-pipe, so shutdown is immediate even inside a blocking `poll()`.
Every connection carries a monotonic deadline: the request-header deadline is
absolute (10 s, slowloris defence), while the body and write deadlines restart
on every byte of progress (30 s and 10 s of stall). A CGI exchange has an
absolute 5 s deadline (`Client::CGI_TIMEOUT_MS`). A keep-alive connection gets
a fresh header deadline when the next request starts.

## Request parsing and framing

`RequestParser` is pure: it reads from a `Buffer`, never from a socket, and
throws `HttpError(status, reason)` for every protocol violation. Framing
follows RFC 9112 conservatively:

- the request line is capped at 8 KiB and the whole head at 16 KiB, with at
  most 100 header fields;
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

## Uploads and DELETE

POST bodies reach `UploadHandler` only after the parser has framed them, so
the size limit, `Content-Length` rules and chunk de-framing are already
decided. With `upload_store` the bytes are written there; without it they go
to the request path under the location root (`POST /a.txt` then `GET /a.txt`
works). Multipart bodies are split by `Multipart`: only parts with a
`filename` are stored, names are reduced to a single safe segment
(`C:\fakepath\a.txt` and `../../a.txt` both become `a.txt`), and part headers
and counts are bounded.

Files are created with `O_EXCL | O_NOFOLLOW`: an existing path is a 409
Conflict, never an overwrite. DELETE resolves the request path under the
location root, accepts only regular files (`lstat`), and removes them with
`std::remove`; directories are 409, missing paths 404, symlinks and devices
403. Before every read, write or delete, `File::isContained` walks the
components below the configured root with `lstat` and rejects a symlinked
intermediate directory; the final component is also refused by `O_NOFOLLOW`
or `lstat`. The response is 204 No Content with no body.

## CGI

`CgiProcess` is the only code that forks or reaps. Every descriptor owned by
the server is opened with `FD_CLOEXEC`, and the four pipe ends get the flag
before the `fork`, so `execve` closes everything except the `dup2` copies of
stdin/stdout (a CGI cannot keep a listener alive). The child `chdir`s into the
script's directory and `execve`s the configured interpreter. The parent sides
of the pipes are non-blocking and registered in the same `poll()` as the
sockets; the request body is written to stdin and stdout is parsed into a CGI
header block plus a body.

The server frames the response: a script `Content-Length` is honoured and
caps the body, HTTP/1.1 without one uses chunked encoding, and HTTP/1.0
without one is EOF-delimited with `Connection: close`. A 256 KiB high-water
mark pauses the child's stdout while a slow client drains, which keeps memory
bounded for large outputs. `Status:` is honoured, and the other CGI headers
are forwarded with duplicates preserved (important for `Set-Cookie`).

Timeout and failure paths call `kill(SIGKILL)` and `waitpid`, including when
the client hangs up or the server shuts down, so no zombie survives a request.
A script with no output or a malformed header line is a 502; a script killed
at the 5 s deadline before sending headers is a 504. See `docs/cgi.md` for the
environment and testing notes.

## Static files and directories

`StaticHandler` never touches a socket or a raw descriptor: it asks `File` or
`Directory` for data and returns either a complete `Response` or a `File` that
the event loop streams in 64 KiB slices. Only regular files are served;
symlinks, devices, sockets and FIFOs are refused with 403. `O_NOFOLLOW` and
`lstat` protect the final component, and `File::isContained` rejects a
symlinked intermediate directory before the first filesystem call (decision
D-19). Paths come from `PathResolver`, which re-validates every decoded
segment. The check is not a full `openat` walk, so a local attacker racing the
filesystem between `lstat` and `open` is out of scope; the evaluated threat
model is a remote request targeting a static tree.

A directory without a trailing slash redirects (301) to the slash form; with
the slash it serves the first configured `index`, lists the directory when
`autoindex on` (names HTML-escaped, hrefs percent-encoded), or returns 403.
Missing paths use the configured `error_page` document when it can be read
(capped at 1 MiB), otherwise a small built-in page. HEAD runs the same path
and headers as GET but the event loop drops the payload.

`Date`, `Server`, `Content-Length` and `Connection` are added by `Response`
unless the handler set them, so every reply has the same closing headers. The
`errorResponse()` used before a handler runs (parser failures, 408) builds a
`Response` with a plain `text/plain` body and always closes the connection,
so it also carries `Date` and `Server`.

## Build

`-std=c++98 -Wall -Wextra -Werror`, objects in `build/`, dependency files,
no relinking (checked by `make check-relink`). No external libraries.

## Style

The house style is normative in `docs/style.md`: zero project namespaces, no
`using namespace`/`using`/`friend`, `#ifndef` guards, Allman braces, tabs,
80 columns, and `headers/` + `srcs/`. `make style` (`tools/style_check.sh`)
enforces the mechanical part.
