*This project has been created as part of the 42 curriculum by PLACEHOLDER1, PLACEHOLDER2.*

# webserv

An HTTP/1.1 server written from scratch in strict C++98, built around a
single non-blocking `poll()` loop.

## Description

webserv accepts connections on every configured `host:port`, parses requests
incrementally, serves static files, uploads and deletes files, runs CGI
scripts, and keeps connections alive with correct `Content-Length` or chunked
framing. The configuration language is a documented subset of nginx: server
blocks, `listen`, `server_name`, `root`, `index`, `autoindex`,
`client_max_body_size`, `error_page`, `allow_methods`, `return`,
`upload_store`, `cgi_ext` and `cgi_path`.

Everything that the evaluation checks is deliberate:

- one `poll()` drives listeners, clients, CGI pipes and the signal self-pipe;
- no `read`/`write` happens on an event-driven descriptor without readiness;
- no `errno` is inspected after `read`/`recv`/`write`/`send` to decide control
  flow (the server uses the return value and closes on any failure);
- every connection has a monotonic deadline and cannot wait forever;
- static files stream in 64 KiB slices and CGI output is chunked (or framed by
  the script's `Content-Length`), so a large transfer never stalls a small
  request;
- malformed input, broken CGI, timeouts, signals and permission errors are
  handled with the correct status and without leaking descriptors or zombies.

Bonus features: Python/PHP/Perl CGI on the same location, cookie-backed
sessions with `HttpOnly`/`Path`, and conditional GET (`Last-Modified`,
`ETag`, `If-None-Match` → 304).

## Instructions

### Requirements

- A C++98 compiler (`c++`), GNU make, and Python 3 for the integration and
  stress suites.
- The Nix flake pins the whole toolchain (gcc, python3, php/php-cgi, perl,
  curl, netcat, valgrind, siege, nginx, jq).

### Build and run

```sh
nix develop          # optional, recommended
make                 # builds ./webserv
./webserv            # uses configs/default.conf
./webserv path.conf  # uses an explicit configuration file
```

The default configuration listens on `127.0.0.1:8080`. Open
<http://127.0.0.1:8080/> or use `curl`.

### Tests

```sh
make test-fast   # unit tests (382)
make test        # unit tests + raw-socket integration suite (38)
make test-san    # the same under ASan/UBSan
make check       # build, no-relink, tests, compliance, style, valgrind
make stress      # fuzz corpus, slowloris, 10 MB upload, RSS, signals
make siege       # 10 s siege benchmark, 99.5 % availability gate
make selfcheck   # mandatory evaluation checklist
```

### Configuration

```
server {
    listen 127.0.0.1:8080;
    server_name localhost;
    root www;
    index index.html;
    client_max_body_size 1m;
    error_page 404 /errors/404.html;

    location / {
        autoindex off;
        allow_methods GET HEAD POST DELETE;
    }
    location /upload {
        upload_store www/uploads;
        allow_methods GET POST;
    }
    location /old {
        return 301 /new.html;
    }
    location /cgi-bin {
        cgi_ext .py .php .pl;
        cgi_path .py /usr/bin/python3;
        allow_methods GET POST;
    }
}
```

`configs/eval/full.conf` is a two-site configuration with static content,
uploads, an autoindex, a redirect, a custom 404 and CGI.

## Usage examples

```sh
curl -i http://127.0.0.1:8080/
curl -I http://127.0.0.1:8080/
curl -i -X POST --data-binary "hello" http://127.0.0.1:8080/uploads/hello.txt
curl -i http://127.0.0.1:8080/uploads/hello.txt
curl -i -X DELETE http://127.0.0.1:8080/uploads/hello.txt
curl -i -F "file=@www/files/readme.txt" http://127.0.0.1:8080/upload/
curl -i "http://127.0.0.1:8080/cgi-bin/hello.py?name=webserv"
curl -i "http://127.0.0.1:8080/cgi-bin/hello.php"
curl -i "http://127.0.0.1:8080/cgi-bin/hello.pl"
curl -c jar -b jar http://127.0.0.1:8080/cgi-bin/session.py
curl -i -H 'If-None-Match: "436-1766500000"' http://127.0.0.1:8080/
```

- Browser demo: `/` (index), `/files/` (autoindex), `/upload.html` (multipart
  form), `/cgi-bin/session.py` (cookie counter), `/old` (301), `/missing`
  (configured 404).
- CGI demo: `/cgi-bin/hello.py`, `/cgi-bin/hello.php`, `/cgi-bin/hello.pl`,
  `/cgi-bin/echo.py` (POST body), `/cgi-bin/env.py` (environment),
  `/cgi-bin/big.py` (streamed output).
- Caching: static responses carry `Last-Modified` and `ETag`; a matching
  `If-None-Match` returns 304 without a body.

## Resources

- RFC 9110 (HTTP semantics) and RFC 9112 (HTTP/1.1 message syntax).
- nginx documentation for `location`, `index`, `autoindex`, `error_page`,
  `client_max_body_size` and CGI conventions:
  <https://nginx.org/en/docs/>.
- `man 2 poll`, `man 2 socket`, `man 7 tcp`, `man 3 execve`, `man 2 waitpid`.
- The 42 webserv subject and evaluation sheet (`en.subject.pdf`).
- cppreference (C++98 subset) and the C++ Core Guidelines.
- Robert Love, *Linux System Programming* (file descriptors, `poll`, signals).

### AI usage

AI (an OpenCode coding assistant) was used as a pair-programming and review
tool. It helped draft the initial class skeletons, the C++98 unit-test
framework, parts of the HTTP parser and CGI state machine, the Python
integration/stress harnesses, and the documentation. Every change was
reviewed, compiled with the strict warning set, and validated by
`make check`, `make test-san`, `make stress`, `make siege` and the
compliance/style gates; tests were never weakened to make a build pass.

## Technical choices

- **One loop.** `PollSet` is the only `poll()` caller. Listeners, client
  sockets, CGI stdin/stdout and the signal self-pipe share the same call.
- **Fixed capacities, slot reuse.** `SERVER_MAX_LISTENERS` and
  `SERVER_MAX_CLIENTS` avoid per-connection object allocation (bookkeeping
  maps and socket buffers still allocate normally); C++98 has no move
  semantics, so owning sockets cannot live in standard containers without
  heap ownership.
- **Incremental parsing.** A request head is parsed line by line, the body
  limit comes from the matched location before any body byte is buffered, and
  `Content-Length`/chunked bodies are de-framed into the same `Request`.
- **Deadlines measure stalls.** The header deadline is absolute
  (slowloris); body and write deadlines restart on progress; CGI has an
  absolute 5 s deadline.
- **Conservative filesystem rules.** Paths are rebuilt from decoded segments,
  symlinks are refused, uploads never overwrite, DELETE removes regular files
  only.
- **Server-framed CGI.** A script `Content-Length` is honoured; HTTP/1.1
  without one uses chunked encoding and HTTP/1.0 uses EOF delimiting. A
  256 KiB high-water mark pauses a fast script for a slow client.
- **Conditional GET.** ETags are size+mtime validators; `If-None-Match`
  (strong, weak or `*`) produces a 304 before the file is streamed.

## Evaluation checklist

The mandatory items are tracked in `docs/progress.json` and verified by
`make selfcheck`:

- build flags, no relink, Makefile targets;
- single `poll()`, readiness-only I/O, no `errno` after I/O;
- configuration subsets, multiple sites, duplicate-listen rejection;
- static files, custom error pages, autoindex, redirects, method lists;
- POST uploads (multipart and raw), DELETE, body-size limit;
- CGI with GET/POST, chunked bodies, large output, timeouts and 502/504;
- robustness: fuzzing, slowloris, signals, fd/zombie/leak checks;
- README and documentation completeness.

Bonus: multiple CGI interpreters (Python/PHP/Perl), cookie sessions, and
ETag/Last-Modified/304 conditional GET; the integration suite covers all
three when the interpreters are available.

`docs/dashboard.html` is generated from `docs/progress.json` and shows the
live status, test counts and gate evidence.
