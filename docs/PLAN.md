# webserv — Execution Plan

> 42 curriculum project — an HTTP/1.1 server in strict C++98.
> This document is the single, versioned source of truth for *what* we build,
> *in which order*, and *how each step is proven*. The visual companion is
> `docs/dashboard.html`, generated from `docs/progress.json`.

- **Subject:** `en.subject.pdf` (v24.1) — transcription in `output.md`
- **Evaluation sheet:** `docs/eval-sheet.md` (42 EvalHub, last update 09.2026)
- **Coding rules:** `rules.md`
- **References:** `prompt.md`
- **Authors:** `PLACEHOLDER1`, `PLACEHOLDER2`

---

## 1. Goal

Deliver a non-blocking, single-`poll()` HTTP/1.1 server that

1. passes **100% of the mandatory** evaluation sheet, under stress, with zero
   crashes and zero leaks;
2. is defensible line-by-line (small, cohesive modules, no magic);
3. then earns the **bonus**: cookies/sessions + multiple CGI interpreters.

Mandatory is frozen and tagged before any bonus work starts. The subject is
explicit: if a mandatory point fails, the bonus is not evaluated.

---

## 2. Non-negotiable constraints

| # | Constraint | Source |
|---|---|---|
| C1 | C++98 only, compiles with `-std=c++98 -Wall -Wextra -Werror` | subject II |
| C2 | No external/Boost libraries; libft not used | subject II |
| C3 | One single `poll()` drives every readiness-driven descriptor (listeners, clients, CGI pipes) | subject IV.1, eval sheet |
| C4 | `poll()` monitors `POLLIN` and `POLLOUT` simultaneously; I/O only after readiness | eval sheet (grade 0 otherwise) |
| C5 | **No `errno` inspection after `read`/`recv`/`write`/`send`** (logging allowed, control flow forbidden) | subject IV.1, eval sheet |
| C6 | Event-driven I/O without prior readiness is forbidden; regular files are exempt | eval sheet |
| C7 | Synchronous disk I/O must not stall the loop (bounded per-cycle work) | eval sheet |
| C8 | `fork` only for CGI; no `execve` of another web server | subject |
| C9 | No crash, ever (including OOM, bad config, malformed input, signals) | subject II |
| C10 | No memory leaks; no fd leaks; no hanging connections | eval sheet |
| C11 | Makefile: `$(NAME) all clean fclean re`, no relinking | subject II, eval sheet |
| C12 | Prefer C++ over C: `<cstring>`, `<cstdlib>`, streams, RAII, casts | subject II, `rules.md` |
| C13 | Orthodox Canonical Form for value/owning classes; non-copyable bases stay non-copyable | `rules.md` |
| C14 | Duplicate `interface:port` in config = startup error, unless virtual hosts are implemented | eval sheet |

### Allowed external functions (whitelist)

`execve pipe strerror gai_strerror errno dup dup2 fork socketpair htons htonl
ntohs ntohl select poll epoll_* kqueue kevent socket accept listen send recv
shutdown chdir bind connect getaddrinfo freeaddrinfo setsockopt getsockname
getprotobyname fcntl close read write waitpid kill signal access stat open
opendir readdir closedir`

Design consequences (documented again in `docs/compliance.md`):

- `sigaction`, `rename`, `unlink`, `mkstemp`, `accept4`, `sendfile` are **not**
  used. `unlink` is replaced by `std::remove` (`<cstdio>`, a library call, not
  the syscall wrapper); documented as an accepted interpretation.
- `Date` header needs time: `std::time` / `std::gmtime` / `std::strftime` from
  `<ctime>` (standard library, not an external dependency). Risk accepted and
  documented.
- CGI environment is built from scratch (`PATH`, `PWD`, ...) instead of reading
  the parent environment, avoiding `getenv`/`environ` debates.

### The `errno` rule, applied

`poll()` tells us a descriptor is ready; we then attempt **one** system call per
event:

- `read`/`recv` → `>0` append to buffer, `0` EOF/peer closed, `<0` drop the
  connection (no `errno` reading, no EAGAIN loop);
- `write`/`send` → `>0` advance the buffer, `0`/`<0` drop the connection.

