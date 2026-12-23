# CGI

`CgiHandler` runs scripts for locations that declare a CGI extension. The
event loop never blocks on a child: both pipes are registered in the same
`poll()` as the sockets, and the request body is pumped into stdin while the
response is read from stdout.

## Configuration

```
location /cgi-bin {
    cgi_ext .py .php .pl;
    cgi_path .py /usr/bin/python3;
    cgi_path .php /usr/bin/php-cgi;
    cgi_path .pl /usr/bin/perl;
    allow_methods GET POST;
}
```

- `cgi_ext` lists the extensions that belong to the location.
- `cgi_path <ext> <program>` maps one extension to its interpreter; a
  `cgi_path` without an extension sets the default for the location.
- The interpreter must be an absolute path (except for the self-executing
  case below), because the child `chdir`s into the script's directory before
  `execve`.
- A file with no configured extension but with the execute bit set, inside a
  location that declares `cgi_ext`, is executed directly. That is how the
  provided `cgi_tester` can be dropped in without renaming it; the file's own
  shebang or ELF header decides the runtime. Renaming it to `tester.cgi` and
  pointing `cgi_path .cgi /absolute/path/to/tester.cgi` also works.

## Execution

1. Two pipes are created and the child is forked.
2. The pipe ends carry `FD_CLOEXEC` before the fork; in the child, stdin and
   stdout are the `dup2` copies, the working directory becomes the script's
   directory, and `execve` runs the interpreter with the script basename as
   `argv[1]`. `execve` closes every inherited server descriptor automatically,
   so a CGI never inherits a listener or another client.
3. The parent keeps the other ends non-blocking and registers them in
   `poll()`. The request body (already de-chunked by the parser) is written to
   stdin; the pipe is closed at the end so scripts reading until EOF finish.
4. stdout is read in 64 KiB slices. The header block ends at `\r\n\r\n` (a
   bare `\n\n` is tolerated) and is capped at 8 KiB. `Status: 404 Not Found`
   sets the status; other fields are forwarded, duplicates included, so
   multiple `Set-Cookie` headers survive. A script `Content-Length` is
   honoured and caps the body; `Transfer-Encoding` and `Connection` from the
   script are ignored because the server owns framing.
5. Without a script `Content-Length`, an HTTP/1.1 response is forwarded as
   chunks. An HTTP/1.0 response is EOF-delimited (no chunking, no
   `Content-Length`, `Connection: close`). If more than 256 KiB is queued for
   a slow client, the child's stdout is removed from the poll set until the
   queue drains, so a fast script cannot exhaust memory.
6. At EOF the server sends the terminating zero chunk only for a chunked
   response, reaps the child with `waitpid`, and returns the connection to
   keep-alive. A script that promised more bytes than it wrote closes the
   connection instead of pretending the response is complete.

## Environment

`GATEWAY_INTERFACE`, `SERVER_SOFTWARE`, `SERVER_PROTOCOL`, `SERVER_NAME`,
`SERVER_PORT`, `REQUEST_METHOD`, `REQUEST_URI`, `QUERY_STRING`,
`DOCUMENT_ROOT`, `SCRIPT_NAME`, `SCRIPT_FILENAME`, `PATH_INFO`,
`PATH_TRANSLATED`, `REMOTE_ADDR`, `REMOTE_PORT`, `CONTENT_LENGTH`,
`CONTENT_TYPE`,
`REDIRECT_STATUS` (for `php-cgi`), a fixed `PATH`, and one `HTTP_*` variable
for every request header except the framing ones. Duplicate headers are
joined with `", "`.

`PATH_INFO` is empty: paths are mapped to files, not split around a script.

`SCRIPT_FILENAME` is the absolute script path when the configured root is
absolute. With a relative root the child has already `chdir`ed into the
script directory, so the basename is sent instead (php-cgi resolves it against
the working directory); `SCRIPT_NAME` always keeps the request path.

## Multiple interpreters

One location can map several extensions:

```
location /cgi-bin {
    cgi_ext .py .php .pl;
    cgi_path .py /usr/bin/python3;
    cgi_path .php /usr/bin/php-cgi;
    cgi_path .pl /usr/bin/perl;
}
```

`configs/eval/cgi-multi.conf` is the evaluation version of that block, and the
integration suite detects `php-cgi` and `perl` with `shutil.which` and tests
all three interpreters when they are present. `hello.php` and `hello.pl` in
`www/cgi-bin/` are minimal demos.

## Failures

- A script that exits without a header block, or writes a header line without
  a colon, is answered with `502 Bad Gateway`.
- A script that runs longer than `Client::CGI_TIMEOUT_MS` (5 s) is killed with
  `SIGKILL`, reaped, and answered with `504 Gateway Timeout` if no headers
  were sent yet; after the headers are on the wire the connection is closed.
- A pipe read or write failure is fatal for that exchange: before the headers
  it becomes `502 Bad Gateway`, afterwards the connection is closed. It is
  never silently mistaken for EOF.
- Every path that drops a CGI (timeout, client hangup, server shutdown) kills
  and reaps the child, so the process table never collects zombies.

## Demo scripts

`www/cgi-bin/` contains Python scripts used by the manual checks and the
integration suite: `hello.py` (environment), `echo.py` (POST body),
`big.py` (2 MiB stream), `sleep.py` and `loop.py` (timeout), `bad.py` (502),
`redirect.py` (CGI `Status:`/`Location`), `teapot.py` (custom status).

The provided `cgi_tester` is a dynamically linked Go binary; this NixOS
development host cannot execute it directly (no generic ELF loader). It runs
on the evaluation host, and the server treats it like any other
self-executing CGI described above.

## Cookies and sessions

The server forwards `Cookie` into the CGI environment (`HTTP_COOKIE`) and all
`Set-Cookie` headers the script emits, preserving duplicates.
`www/cgi-bin/session.py` shows a
complete round trip: it issues `sid` with `Path=/; HttpOnly; SameSite=Lax`,
keeps a visit counter in `www/uploads/sessions/`, and increments it on the
next request. Open `/cgi-bin/session.py` twice, or use a cookie jar:

```sh
curl -c jar -b jar http://127.0.0.1:8080/cgi-bin/session.py
```
