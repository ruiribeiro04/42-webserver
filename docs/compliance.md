# Compliance notes

Mechanical checks live in `tools/compliance.sh`; this document explains the
decisions that a reviewer (or the evaluator) will ask about.

## External functions

The subject whitelists system interfaces. Our design keeps them in a small set
of classes (`Socket`, `PollSet`, `Listener`, `CgiHandler`, and the signal setup),
so the audit stays short and reviewable.

| Function | Status | Where / why |
|---|---|---|
| `socket`, `bind`, `listen`, `accept`, `setsockopt`, `getsockname`, `getaddrinfo`, `freeaddrinfo`, `connect` | allowed | `Listener` |
| `poll`, `fcntl` (`F_SETFL`, `O_NONBLOCK`, `FD_CLOEXEC`) | allowed | `PollSet`, `Socket` |
| `read`, `write`, `send`, `recv`, `shutdown`, `close` | allowed | `Socket`, `PollSet`, CGI pipes |
| `fork`, `execve`, `pipe`, `dup`, `dup2`, `waitpid`, `kill`, `chdir` | allowed | `CgiHandler` |
| `signal`, `sig_atomic_t` | allowed | signal setup in `main`/`Webserver` |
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
- We attempt **one** `read`/`send` per event.
- `> 0` progress, `0` = peer closed, `< 0` = drop the connection.

`errno` is only read for calls that are not readiness-driven I/O: `bind`,
`socket`, `poll` (`EINTR`), `waitpid`, `fork`, `execve` (child side, where we
exit with a status).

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

## Build

`-std=c++98 -Wall -Wextra -Werror`, objects in `build/`, dependency files,
no relinking (checked by `make check-relink`). No external libraries.

## Style

The house style is normative in `docs/style.md`: zero project namespaces, no
`using namespace`/`using`/`friend`, `#ifndef` guards, Allman braces, tabs,
80 columns, and `headers/` + `srcs/`. `make style` (`tools/style_check.sh`)
enforces the mechanical part.