This is deliberately stricter than the eval sheet ("read/write until
EAGAIN is acceptable") and is the simplest rule we can defend for 100% of the
code. `errno` remains legal *outside* I/O control flow: `socket`, `bind`,
`poll` (`EINTR`), `waitpid`, `strerror` in logs.

---

## 3. Decisions log

| ID | Decision | Rationale |
|---|---|---|
| D-01 | HTTP/1.1, keep-alive, chunked **requests and responses** | Browsers/curl modernos; chunked is required by the CGI spec; strongest defence. |
| D-02 | Single `poll()` (no `select`/`epoll`/`kqueue`) | Named by the subject, portable, sufficient for siege workloads. |
| D-03 | Own header-only C++98 test framework | No external libs; JSON output feeds the dashboard. |
| D-04 | One syscall per poll event; no EAGAIN loop | Removes all post-I/O `errno` usage (C5). |
| D-05 | Incremental static-file streaming (64 KiB budget/cycle) | Keeps the loop fair under siege; satisfies C7. |
| D-06 | Immutable config model, no setters; parser + behaviour methods | "Tell, don't ask", const-correct, safe sharing. |
| D-07 | `SIGPIPE` ignored; `SIGINT`/`SIGTERM` → `volatile sig_atomic_t` flag | Prevents silent death on client abort; graceful shutdown. |
| D-08 | Duplicate `host:port` = fatal config error; second instance on a taken port exits cleanly | Matches eval sheet; no `SO_REUSEPORT`. |
| D-09 | CGI interpreters: Python 3 (mandatory proof), PHP + Perl (bonus proof) | Provided by the Nix dev shell. |
| D-10 | Bonus scope: cookies/sessions + multiple CGI, then virtual hosts, HEAD, Range/ETag/304 if time allows | Bonus only after mandatory freeze. |
| D-11 | Test binaries (`tester`, `cgi_tester`) are local-only, never committed | 11 MB of third-party binaries; eval attaches its own copies. |
| D-12 | `main` = release only; `dev` = integration; tags per phase | Matches the team workflow. |
| D-13 | Any `..` segment is rejected outright (no "resolve then check") | Traversal defence with the least code to audit; browsers normalise anyway. |
| D-14 | `-Wconversion -Wsign-conversion -Wold-style-cast` and the rest of the strict warning set, with `-Werror` | Forces explicit, reviewable conversions and removes C-style casts; see `docs/style.md`. |
| D-15 | Zero project namespaces, no `using namespace`/`using`/`friend`, `#ifndef` guards instead of `#pragma once`, Allman braces, tabs, 80 columns, `headers/` + `srcs/` | Matches the 42 house style and the reference repositories; enforced by `make style` (`tools/style_check.sh`). |
| D-16 | Configuration is lexed, parsed and validated into immutable `Config`/`ServerConfig`/`Location` objects; flat inheritance (locations inherit the server, never another location); duplicate exact `host:port` is fatal; `cgi_ext` declares extensions and `cgi_path` maps an extension or sets a default interpreter; config files are capped at 1 MiB | No partially valid state reaches the server; every rejection carries `file:line:col`; the model is cheap to copy and safe to share with the event loop. |
| D-17 | Fixed listener/client capacities with slot reuse (`SERVER_MAX_LISTENERS`, `SERVER_MAX_CLIENTS`), `signal()` plus a self-pipe for `SIGINT`/`SIGTERM`, and a monotonic millisecond clock passed explicitly into the state machines | Strict C++98 has no move semantics, so owning non-copyable sockets cannot live in standard containers without heap ownership; slots avoid per-connection object allocation (the bookkeeping maps and buffers still allocate normally), the self-pipe makes shutdown immediate and the explicit clock makes deadline tests deterministic. `sigaction` is not in the subject's allowed function list; `signal` is. |
| D-18 | Requests are parsed incrementally into an immutable `Request` under RFC 9112 framing: strict CRLF, no obs-fold, `Content-Length` XOR `Transfer-Encoding: chunked`, authority from absolute-form targets, and the body limit taken from the matched location before any body byte is buffered. Protocol errors throw `HttpError` with the status to send (400/408/413/414/431/501/505) and the connection closes after the error response | The parser is pure (no I/O), so it is exhaustively unit-testable; nothing is buffered before its size is authorised; rejecting ambiguous framing closes the request-smuggling class of bugs instead of guessing. |
| D-19 | Static files must be regular files opened under the matched root, with symlinks refused (403): `O_NOFOLLOW`/`lstat` for the final component and `File::isContained` for every intermediate directory. Directories redirect to a trailing slash, serve the first configured index, list when `autoindex on`, or return 403; error pages are resolved against the server root | One auditable rule closes traversal and both symlink forms; `alias` needs path rewriting that the nginx subset does not require, so roots stay prefix-based. The `lstat` walk is not an `openat` race-free walk; a local attacker racing the tree is outside the evaluated threat model. |
| D-20 | Only the request-header deadline is absolute (slowloris defence); body and write deadlines restart on every byte of progress | A slow but steady client is legitimate; a stalled one must still be reaped. The 50 MB integration case depends on this. |
| D-21 | POST stores bodies under `upload_store` when configured, otherwise at the request path under the location root; it accepts raw bodies and multipart file parts, sanitises every filename to a single segment, and never overwrites (`O_EXCL`, 409). DELETE removes only regular files addressed by the root and refuses symlinks and directories (403/404/409). `upload_store` paths are relative to the server's working directory. Every write and delete passes `File::isContained` against the effective jail | POST-then-GET works on a plain tree, browser forms work unchanged, and the "delete anything under the root" interpretation stays auditable with `lstat` + `std::remove` + the intermediate-symlink guard. Overwriting would make concurrent uploads and the demo site unsafe. |
| D-22 | CGI scripts run when the location declares `cgi_ext` and an interpreter (`cgi_path`); an executable without a mapped extension is self-executing. The child gets `FD_CLOEXEC` pipe ends, the script directory as cwd and a built CGI environment; the parent polls both pipes, honours a script `Content-Length` (chunked for HTTP/1.1 without one, EOF-delimited close for HTTP/1.0), preserves duplicate headers, applies backpressure, and kills + reaps on the 5 s deadline | Extension mapping is the nginx subset already in the config grammar; self-execution covers the provided `cgi_tester` without a rename. `CLOEXEC` replaces an `O(maxfd)` close loop, poll-driven pipes keep the loop non-blocking, and kill+waitpid at every exit path guarantees no zombies. |
| D-23 | Static responses carry `Last-Modified` and a strong `ETag` derived from size and mtime; `If-None-Match` (including `*` and `W/`) returns 304 with no body. Cookie sessions are demonstrated by a CGI script that receives `HTTP_COOKIE` and emits `Set-Cookie`; the server forwards all `Set-Cookie` headers (duplicates preserved) without interpreting them | Conditional GET is the cheap, testable half of caching and needs no extra syscalls. Keeping session state in the demo script avoids a server-side store and a new directive while still proving cookie round trips end to end. |

---

## 4. Architecture

```
headers/ + srcs/               one class per file, no namespaces
  Webserver                    argv/config → run(); top-level catch
  Socket, PollSet, Signals     the ONLY layer that speaks POSIX sockets
  File, Directory              regular files and directory streams (RAII)
  Config, Parser, Server, Location
  Request, RequestParser, Headers, Response, StaticHandler
  Multipart, UploadHandler      POST bodies and DELETE
  CgiHandler, CgiProcess        phase 7 CGI
  Uri, Query, PathResolver, HttpStatus, Mime, HttpDate, Html
  Buffer, Str, PercentCodec, Error, SystemError, UriError
tests/     unit (C++98) · integration (Python3) · stress/fuzz (Python3)
configs/   default.conf · eval/*.conf · invalid/*.conf
www/       demo static site + CGI + forms + uploads
tools/     dashboard.py · compliance.sh · style_check.sh · eval_selfcheck.py · hooks/
docs/      PLAN.md · style.md · config-grammar.md · cgi.md · progress.json ·
           dashboard.html · eval-sheet.md · compliance.md · adr/
```

### Connection state machine

```
ACCEPT → READING_REQUEST → ROUTING → { STATIC_READ → WRITING } 
                                    { CGI_SPAWN → CGI_EXCHANGE → WRITING }
                                    { UPLOAD → WRITING }
                                    { ERROR → WRITING }
     → WRITING → (keep-alive ? READING_REQUEST : CLOSING) → CLOSED
```

Every state has a deadline. No state may wait without a timeout.

### Layering rules

1. `Socket`, `Listener`, `PollSet`, `Signals`, `Clock`, `File`, `Directory` and
   `CgiProcess` are the only code with raw fds, `struct sockaddr`, `pollfd`,
   `clock_gettime`, directory streams, `fork`/`execve` or `waitpid`.
2. Nothing above them may call `read`/`write` directly.
3. Handlers receive a resolved `Request` + `Location` and return a `Response`
   (or start an async CGI job); they never touch sockets.
4. `Config`/`Parser` are pure: no I/O beyond opening the config file, no
   globals.
5. Ownership is explicit: `Socket` owns, `Client` owns its buffers and streamed
   file, and `CgiHandler` owns its pipes and child; destructors release
   everything (RAII).

---

## 5. Configuration grammar (documented subset of nginx)

```
server {
    listen 127.0.0.1:8080;
    listen 0.0.0.0:8081;
    server_name example.local;
    client_max_body_size 1m;
    error_page 404 /errors/404.html;
    root www/site1;

    location / {
        index index.html;
        autoindex off;
        allow_methods GET POST;
    }
    location /upload {
        allow_methods GET POST DELETE;
        upload_store www/site1/uploads;
        client_max_body_size 10m;
    }
    location /old {
        return 301 /new;
    }
    location /cgi-bin {
        cgi_ext .py .php .pl;
        cgi_path /usr/bin/python3;   # default interpreter for every ext
        allow_methods GET POST;
    }
}
```

The accepted language, defaults and inheritance rules are documented in
`docs/config-grammar.md`: units (`k`/`m`/`g`), longest-prefix location match,
inheritance of server defaults, errors with `file:line:col`, duplicate
`listen` detection, and CGI extension-to-interpreter validation.

---

## 6. Testing strategy

| Layer | Tooling | Content |
|---|---|---|
| Unit | own C++98 framework | lexer/parser, config validation, URI + percent-decoding, path traversal, chunked decoder, header limits, status/reason table, MIME map, date formatting, CGI env builder, autoindex escaping |
| Integration | Python 3 stdlib, raw sockets | real server on ephemeral ports; byte-exact status line/headers/body; keep-alive; 400/403/404/405/408/413/431/501/505; uploads; DELETE; redirects; autoindex; malformed input corpus |
| Robustness | Python 3 | slowloris, half-close, abrupt RST, pipelining, 1 B/10 MB bodies, 500 concurrent, fd-leak detection via `/proc/<pid>/fd`, 50 MB file while small requests are timed |
| Compliance | `tools/compliance.sh` | c++98 build, zero warnings, no relink, forbidden-symbol greps, `errno` audit of I/O paths, Makefile targets |
| Memory | ASan+UBSan target, valgrind | zero leaks, zero errors, RSS stability |
| Load | siege (`-b`, `-c`, `-r`, `-d`) | availability ≥ 99.5% on `GET /empty.html`, indefinite runs, no restart needed |

### Gates (nothing is committed unless all are green)

```
make test-fast   → unit
make test        → unit + integration + robustness
make test-san    → ASan/UBSan suite
make check       → c++98 compliance + test + valgrind smoke + no-relink
make siege       → availability ≥ 99.5%, RSS stable (Phase 8+)
```

### Test policy (`docs/test-policy.md`)

- **Tests are frozen once green.** Weakening an assertion requires a written
  justification in the commit message and review by the second author.
- No arbitrary `sleep` in tests: ephemeral ports, readiness polling, hard
  timeouts.
- TDD red state is local only; commits happen on green.
- Every mandatory eval-sheet item maps to at least one automated test
  (`tools/eval_selfcheck.py`), so "100%" is measured, not claimed.

---

## 7. Version control

- `main` — default branch, **release-only**, always green, tagged per phase.
- `dev` — integration branch; short-lived `feat/*` branches from `dev`.
- Conventional Commits: `feat(config): ...`, `test(http): ...`, `docs(plan): ...`.
- Tags: `v0.1-bootstrap`, `v0.2-core`, `v0.3-config`, `v0.4-event-loop`,
  `v0.5-http`, `v0.6-static`, `v0.7-upload`, `v0.8-cgi`, `v0.9-hardening`,
  `v1.0-mandatory`, `v1.1-bonus`.
- `tools/hooks/pre-commit` runs `make test-fast`; `make check` before merging
  into `main`.
- Never commit: binaries (`tester`, `cgi_tester`), build artefacts, reports,
  uploaded test files.

---

## 8. Dashboard & documentation

- `docs/progress.json` — machine-readable state: phases, tasks, status
  (`todo`/`doing`/`done`/`blocked`), gates, mandatory/bonus checklists, risks,
  metrics.
- `tools/dashboard.py` — generates a **self-contained** `docs/dashboard.html`
  (inline CSS/JS, no CDN, works offline): per-phase progress, requirement
  checklist with the test that proves each item, test counters, valgrind/ASan
  status, compliance badges, LOC, last commit, open risks.
- Metrics come from real artefacts (`reports/*.json`), never hand-written.
- `0.35em` honest rule: a checkbox turns green only when the gate artefact
  exists.
- `make dashboard` at the end of every task; the HTML is committed with it.

---

## 9. Phase plan

Estimates are effective working hours for one developer; adjust in
`progress.json` as we learn.

### Phase 0 — Bootstrap & guardrails (4–6 h)

Tasks
1. `flake.nix` + `flake.lock`: gcc, gnumake, python3, php (with `php-cgi`),
   perl, curl, netcat, telnet, valgrind, siege, lcov, jq, cppcheck.
2. Branches `main`/`dev`; `.gitignore` (binaries, build, reports, uploads).
3. Makefile v1 — `$(NAME) all clean fclean re test test-fast test-san check
   dashboard setup`; objects in `build/`, dependency files, no relink.
4. C++98 unit-test framework + one sanity test.
5. `docs/progress.json`, `tools/dashboard.py`, `docs/dashboard.html` v0.
6. `tools/hooks/pre-commit`, `make setup`.
7. `docs/compliance.md`, `docs/test-policy.md`.

Gate: `nix develop` works; `make && make test` green; `make check` proves no
relink; dashboard renders.

### Phase 1 — Core value types (16–20 h)

RAII `Socket`, `PollSet`, `Buffer`, `Str`, `Uri` (percent-decoding),
`PathResolver` (normalisation, traversal guard), `Mime`, `HttpStatus`,
`HttpDate`.

Gate: 120 adversarial unit tests (NUL bytes, `..%2f`, overflow, empty, huge
inputs), zero warnings under the strict warning set, valgrind, ASan/UBSan and
`make style` clean.

### Phase 2 — Configuration (10–14 h)

Lexer, recursive-descent parser with `file:line:col` errors, immutable model,
validation (ports, duplicate listens, methods, units, roots), defaults,
longest-prefix locations, `error_page`, `client_max_body_size`, redirects,
autoindex, index, upload store, CGI map.

Gate: unit suite + valid/invalid fixtures; adversarial configs never crash;
`./webserv` with no args falls back to `configs/default.conf`.

### Phase 3 — Event loop & lifecycle (12–16 h)

One `poll()` loop with read+write masks, listeners via `getaddrinfo`
(`SO_REUSEADDR`, non-blocking, `accept` re-armed until `EAGAIN`), a slot-based
`Client` state machine with owned input/output buffers, header and write
deadlines on a monotonic clock, `SIGPIPE` ignored, `SIGINT`/`SIGTERM` handled
through `signal()` and a self-pipe, fd-exhaustion handling, `Logger`, and the
second-instance-on-a-taken-port failure path.

Body and keep-alive deadlines, request parsing and the real response arrive in
phases 4–5; for now any complete request head gets the documented placeholder
`200 OK` so the loop can be exercised end to end.

Gate: 100 concurrent idle connections; shutdown without fd leaks; `curl -v`
gets a 200 placeholder on two ports; second instance exits cleanly.

### Phase 4 — HTTP request parsing (14–18 h)

Request line, header grammar, limits (8 KiB head, 100 headers), `Content-Length`,
**chunked** decoding with trailers, `Host` required on 1.1, keep-alive policy,
pipelining queue, absolute-form target, `Expect: 100-continue` decision.
Codes: 400, 408, 413, 431, 501, 505.

Gate: ≥150 adversarial unit cases + raw-socket integration.

Delivered: `RequestParser`, `Headers`, `Request` and `HttpError` (70 new unit
tests, 272 total, many table-driven), keep-alive and pipelining in the loop,
the `100 Continue` interim response, `408` on header/body deadlines, and a
12-case raw-socket suite in `tests/integration/run.py` that runs the real
binary on two ports inside `make test`.

### Phase 5 — Response engine + static GET (12–16 h)

Response builder (`Date`, `Server`, `Content-Length`, `Content-Type`,
`Connection`, `Allow`), default and configured error pages, method routing
(405 + `Allow`), root-based mapping, index resolution, autoindex (escaped
HTML), 301, streamed files, HEAD, 403/404 semantics, traversal/symlink policy.
The configuration grammar has no `alias` directive; roots are always mapped by
prefix (decision D-19).

Gate: full static site in a real browser; byte-exact integration tests; status
codes cross-checked with nginx; 50 MB file served while 1 KiB requests stay
responsive.

Delivered: `Response`, `StaticHandler`, `File`, `Directory` and `Html`; the
event loop streams 64 KiB per writable event and applies HEAD semantics; the
`www/` demo site (index, CSS, autoindex, redirect, configured 404) is served;
nginx agrees on 200/301/404/403 for the same tree; the integration suite
(18 cases) includes a 50 MB transfer that must not delay a small request.
Browser validation stays on the phase 9 checklist because the dev shell has no
browser.

### Phase 6 — POST uploads & DELETE (10–12 h)

Size limit → 413, `upload_store`, filename sanitisation, `multipart/form-data`
(browser forms), 201/204, DELETE with correct 403/404/409, retrieve uploaded
files.

Gate: 0 B/1 B/1 MB/binary uploads, concurrency, malicious filename corpus,
upload→GET round trip.

Delivered: `Multipart` (boundary parsing, file parts only, bounded header and
part counts), `UploadHandler` (upload_store or root-relative targets, safe
basenames, `O_EXCL` no-overwrite, DELETE of regular files only) and the HTTP
mapping in `StaticHandler` (201 Created with the stored names, 204 No Content,
400/403/404/409). The demo form at `www/upload.html` posts to `/upload/` and
files are retrieved from `/uploads/`. 353 unit tests and 23 integration cases
cover 0 B, 1 B, 1 MB, binary, traversal, conflict and concurrent uploads plus
the upload→GET→DELETE round trip.

### Phase 7 — CGI (16–22 h)

Environment (`GATEWAY_INTERFACE`, `SERVER_*`, `REQUEST_METHOD`, `QUERY_STRING`,
`CONTENT_LENGTH`, `CONTENT_TYPE`, `SCRIPT_NAME`, `SCRIPT_FILENAME`, `PATH_INFO`,
`PATH_TRANSLATED`, `REMOTE_ADDR`, `HTTP_*`), `fork` + `execve` + `chdir` into the
script directory, non-blocking pipes in the main `poll()`, body de-chunking,
output parsing (`Status:`, optional `Content-Length`, otherwise EOF), timeout +
`kill`, `waitpid` reaping (no zombies), 502/504, large-output streaming.

Gate: Python CGI (GET/POST/form/chunked/large/slow/error/infinite loop),
42 `cgi_tester`, PHP and Perl scripts.

Delivered: `CgiProcess` (fork/exec/chdir, non-blocking pipes, kill+waitpid)
and `CgiHandler` (CGI environment, incremental header parsing, status
forwarding, malformed/empty output detection). The loop pumps the de-chunked
body into stdin, streams stdout as chunked HTTP with a 256 KiB high-water
mark, and answers 502/504. `docs/cgi.md` documents the contract. 362 unit
tests and 29 integration cases cover GET/POST/chunked/large/redirect/
malformed/timeout and zombie reaping with Python scripts. The provided
`cgi_tester` is dynamically linked and cannot run on this NixOS host; the
self-executing path is implemented for the evaluation host, where PHP and
Perl are also configurable through `cgi_path`.

### Phase 8 — Hardening, stress, memory (12–16 h)

ASan/UBSan, valgrind, fd-leak sweeps, slowloris, fuzz corpus, soak, signals
under traffic, 10 MB uploads, disk errors, OOM-ish rejection, RSS stability.

Gate: three consecutive green full runs; valgrind clean; siege `-b` ≥ 99.5%
availability over long runs with no growth; zero crashes on the fuzz corpus.

Delivered: `tests/stress/run.py` (1000 mutational fuzz cases, 100 slowloris
connections with a sub-second control request, a 10 MB upload, 1500-request
RSS soak with a 16 MiB bound, SIGTERM mid-transfer, permission failures) and
`tools/siege.sh`. siege reported 32 217 hits at 100.00 % availability with a
6 ms mean response time; `make check` passed three consecutive times
(362 unit tests, 29 integration cases, valgrind clean); `make test-san` is
green under ASan/UBSan; `make style` and `make compliance` are clean.

### Phase 9 — Docs, self-check, mandatory freeze (8–10 h)

README (exact first italic line with the two logins, Description, Instructions,
Resources + AI usage), `www/` demo site, `configs/eval/`, telnet transcripts,
`tools/eval_selfcheck.py` at 100%, final dashboard, defence rehearsal including
the "small live modification" exercise.

Gate: `dev → main`, tag `v1.0-mandatory`, peer review with the two authors.

Delivered: README with the exact italic first line (logins kept as
`PLACEHOLDER1`/`PLACEHOLDER2`), Description, Instructions, Resources and the
AI-usage note; `configs/eval/full.conf` (two sites, static, upload, DELETE,
CGI, redirect, configured 404); `docs/telnet.md` with raw sessions;
`tools/eval_selfcheck.py`, which reads the unit/integration/stress/siege/
valgrind artefacts and reports **27/27 mandatory checks**. A config-only live
drill swapped `error_page 404` and changed the served document without
recompiling. The final `make check`, `make stress`, `make siege` and
`make selfcheck` are green; peer review is the only item that needs the second
login.

### Phase 10 — Bonus (12–18 h)

1. Cookies + sessions: `Set-Cookie`/`Cookie`, in-memory store with TTL and
   cleanup, `HttpOnly`/`Path`, demo (counter/theme/login-ish form).
2. Multiple CGI systems: `.py`, `.php`, `.pl`, per-extension interpreter,
   documented demo.
3. Optional if time allows: virtual hosts (`Host` routing), HEAD everywhere,
   `Range`/`206`, `ETag`/`Last-Modified`/`304`, access log.

Gate: dedicated bonus suite + demo; mandatory suite still 100%.

Delivered: multiple CGI interpreters on one location (Python, PHP-CGI and
Perl verified locally through the Nix paths, `configs/eval/cgi-multi.conf`),
a cookie/session demo (`www/cgi-bin/session.py`, server-side file store,
`HttpOnly`/`Path`, forwarded `Cookie`/`Set-Cookie`), and conditional GET
(`Last-Modified`, size+mtime `ETag`, `If-None-Match` → 304 with no body).
HEAD was already covered by phase 5. Range/206, virtual hosts and an access
log remain optional; the mandatory suite stays green (382 unit tests,
38 integration cases).

**Total: ≈120–165 h.** Bonus never starts before `v1.0-mandatory` exists.

---

## 10. Traceability (eval sheet → phase → proof)

| Evaluation item | Phase | Proof |
|---|---|---|
| README exact first line + Description/Instructions/Resources/AI | 9 | `tools/eval_selfcheck.py` check + review |
| Explain poll, single loop, read+write simultaneously | 3 | code path + dashboard note |
| I/O only after readiness; no errno after I/O | 3/8 | grep audit + code review checklist + unit/integration |
| Regular-file I/O does not stall the loop | 5/8 | 50 MB concurrent latency test |
| No relinking; correct Makefile | 0 | `make check` no-relink assertion |
| Multiple websites on interfaces/ports | 2/3 | `configs/eval/multi.conf` + integration |
| Default/modifiable error page | 5 | integration test changing `error_page` |
| Body size limit | 2/6 | 413 tests |
| Routes to different directories | 2/5 | `configs/eval/routes.conf` |
| Default file for a directory | 5 | index tests |
| Accepted-methods list per route | 5 | 405 + `Allow` tests |
| GET/POST/DELETE, upload then retrieve | 5/6 | integration suite |
| Unknown method does not crash | 4/9 | 501/405 tests + fuzz |
| Accurate status codes | all | status-code matrix |
| CGI works, correct cwd, GET/POST, error scripts | 7 | CGI suite + `cgi_tester` |
| Browser: static site, wrong URL, listing, redirect | 5/9 | demo site + manual script |
| Multiple ports, same port twice = error or vhosts | 2/3 | config validation tests |
| Two instances on the same port behave coherently | 3 | process-level test |
| Siege `-b` availability ≥ 99.5%, no leaks, no hangs | 8 | `make siege` + RSS/fd monitor |
| Bonus: cookies/sessions functional | 10 | bonus suite |
| Bonus: multiple CGI systems | 10 | bonus suite |

---

## 11. Risks

| Risk | Impact | Mitigation |
|---|---|---|
| CGI complexity (pipes, timeouts, zombies) | Phase 7 stretches | dedicated module, RAII `CgiJob`, start with Python only, add PHP/Perl after green |
| `errno` rule misread by a reviewer | grade 0 on the spot | one-syscall-per-event design, documented in `docs/compliance.md`, zero `errno` in I/O files |
| Test flakiness | erodes the "100% before commit" rule | ephemeral ports, readiness polling, no sleeps, 3× repeat in CI |
| Function whitelist ambiguity (`time`, `remove`) | minor review dispute | documented decisions, alternative path prepared |
| `-Werror` on GCC 16 + C++98 | build friction | early Phase 0 build; keep code simple for C++98 |
| Live modification during defence | loss of points | small cohesive files, no cleverness, rehearsed drills |
| Same-port second instance | crash = grade 0 | explicit bind error path + process test |

---

## 12. Definition of done (per phase)

A phase is done only when **all** hold:

1. Code reviewed against `rules.md` (RAII, const-correct, no UB, OCF,
   pre-increment, no C-style casts).
2. Unit + integration + robustness tests green, zero warnings.
3. `valgrind` clean and `test-san` clean when the phase touches memory or I/O.
4. `docs/progress.json` updated and `docs/dashboard.html` regenerated.
5. Commit on `dev` (green only), merged to `main` with a tag if the phase is a
   release point.

## 13. Open items

- [ ] Real 42 logins for the README (currently `PLACEHOLDER1`/`PLACEHOLDER2`).
- [ ] Confirm whether to commit the reference PDFs/binaries (currently: PDFs and
      notes committed, binaries ignored).
- [ ] Deadline / pace, to convert estimates into a schedule.

## 14. Post-release review hardening

Branch `fix/eval-hardening`, after a full code review against the subject and
the evaluation sheet. The motivating rule is the subject's "must not crash
under any circumstances" (grade 0).

| Change | Why | Regression test |
|---|---|---|
| Handler exceptions caught at the request boundary | A malformed multipart `POST` used to escape `dispatch()` and terminate the process | `server.a_malformed_multipart_post_does_not_kill_the_server`, integration `malformed_multipart_does_not_kill_the_server` |
| `File::isContained` rejects intermediate symlinks for read, upload, delete and CGI | `O_NOFOLLOW` only protected the final component; `/root/link/file` escaped the root | `file.containment_rejects_a_symlinked_intermediate_directory`, `static_handler.an_intermediate_symlink_is_forbidden`, two upload tests, integration `intermediate_symlink_is_forbidden` |
| A write error now closes the client | The evaluation sheet requires every socket write error to remove the client; the previous code cleared the queue and could keep the connection | `client.flush_marks_a_fatal_write_error` |
| CGI headers are appended, not replaced | Two `Set-Cookie` headers collapsed to the last one, breaking the cookie bonus | `cgi_handler.keeps_duplicate_cookies`, `response.add_header_preserves_duplicates`, integration `cgi_framing_and_duplicate_headers` |
| CGI `Content-Length`, HTTP/1.0 EOF framing and a clean HEAD keep-alive | HEAD/204/304 announced keep-alive then closed; HTTP/1.0 clients received chunked; a second CGI on the same connection lost its head | `cgi_handler.honours_a_script_content_length`, `server` HEAD/pipelining coverage in integration `cgi_head_keeps_the_connection`, `cgi_http_1_0_uses_eof_framing` |
| CGI pipe errors are distinguished from EOF | A read/write failure could be reported as a successful, truncated response | return-value flags in `CgiProcess`/`CgiHandler`; failure paths close or 502 |
| `REMOTE_PORT` and real `SERVER_PROTOCOL` in the CGI environment | Normative environment list; HTTP/1.0 scripts saw `HTTP/1.1` | `cgi_handler.builds_the_standard_environment` |
| Accept pauses on `EMFILE` / full client table | `accept()` spun at 100% CPU while the listener stayed readable | code path plus fd/stress checks |
| `PollSet` snapshot carries a registration generation | A fd closed and reused inside one ready iteration could be mistaken for the old connection | `poll_set.generation_rejects_a_reused_descriptor` |
| Input buffer cap returns 413 | A configured body limit above 16 MiB used to close silently | flag in `Client::readSocket`, 413 in `Server::handleReadable` |
| 16 KiB head / 8 KiB request line | The documented header limit was 16 KiB but the code stopped at 8 KiB | `request_parser.the_total_head_size_is_capped`, `a_header_line_between_8k_and_16k_is_accepted` |
| `errno` removed after `read`/`write` in `File` | The evaluation sheet makes post-I/O `errno` a grade-0 rule | `EIO` error path; `make compliance` notes |
| `getnameinfo`, `sysconf` and the `O(maxfd)` close loop removed | Functions outside the literal whitelist and per-CGI overhead | `Listener_test` peer formatting, CGI integration suite |
| Dead code/helper duplication removed | Review findings: dead declarations, duplicated defaults/validators/path splits | `make check`, `make style` |
