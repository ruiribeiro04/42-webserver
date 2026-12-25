*This project has been created as part of the 42 curriculum by vde-maga, ruiferna.*

# webserv

## Description

webserv is an HTTP/1.1 server written in C++98, without external libraries. A
normal browser can use it to visit a static website, upload and delete files,
and run CGI scripts.

One process with one thread serves every client. It never waits for a single
client: `poll()` tells it which sockets and pipes are ready, it does one small
step for each of them, and it asks `poll()` again.

What it supports:

| | |
|---|---|
| Methods | `GET`, `HEAD`, `POST`, `DELETE` |
| Static site | files, index files, directory listing, redirects, custom error pages |
| Uploads | HTML forms (`multipart/form-data`) and plain bodies |
| CGI | any interpreter, chosen by file extension, with a time limit |
| HTTP | keep-alive, chunked requests, `Expect: 100-continue`, `ETag` |
| Configuration | several sites on several addresses, with rules per location |
| Bonus | cookies and sessions (demo script), several CGI types |

What it does not support, on purpose: virtual hosts, IPv6, HTTPS.

## Instructions

```sh
make                              # builds ./webserv
./webserv                         # uses configs/default.conf
./webserv configs/two-sites.conf  # any other configuration
```

Then open <http://127.0.0.1:8080/>. Ctrl-C stops the server.

`make clean`, `make fclean` and `make re` do what they always do. The CGI demos
need `python3`, `php-cgi` and `perl` in `/usr/bin`; change the `cgi_path` lines
of the configuration if yours are somewhere else.

### Try it

```sh
curl -i http://127.0.0.1:8080/
curl -i http://127.0.0.1:8080/missing                      # custom 404
curl -i http://127.0.0.1:8080/old                          # redirect
curl -i --data-binary @README.md http://127.0.0.1:8080/uploads/copy.md
curl -i -F "file=@README.md" http://127.0.0.1:8080/upload  # like a form
curl -i -X DELETE http://127.0.0.1:8080/uploads/copy.md
curl -i "http://127.0.0.1:8080/cgi-bin/hello.py?name=you"
curl -i -c jar -b jar http://127.0.0.1:8080/cgi-bin/session.py
```

### Tests

`make test` runs the unit and the integration tests (Python 3 is needed).
[tests/README.md](tests/README.md) describes the others: sanitizers, stress,
siege and the subject rules.

## Project structure

| Directory | Contents | Start with |
|---|---|---|
| `srcs/config` | the configuration file, turned into plain structs | `ServerConfig.hpp` |
| `srcs/network` | the `poll()` loop and the life of a connection | `Server.cpp`, `Client.cpp` |
| `srcs/http` | requests, responses, files and uploads | `RequestParser.cpp`, `RequestHandler.cpp` |
| `srcs/cgi` | the child process, its pipes and its environment | `CgiProcess.cpp` |
| `srcs/utils` | small helpers for text and paths | |

Headers have the same layout in `includes/`.

[docs/](docs/00-START-HERE.md) is a study guide in Portuguese: reading order,
diagrams, step-by-step traces, questions for the defence and exercises.

## Technical choices

- **One `poll()`, one list.** The list of descriptors is rebuilt before every
  `poll()` by asking each client what it is waiting for. Nothing has to be kept
  in sync, and `poll()` reads the whole list anyway.
- **One owner per resource.** `Server` owns the listening sockets and the
  clients. Each `Client` owns its socket, its buffers, the file it is sending
  and its CGI process. Deleting a `Client` releases everything.
- **One way to fail.** Any mistake in a request throws `HttpError(status)`,
  which `Client::handleEvents()` turns into an error page. Any other exception
  costs one connection, never the server.
- **CGI output is collected before answering.** The final size is known, so the
  answer is a normal one, and a script that fails can still become a 502. The
  price is memory, limited to 128 MB per script and shared fairly between
  scripts: above 256 MB in total, only the oldest and the small ones are read.

## Resources

- [RFC 9110](https://www.rfc-editor.org/rfc/rfc9110) (HTTP semantics) and
  [RFC 9112](https://www.rfc-editor.org/rfc/rfc9112) (HTTP/1.1)
- [RFC 3875](https://www.rfc-editor.org/rfc/rfc3875) (CGI)
- [nginx documentation](https://nginx.org/en/docs/), to compare behaviour
- `man 2 poll`, `man 2 socket`, `man 7 socket`, `man 2 accept`, `man 2 fork`,
  `man 2 execve`, `man 7 pipe`
- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/)
- [cppreference](https://en.cppreference.com/), reading only what exists in C++98

### Use of AI

AI was used extensively in this project, for code, tests and documentation:

- **First version** (see the Git history up to `v1.1`): an OpenCode assistant
  helped to write the classes, the HTTP parser, the CGI code, the tests and the
  documentation.
- **This version**: that code was too complex to be explained with confidence,
  so Claude (Opus 5.6) rebuilt it. It proposed the architecture and wrote the
  current code, the tests, this file and the study guide in `docs/`. DeepSeek
  V4.1 Flash was used to inspect the old code and to study other public webserv
  projects, from which ideas were compared but no code was copied. Claude
  (Sonnet 5.6) reviewed the result.

The guide in `docs/` exists so that the authors can learn, question and defend
every part of the code.
