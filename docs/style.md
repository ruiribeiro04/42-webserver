# Webserv — 42 Style Guide

Status: **normative for this repository**. Applied by the `v0.2.1-style`
refactor and enforced mechanically by `make style` (`tools/style_check.sh`).
Scope: mandatory part of `webserv` (strict C++98), with the bonus part following
the same rules. The refactor sequence that applied these rules is recorded in
`docs/PLAN.md`.

Normative words: **MUST**, **MUST NOT**, **SHOULD**, **MAY**.

---

## 1. Locked decisions

These come from the project owner and override personal preference.

1. **No project-defined namespaces.**
   - No `namespace` declarations, named or anonymous.
   - No `using namespace <ns>`.
   - No namespace aliases (`namespace http = webserv::http`).
   - No `using` declarations (`using std::string`); write `std::string`.
   - Use `static` functions in a `.cpp` for internal linkage instead of an
     anonymous namespace.
   - `std::` is always fully qualified. This is not a project namespace.

   The published 42 rule quoted by the owner forbids `using namespace <ns_name>`
   and `friend` (penalty `-42`). This project goes further and removes namespace
   declarations entirely, matching the reference repositories.

2. **No `friend`.** Never. Use public behaviour, parameters, or a small
   accessor instead.

3. **No `#pragma once`.** Every header uses an include guard:

   ```cpp
   #ifndef WEBSERV_URI_HPP
   # define WEBSERV_URI_HPP

   // ...

   #endif
   ```

4. **Allman braces.** Every block opens on its own line, including empty
   bodies. This is the norminette-like visual style requested.

5. **Tabs for indentation.** One tab per level; tab width is 4 columns for
   display. Spaces are only for alignment inside a line.

6. **Strict C++98.** No `auto`, `nullptr`, range-for, lambdas, `enum class`,
   `std::to_string`, `unordered_map`, `override`, `final`, or `<cstdint>` types.

7. **Green before commit.** `make check` must pass before every commit.
   Tests are never weakened to obtain green.

---

## 2. File layout

Recommended target (closest to `ptorrao-git/webserver`):

```text
webserv/
├── Makefile
├── headers/
│   ├── webserv.hpp          # aggregator: standard, POSIX, project headers
│   ├── Error.hpp
│   ├── ConfigError.hpp
│   ├── Str.hpp
│   ├── Buffer.hpp
│   ├── HttpStatus.hpp
│   ├── Mime.hpp
│   ├── PercentCodec.hpp
│   ├── Uri.hpp
│   ├── Query.hpp
│   ├── PathResolver.hpp
│   ├── HttpDate.hpp
│   ├── Socket.hpp
│   ├── PollSet.hpp
│   ├── Server.hpp           # config struct
│   ├── Location.hpp         # config struct
│   ├── Parser.hpp
│   ├── Client.hpp
│   ├── Request.hpp
│   ├── Response.hpp
│   ├── Router.hpp
│   ├── CgiHandler.hpp
│   └── Webserver.hpp
├── srcs/
│   ├── main.cpp
│   ├── Error.cpp
│   ├── ConfigError.cpp
│   ├── Str.cpp
│   ├── Buffer.cpp
│   ├── HttpStatus.cpp
│   ├── Mime.cpp
│   ├── PercentCodec.cpp
│   ├── Uri.cpp
│   ├── Query.cpp
│   ├── PathResolver.cpp
│   ├── HttpDate.cpp
│   ├── Socket.cpp
│   ├── PollSet.cpp
│   ├── Parser.cpp
│   ├── Client.cpp
│   ├── Request.cpp
│   ├── Response.cpp
│   ├── Router.cpp
│   ├── CgiHandler.cpp
│   └── Webserver.cpp
├── tests/
│   ├── unit/
│   ├── integration/
│   └── support/
├── configs/
│   ├── default.conf
│   └── eval/
├── www/
└── docs/
```

Rules:

- One class (or one tight config struct family) per `.hpp`/`.cpp` pair.
- File name matches the class: `Webserver.hpp` / `Webserver.cpp`.
- Headers are self-contained: include everything they use, except
  `webserv.hpp`.
- `webserv.hpp` is included by `.cpp` files only, never by another header.
- Tests mirror the class name: `Uri_test.cpp`.
- Do not put implementation in a header except small, non-trivial
  `static const` values; methods are defined in `.cpp`.
- `main.cpp` is the only file with `main`.

Alternatives considered and rejected: a flat repository root like
`thatideadude/webserv`, or keeping `src/` subdirectories and only removing
namespaces. `headers/` + `srcs/` was chosen because it keeps include paths flat
without putting sources at the root. The rest of this document is
layout-independent.

---

## 3. Naming

| Element | Rule | Example |
|---|---|---|
| Class / struct / enum type | `PascalCase` | `Webserver`, `HttpStatus`, `ClientState` |
| Function / method | `camelCase` | `parseHeaders`, `buildResponse` |
| Member variable | `_` + `camelCase` | `_readBuffer`, `_clientMaxBodySize` |
| Public struct field | `camelCase`, no underscore | `serverNames`, `clientMaxBodySize` |
| Constant | `UPPER_SNAKE_CASE` | `MAX_HEADER_SIZE`, `DEFAULT_TIMEOUT_MS` |
| Enum value | `UPPER_SNAKE_CASE` | `HTTP_OK`, `CLIENT_READING` |
| Macro | `UPPER_SNAKE_CASE` | `WEBSERV_URI_HPP`, `TEST` |
| Global variable | `g_` + `camelCase` | `g_shutdown` |
| File | matches type; `.hpp` / `.cpp` | `PollSet.hpp`, `PollSet.cpp` |
| Test | `<Type>_test.cpp` | `Uri_test.cpp` |
| Test helper | `Test` + `PascalCase` | `TestRandom`, `TestPipe` |

Header guard:

```text
WEBSERV_ + path from headers/ + _HPP
```

Examples: `headers/Uri.hpp` -> `WEBSERV_URI_HPP`;
`headers/http/Uri.hpp` -> `WEBSERV_HTTP_URI_HPP`; `headers/webserv.hpp` ->
`WEBSERV_WEBSERV_HPP`.

Rules:

- Class names are globally unique because there are no namespaces.
- Avoid abbreviations except well-known ones (`HTTP`, `URI`, `CGI`, `MIME`).
- No `k` prefix for constants; use `UPPER_SNAKE_CASE`.
- No Hungarian notation.
- Boolean names read as predicates: `isComplete`, `hasBody`, `shouldKeepAlive`.

---

## 4. Formatting

### 4.1 Braces: Allman

Braces always go on their own line, for functions, classes, control
statements, `try`, `catch`, `switch`, and even empty bodies.

```cpp
class Uri
{
public:
    Uri(void);
    Uri(const Uri &other);
    Uri &operator=(const Uri &other);
    ~Uri(void);

    const std::string &path(void) const;

private:
    std::string _path;
};
```

```cpp
int main(void)
{
    if (condition)
    {
        doSomething();
    }
    else
    {
        doOther();
    }

    for (std::size_t index = 0; index < count; ++index)
    {
        process(index);
    }

    return (0);
}
```

```cpp
Error::Error(const std::string &message) : _message(message)
{
}
```

Never:

```cpp
int get(void) const { return (_value); }   // forbidden
if (condition) { ... }                      // forbidden
```

### 4.2 Indentation and line length

- One tab per indentation level.
- Never mix tabs and spaces at the start of a line.
- 80 columns is the target; 80 is a hard limit except for:
  - `#include` lines;
  - string literals that cannot be split without changing behaviour;
  - URLs in comments.
- Use `typedef` to shorten long standard-library types when a declaration
  would exceed the limit.
- One statement per line.
- One blank line between functions and between logical blocks.
- No trailing whitespace.
- File ends with a newline.

### 4.3 Spacing

- Keyword and parenthesis: `if (condition)`, `while (condition)`,
  `for (...)`, `switch (value)`.
- Function call/definition: no space before `(`: `parseHeaders(buffer)`.
- Pointer/reference: space before `*`/`&`, no space after:
  `char *data`, `const std::string &value`.
- Binary operators have one space on each side.
- Comma: no space before, one space after.
- `return (value);` for value returns; `return ;` for void functions, matching
  the 42 visual idiom.
- `(void)` for functions with no parameters, in declarations and definitions:

  ```cpp
  Buffer(void);
  ~Buffer(void);
  std::size_t size(void) const;
  ```

- `(void)parameter;` to silence an intentionally unused parameter.
- No space between a function name and its argument list, including casts:
  `static_cast<int>(value)`.

### 4.4 Declarations

- Declare local variables at the top of the block, initialized.
- Loop variables may be declared in the `for` initializer.
- At most four parameters per function. Use a struct or split the function
  beyond that. The immutable `Location`/`ServerConfig` aggregate constructors
  are the documented exception: they mirror a validated config record and are
  called only by `ConfigParser`. New code should use a struct.
- Prefer `std::size_t` for sizes and indices; `int` only at system-call
  boundaries, converted once with `static_cast`.
- Use `NULL` for null pointers; `'\0'` for the NUL character.
- Use `bool`, `true`, `false`; no `int` as a boolean.

### 4.5 Comments

- English only.
- Explain **why**, not what. Do not narrate obvious code.
- No commented-out code.
- No debug prints in production code.
- A comment above a class/function states its contract and invariants.
- Keep comments inside the 80-column limit.

### 4.6 `switch`

```cpp
switch (state)
{
case CLIENT_READING:
    readRequest();
    break;
default:
    closeClient();
    break;
}
```

Cases align with the `switch` body; statements are one tab deeper. Always have
a `default` unless the enum is exhaustively handled and the compiler proves it.

---

## 5. Headers

- Every header MUST have an include guard; `#pragma once` is forbidden.
- Guard name follows the path rule above.
- No code before the guard except a top comment if necessary.
- Include order:
  1. the matching header (in `.cpp` only),
  2. C++ standard headers,
  3. POSIX/system headers,
  4. project headers.
- Blank line between groups.
- Use `<cstring>`/`<cstddef>`/`<cstdlib>` rather than C headers when the C++
  header exists.
- No `using` declarations.
- No `static` non-member functions in headers (internal linkage per TU is a
  bug); declare them in the `.cpp`.
- `webserv.hpp` is the aggregator:

  ```cpp
  #ifndef WEBSERV_WEBSERV_HPP
  # define WEBSERV_WEBSERV_HPP

  # include <string>
  # include <vector>
  // standard headers...

  # include <poll.h>
  # include <signal.h>
  // POSIX headers...

  # include "Error.hpp"
  # include "Buffer.hpp"
  // project headers...

  extern volatile sig_atomic_t g_shutdown;

  #endif
  ```

- `g_shutdown` is the only global variable. It is defined once in
  `srcs/Signals.cpp`, next to the handler that sets it, and declared `extern`
  in `headers/webserv.hpp`.

---

## 6. Classes and Orthodox Canonical Form

Every instantiable class defines, in this order:

```cpp
class Example
{
public:
    Example(void);
    Example(const Example &other);
    Example &operator=(const Example &other);
    ~Example(void);

    // public interface

private:
    // private helpers and data
};
```

Rules:

- `operator=` is self-assignment safe.
- Non-copyable classes (own a descriptor, process, or pointer) declare the copy
  constructor and assignment **private** and do not define them.
- Static-only utility classes (`Str`, `Mime`, `HttpStatus`, `PathResolver`,
  `PercentCodec`, `HttpDate`) have a private default constructor and private
  copy/assignment; they are never instantiated.
- Destructors and `what()` are declared `throw()` (C++98 `noexcept`).
- Value classes have a full, explicit OCF even if the compiler would generate
  it: `Uri`, `Query`, `Buffer`, `Error`, `SystemError`, `UriError`,
  `ConfigError`.
- Public data is allowed only in plain config structs (`Server`, `Location`);
  classes keep data private and expose behaviour, not raw state.
- Avoid setters/getters when a behaviour method is clearer (Tell, Don't Ask).
  Config structs are the deliberate exception: they are immutable after
  parsing.
- No `friend`.
- No virtual destructors unless the class is used polymorphically; `Error` is
  the exception because it has virtual `what()`.

---

## 7. Ownership, memory, and RAII

- No raw `new`/`delete` in application code. Objects are values, standard
  containers, or fixed slots in `Server`.
- Prefer values, `std::string`, `std::vector`, `std::map`.
- Socket descriptors are owned by `Socket`; disk descriptors by `File`.
  `PollSet`, `Server` and the CGI state machine use `int` as a poll key, never
  as ownership. A raw descriptor is never closed outside its owner.
- Pipes and child processes are owned by `CgiProcess`, which kills and reaps
  in its destructor.
- Every resource acquired in a constructor is released in the destructor.
- `Socket` is non-copyable; `PollSet` is non-copyable; `Client` and `Server`
  are non-copyable.
- No leaks: valgrind and ASan/UBSan are part of the gate.
- No `std::auto_ptr` in containers; write a small owner if needed.

---

## 8. Errors and system calls

### 8.1 Exceptions

- `Error` is the base; `SystemError` carries the errno value and its text;
  `UriError` and `ConfigError` are specific failures.
- Throw for programmer errors and per-request failures that a handler converts
  into an HTTP status.
- Catch by `const &`.
- `main` catches `const std::exception &` and `...`; nothing escapes.
- No exceptions from signal handlers.
- Per-request boundary catches `Error` and returns the mapped status (400 for
  `UriError`, 500 for unexpected).
- `what()` and destructors are `throw()`.

### 8.2 System-call boundary

POSIX descriptor calls live in `Socket`, `Listener`, `PollSet`, `File`,
`Directory`, `Signals`, `Clock` and `CgiProcess`. Higher layers (`Server`,
`Client`, handlers) see descriptors only as poll keys returned by those
owners; they never open, read or close one themselves.

Return-value contract:

| Result | Meaning |
|---|---|
| `> 0` | progress (bytes transferred / ready descriptors) |
| `0` | peer closed / timeout / nothing to do |
| `< 0` | fatal for that connection: close it |

`errno` rules:

- **Never** inspect `errno` after `read`, `recv`, `write`, or `send`.
  `< 0` closes the connection; `< 0` and `0` are both handled.
- `errno` is allowed after `socket`, `bind`, `listen`, `accept`, `poll`,
  `fcntl`, `fork`, `execve`, `waitpid`, `open`, `stat`, `opendir`, `readdir`,
  `closedir`, `pipe`, `dup`, `dup2`, `kill`, `signal`.
- `poll` retries on `EINTR`.
- `accept` on `EINTR` returns to the event loop; it does not loop inside the
  handler.
- `waitpid` uses `WNOHANG`; `EINTR` is retried or deferred without busy-looping.

### 8.3 C functions

Avoid C library functions. Allowed exceptions, documented in
`docs/compliance.md`:

- `std::strerror` only in `SystemError`;
- `std::time` / `std::gmtime` only in `HttpDate`;
- `std::remove` for DELETE (subject whitelist);
- POSIX functions explicitly allowed by the subject, centralized in the
  platform layer.

Forbidden: `printf`, `malloc`, `free`, `strcpy`, `strcat`, `strlen`, `atoi`,
`atol`, `memcpy`, `memset`, `bzero`, `sprintf`, `snprintf`.

---

## 9. HTTP rules

### 9.1 Protocol

- HTTP/1.1, keep-alive by default; `Connection: close` closes after the
  response.
- Chunked request decoding and chunked response encoding when the length is
  unknown.
- Request line: `METHOD SP request-target SP HTTP-version CRLF`.
- Origin-form targets (`/path?query`) are the normal form; absolute-form
  `http(s)://authority/path` is also accepted when its authority agrees with
  `Host`. The `*` target is rejected.
- HTTP/1.0: keep-alive only when the client asks for it.
- Pipelining: process requests sequentially from the read buffer; never
  interleave responses.

### 9.2 Limits and status

- Request line: 8 KiB; headers: 16 KiB total, 100 fields.
- Header field name/value grammar validated; obs-fold rejected.
- `Host` required for HTTP/1.1; missing/duplicate -> 400.
- `Content-Length` and `Transfer-Encoding: chunked` together -> 400.
- Body size limit from config; exceed -> 413.
- Status codes: 200, 201, 204, 206, 301, 302, 304, 400, 403, 404, 405, 408,
  409, 411, 413, 414, 431, 500, 501, 502, 503, 504, 505.
- Reason phrases follow RFC 9110; unknown codes are explicit.
- 204 and 304 never carry a body; HEAD never carries a body (bonus).
- 405 carries `Allow`.
- Error pages: configured `error_page` or the built-in HTML fallback.
- `Date` in IMF-fixdate; `Server` header; `Content-Length` or
  `Transfer-Encoding`; `Connection`.

### 9.3 URI and path safety

- Percent-decode **per segment**, after splitting on `/`; an encoded slash
  (`%2f`) never becomes a separator.
- Any `..` segment is rejected (decision D-13).
- `.` segments are dropped; empty segments are collapsed.
- Control characters (including NUL) are rejected after decoding.
- Path limit 4096 bytes; segment limit 255 bytes.
- `PathResolver::join` re-validates every segment (defence in depth).
- Directory traversal, encoded traversal, and NUL smuggling are covered by the
  adversarial test corpus.
- Serve only regular files; directories use `index` or `autoindex`.
- Symlinks are rejected: the final component by `lstat`/`O_NOFOLLOW`, and
  every intermediate directory by `File::isContained`, which walks the
  components below the configured root. The same guard covers reads, uploads,
  deletes and CGI execution; the adversarial tests cover an intermediate
  symlink.

### 9.4 Static files

- `stat` the target; 404 if missing, 403 if not readable, 405 if method not
  allowed.
- Stream regular files incrementally (64 KiB per event) so a large file never
  stalls small requests.
- No blocking disk I/O in the event loop; regular-file reads are chunked and
  budgeted.
- Correct `Content-Type` from the MIME table; default
  `application/octet-stream`.
- `Content-Length` from `stat`; `Last-Modified`/`ETag`/`Range` are bonus.

### 9.5 Uploads and DELETE

- `client_max_body_size` enforced before writing.
- `upload_store` path validated; filenames sanitized (no `/`, `..`, control
  chars, empty).
- `multipart/form-data` parsed safely; boundary validation.
- DELETE: 204/200 on success, 403/404/409 as appropriate; never delete outside
  the configured root.
- POST upload then GET round trip is an integration test.

### 9.6 Listeners and lifecycle

- Listeners via `getaddrinfo`, `SO_REUSEADDR`, non-blocking, `listen`.
- Duplicate `interface:port` is a fatal config error.
- A second instance on an already-bound port exits cleanly with a clear
  message; no `SO_REUSEPORT`.
- `SIGPIPE` ignored.
- `SIGINT`/`SIGTERM` set `g_shutdown` through `signal()` and write one byte to
  a self-pipe, so a blocked `poll()` wakes up immediately; the loop exits
  gracefully and closes every descriptor.
- Deadlines are monotonic milliseconds passed explicitly into `Client`, which
  keeps timeout tests deterministic.
- No fd leaks, no zombies, no crash under malformed input.

---

## 10. CGI rules

- Environment variables: `GATEWAY_INTERFACE`, `SERVER_PROTOCOL`,
  `REQUEST_METHOD`, `QUERY_STRING`, `CONTENT_LENGTH`, `CONTENT_TYPE`,
  `SCRIPT_NAME`, `SCRIPT_FILENAME`, `PATH_INFO`, `PATH_TRANSLATED`,
  `REMOTE_ADDR`, `REMOTE_PORT`, `SERVER_NAME`, `SERVER_PORT`,
  `SERVER_SOFTWARE`, `REDIRECT_STATUS` (PHP).
- `fork` + `execve`; `chdir` to the script directory; `dup2` stdin/stdout;
  close unused pipe ends and all unrelated descriptors.
- Non-blocking CGI pipes registered in `PollSet`.
- Request body de-chunked before being sent to CGI stdin.
- CGI output: headers until the blank line, optional `Status:` header, default
  200; `Location` -> 302; body streamed.
- Timeout with `kill` + `waitpid`; no zombies.
- CGI failure -> 502 or 500; never crash the server.
- Python, PHP, Perl interpreters available in the Nix shell; `php-cgi` path
  resolved explicitly.
- `cgi_tester` used locally and kept untracked.

---

## 11. Tests

- TDD: write the failing test first, then the minimal code, then refactor.
- Tests use only the public API; never `#define private public`.
- Deterministic: fixed seeds, no `sleep`, no wall-clock assertions.
- Unit tests use `pipe`/`socketpair`, not network ports; integration tests may
  bind ephemeral ports.
- One behaviour per test; names `<area>.<behaviour>`.
- Test helpers are global classes with `Test` prefix (`TestRandom`,
  `TestPipe`, `TestPipeGroup`); no test namespace.
- The test framework macros stay global (`TEST`, `CHECK`, `CHECK_EQ`,
  `CHECK_THROWS`).
- `make check` includes unit tests, integration tests, compliance, style, and
  valgrind smoke.
- `make test-san` runs ASan/UBSan.
- A failing test is never weakened. Fix the code or document a genuine test
  bug with justification.
- Phase 1 target is at least 120 cases; the current baseline is 118. Add two
  meaningful property tests during the refactor:
  - `Str::fromUnsigned` / `Str::parseUnsigned` round-trip over deterministic
    random values;
  - random safe URI segments through `Uri` / `PathResolver`.
- Integration tests cover the eval sheet scenarios: GET/POST/DELETE, upload,
  CGI, error pages, redirects, autoindex, keep-alive, pipelining, malformed
  requests, slow clients, multiple ports.

---

## 12. Build and tooling

- `Makefile` targets: `$(NAME)`, `all`, `clean`, `fclean`, `re`, `test`,
  `test-fast`, `test-san`, `check`, `check-relink`, `valgrind-smoke`,
  `compliance`, `style`, `dashboard`, `setup`.
- C++98, `-Wall -Wextra -Werror`, plus the strict set:
  `-Wshadow -Wconversion -Wsign-conversion -Wold-style-cast`
  `-Wnon-virtual-dtor -Woverloaded-virtual -Wcast-align -Wcast-qual`
  `-Wpointer-arith -Wfloat-equal -Wdouble-promotion -Wundef -Wpedantic`.
- No relink; `-MMD -MP` dependency files.
- `nix develop` provides gcc, make, python3, php/php-cgi, perl, nginx, siege,
  valgrind, lcov, cppcheck.
- No external libraries.
- `Makefile` is tracked; 42-provided binaries (`tester`, `cgi_tester`) are
  untracked.
- `tools/compliance.sh` audits forbidden calls, flags, errno, and untracked
  binaries.
- New `tools/style_check.sh` audits:
  - no `namespace`;
  - no `using namespace`, no `using` declarations, no namespace aliases;
  - no `friend`;
  - no `#pragma once`;
  - every `.hpp` has a matching `#ifndef`/`#define`/`#endif`;
  - no trailing whitespace;
  - no `std::cout`/`std::cerr`/`printf` in `srcs/`;
  - no `new`/`delete` in `srcs/` except the documented owners;
  - no forbidden C functions;
  - line length report.
  Start in report-only mode, then wire it into `make check` once the code is
  clean.
- `make dashboard` regenerates `docs/dashboard.html` from
  `docs/progress.json` and the JSON test report.

---

## 13. Git rules

- `main` is release; `dev` is integration; tags per phase.
- Conventional Commits: `type(scope): summary`.
- One cohesive module per commit; refactor commits do not change behaviour.
- Every commit is green under `make check` (pre-commit hook enforces unit
  tests; CI/check enforces the rest).
- Never rewrite tests to make a red commit green.
- Do not commit build artefacts, reports, binaries, or the 42 testers.
- Tag after the phase gate: `v0.2.1-style` for this refactor, then
  `v0.3-config`, etc.
- No force-push to `main`.

---

## 14. Baseline audit before the 42-style refactor (historical)

This table records the state at `18ec6c4`, before the refactor. Every **FAIL**
below is now closed and guarded by `make style`; the table is kept as the
rationale for the decisions in this document.

| Rule | Status | Evidence / action |
|---|---|---|
| No namespaces | **FAIL** | 52 `namespace webserv`, 28 `http`, 16 `util`, 8 `platform`, 4 `str`; 11 aliases in tests; `testfw` namespace; anonymous namespace in `runner.cpp`. Remove all. |
| No `using namespace` | PASS | none found. |
| No `using` declarations | PASS | none found. |
| No `friend` | PASS | none found. |
| No `#pragma once` | PASS | none found; guards already used. |
| Include guards | PASS | `#ifndef`/`#define` in every header. May rename after layout move. |
| Allman braces | **PARTIAL** | Most blocks are Allman, but inline test helpers and empty bodies use `{}` on one line. Full pass needed. |
| Tabs | PASS (verify) | Code is tab-indented; check for accidental leading spaces. |
| 80 columns | **PARTIAL** | Several declarations and tests exceed 80. Reflow. |
| `(void)` / `return (value);` | **FAIL** | Current style uses `()` and `return value;`. Adopt the 42 visual idiom if confirmed. |
| OCF | **PARTIAL** | `Uri`, `Query` lack explicit copy/assign/dtor; static classes need private copy/assign. Add. |
| Constants | **FAIL** | `kMaxPathLength`, `kMaxSegmentLength`, `kDefaultCompactThreshold`. Rename to `MAX_PATH_LENGTH`, `MAX_SEGMENT_LENGTH`, `DEFAULT_COMPACT_THRESHOLD`. |
| Class naming | **PARTIAL** | `Status` -> `HttpStatus`; `SocketFd` -> `Socket` (recommended). |
| Config structs | N/A | Phase 2; use plain `Server`/`Location` structs. |
| Aggregator header | **MISSING** | Add `webserv.hpp` with `g_shutdown`. |
| Debug prints | PASS | none in production. |
| No C functions | PASS with exceptions | `std::strerror`, `std::time`/`std::gmtime`, `std::remove` documented. |
| Tests | PASS (behaviour) | 118 tests; need 2 more for the 120 target; remove namespace aliases. |
| Style checker | **MISSING** | Add `tools/style_check.sh` and `make style`. |

Baseline: `make check` green, `make test-san` green, valgrind clean, 118/118
tests. The refactor added two property tests, bringing the suite to 120/120.

---

## 15. Refactor plan (executed)

The sequence below was executed as one style-only change on `dev`; it is kept
here as the record of how the rules were applied without changing behaviour.

### R0 — Freeze and branch (0.5 h)

- Confirm `git status` clean and `make check` green at `v0.2-core`.
- Create `refactor/42-style` from `dev`.
- Record the 118-test baseline.

Gate: baseline reproducible.

### R1 — Style checker in report mode (0.5–1 h)

- Add `tools/style_check.sh` and `make style` (report-only, not yet in `check`).
- Add checks for namespaces, `using`, `friend`, `#pragma once`, guards,
  trailing whitespace, debug prints, forbidden C functions, line length.
- Run it and save the first report.

Gate: script runs; no code changes required yet.

### R2 — Move to headers/ and srcs/ (1–1.5 h)

- `git mv` production files to `headers/` and `srcs/`.
- Update `Makefile` (`SRC_DIR`, `CPPFLAGS`), `tools/compliance.sh`,
  `tools/style_check.sh`, and test include paths.
- Namespaces remain for now; only paths change.
- Keep `tests/` where it is, with `-Iheaders`.

Gate: `make check` green with the new layout.

### R3 — Remove namespaces module by module (2–3 h)

Leaf-first, one commit per module, tests updated in the same commit:

1. `refactor(util): drop namespaces from Error, Buffer and Str`
   - `webserv::util::Error` -> `Error`
   - `webserv::util::SystemError` -> `SystemError`
   - `webserv::util::str::*` -> `Str::*` (see R4)
   - `webserv::util::Buffer` -> `Buffer`
2. `refactor(util): drop namespace from HttpDate`
3. `refactor(http): drop namespaces from status, MIME and percent codec`
   - `Status` -> `HttpStatus`, `Mime`, `PercentCodec`
4. `refactor(http): drop namespaces from URI, query and path resolver`
   - `Uri`, `Query`, `UriError`, `PathResolver`
5. `refactor(platform): drop namespaces from Socket and PollSet`
   - `SocketFd` -> `Socket`, `PollSet`
6. `refactor(tests): drop namespace aliases and testfw namespace`
   - global `TestRandom`, `TestPipe`, `TestPipeGroup`
   - remove anonymous namespace in `runner.cpp` (use `static`)

Rules for each commit:

- No behaviour change.
- Update all call sites and tests.
- `make check` green.
- No test weakening.

Gate: `grep -R "namespace" headers srcs tests` returns nothing (except
`std::` usage, which is not a declaration).

### R4 — Naming, OCF, constants, aggregator (1–1.5 h)

- Convert `Str` free functions into class static methods:
  `Str::trim`, `Str::toLowerAscii`, `Str::split`, `Str::parseUnsigned`,
  `Str::parseSize`, `Str::fromUnsigned`, etc.
- Add explicit OCF to `Uri`, `Query`; private copy/assign to static classes.
- Rename constants (`k...` -> `UPPER_SNAKE_CASE`).
- Rename `Status` -> `HttpStatus`; `SocketFd` -> `Socket`.
- Add `webserv.hpp` aggregator and `g_shutdown`; include it from `.cpp` files.
- Add `ConfigError` stub only when phase 2 starts; do not add dead code now.
- Add `typedef`s where long standard types break the 80-column rule.

Gate: `make check` green; `make style` report shows no namespace/using/friend
issues.

### R5 — Formatting pass (1.5–2.5 h)

- Apply Allman to every block, including empty bodies and inline test helpers.
- Enforce tabs, 80 columns, `(void)`, `return (value);`, pointer spacing,
  include order.
- Rename header guards to match the new paths.
- Remove `std::cout`/`std::cerr` from production if any remain; tests may print
  through the framework.
- Review each file; do not use a blind formatter that changes semantics.

Gate: `make style` clean; manual spot-check of every header and `.cpp`.

### R6 — Close the phase (0.5–1 h)

- Add the two missing property tests (120 total).
- Update `docs/style.md` with this rule set.
- Update `docs/PLAN.md` with decision D-15 (no namespaces, guards, Allman) and
  the refactor entry.
- Update `docs/progress.json` and regenerate the dashboard.
- Run `make check`, `make test-san`, `make style`, valgrind.
- Merge `refactor/42-style` into `dev`, then `--no-ff` into `main`.
- Tag `v0.2.1-style`.

Gate: all checks green; 120/120 tests; clean dashboard; tag created.

Total estimate: **6–9 h**. Phase 2 (config) starts only after R6.

---

## 16. Acceptance checklist

Run from the repository root inside `nix develop`:

```sh
make fclean
make check
make test-san
make style
```

Manual audit:

```sh
grep -RInE '\bnamespace\b' headers srcs tests        # expect no matches
grep -RInE 'using[[:space:]]+namespace' headers srcs tests
grep -RInE '^[[:space:]]*using[[:space:]]' headers srcs tests
grep -RInE '\bfriend\b' headers srcs tests
grep -RIn '#pragma once' headers srcs tests
grep -RInE 'std::cout|std::cerr|printf' srcs
grep -RInE '\b(new|delete)\b' srcs
grep -RIn '[[:blank:]]$' headers srcs tests
```

Checklist:

- [x] No project namespaces anywhere.
- [x] No `using namespace`, `using` declarations, or aliases.
- [x] No `friend`.
- [x] No `#pragma once`; every header has a matching guard.
- [x] Allman braces everywhere, including empty bodies.
- [x] Tabs only for indentation; lines <= 80 columns (documented exceptions).
- [x] OCF complete on all classes; non-copyable classes are private.
- [x] Constants are `UPPER_SNAKE_CASE`; no `k` prefix.
- [x] `Str`, `Mime`, `HttpStatus` etc. are classes with static methods.
- [x] `webserv.hpp` aggregator and `g_shutdown` exist.
- [x] 120 unit tests; `make check` and `make test-san` green.
- [x] Valgrind clean; no fd leaks.
- [x] `make style` and `make compliance` clean.
- [x] `docs/style.md`, `docs/PLAN.md`, `docs/progress.json` and dashboard
      updated.
- [x] `main` merged and `v0.2.1-style` tagged.

---

## 17. Open decisions and defaults

These defaults were adopted by the refactor. They remain the reference for new
code; changing one requires an update to this document.

| Decision | Default | Alternative |
|---|---|---|
| Layout | `headers/` + `srcs/` | flat root, or keep `src/` subfolders |
| Namespace policy | zero namespaces | single `webserv` namespace (not recommended) |
| Visual idiom | `(void)`, `return (value);` | idiomatic C++ `()`, `return value;` |
| Line length | 80 columns | 100 columns |
| Exceptions | keep internally, translate at boundaries | return codes like the reference repos |
| `PollSet` | keep the wrapper | fold `poll()` into `Webserver` |
| Class naming | PascalCase | lowercase like `ptorrao` |
| Enum values | `UPPER_SNAKE_CASE` | `PascalCase` |
| Test helpers | global `Test...` classes | keep a test-only namespace |
| `Status` name | `HttpStatus` | `Status` |
| `SocketFd` name | `Socket` | `SocketFd` |

Recommended: keep the defaults, especially zero namespaces, `headers/` +
`srcs/`, PascalCase, explicit OCF, and the `PollSet` wrapper (it is the only
place that calls `poll()` and it is unit-tested).

---

## Appendix A — Mapping current -> target

| Current | Target |
|---|---|
| `webserv::util::Error` | `Error` |
| `webserv::util::SystemError` | `SystemError` |
| `webserv::util::str::trim` | `Str::trim` |
| `webserv::util::str::toLowerAscii` | `Str::toLowerAscii` |
| `webserv::util::str::split` | `Str::split` |
| `webserv::util::str::parseUnsigned` | `Str::parseUnsigned` |
| `webserv::util::str::parseSize` | `Str::parseSize` |
| `webserv::util::str::fromUnsigned` | `Str::fromUnsigned` |
| `webserv::util::Buffer` | `Buffer` |
| `webserv::util::HttpDate` | `HttpDate` |
| `webserv::http::Status` | `HttpStatus` |
| `webserv::http::Mime` | `Mime` |
| `webserv::http::PercentCodec` | `PercentCodec` |
| `webserv::http::Uri` | `Uri` |
| `webserv::http::Query` | `Query` |
| `webserv::http::UriError` | `UriError` |
| `webserv::http::PathResolver` | `PathResolver` |
| `webserv::platform::SocketFd` | `Socket` |
| `webserv::platform::PollSet` | `PollSet` |
| `testfw::Random` | `TestRandom` |
| `testfw::Pipe` | `TestPipe` |
| `testfw::PipeGroup` | `TestPipeGroup` |

Future classes (phase 2+):

`Webserver`, `Parser`, `Server`, `Location`, `Client`, `Request`, `Response`,
`Router`, `CgiHandler`, `ConfigError`.

---

## Appendix B — Before/after examples

### Namespaces and aliases

Before:

```cpp
namespace webserv
{
namespace http
{

class Uri
{
public:
    explicit Uri(const std::string &target);
};

} // namespace http
} // namespace webserv
```

```cpp
namespace http = webserv::http;

http::Uri uri("/index.html");
```

After:

```cpp
class Uri
{
public:
    Uri(const std::string &target);
    Uri(const Uri &other);
    Uri &operator=(const Uri &other);
    ~Uri(void);

    const std::string &path(void) const;

private:
    std::string _path;
};
```

```cpp
Uri uri("/index.html");
```

### Utility namespace -> class

Before:

```cpp
namespace webserv
{
namespace util
{
namespace str
{

std::string trim(const std::string &value);
bool parseSize(const std::string &value, unsigned long &result);

} // namespace str
} // namespace util
} // namespace webserv
```

After:

```cpp
class Str
{
public:
    static std::string trim(const std::string &value);
    static bool parseSize(const std::string &value, unsigned long &result);

private:
    Str(void);
    Str(const Str &other);
    Str &operator=(const Str &other);
};
```

### Allman and empty body

Before:

```cpp
Buffer::Buffer() : _storage(), _consumed(0) {}
void Buffer::clear() { _storage.clear(); _consumed = 0; }
```

After:

```cpp
Buffer::Buffer(void) : _storage(), _consumed(0)
{
}

void Buffer::clear(void)
{
    _storage.clear();
    _consumed = 0;
}
```

### Header guard

Before:

```cpp
#ifndef WEBSERV_HTTP_URI_HPP
# define WEBSERV_HTTP_URI_HPP
// ...
#endif
```

After (flat `headers/` layout):

```cpp
#ifndef WEBSERV_URI_HPP
# define WEBSERV_URI_HPP

// ...

#endif
```

---

## 18. Known deviations accepted by review

These are deliberate exceptions, recorded so the document does not claim more
than the code proves:

- Plain data structs (`Token`, `Multipart::Part`, `PollSet::Ready`,
  `StaticHandler::CgiTarget`, parser-internal `Settings`/`Resolved`) expose
  public fields. They are value carriers, not behaviour objects.
- `Location`/`ServerConfig` take their validated record as a long constructor;
  `Request` takes the parsed fields, `CgiHandler::start` takes the CGI context,
  and `StaticHandler::handle` takes the resolved request/route/response. The
  four-parameter rule applies to new behaviour methods, not to these aggregate
  entry points.
- The client table and listener array are fixed slots, but `std::map`
  bookkeeping (`_clientSlots`, `_cgiInputs`, `_cgiOutputs`, `PollSet` positions)
  and socket buffers still allocate normally. There is no `new`/`delete`.
- `server_name` is parsed, validated and preserved, but virtual-host routing is
  out of scope: it does not select a server block.
- POST bodies are written to disk synchronously inside the request handler,
  bounded by `client_max_body_size`; static reads and CGI output are streamed
  in 64 KiB slices.
- `CgiProcess::terminate()` sends `SIGKILL` and then waits for the child; the
  wait is bounded in practice by the kill but is still a blocking call.
- `lstat`, `fstat` and `clock_gettime` are POSIX extensions; the subject's
  literal whitelist only names `stat` and no clock call. They are kept for
  symlink rejection, race-free metadata and a monotonic deadline, and are
  listed in `docs/compliance.md` rather than presented as whitelisted calls.
- The `File::isContained` walk is not an `openat` component walk: a local
  attacker racing the filesystem between `lstat` and `open` is outside the
  evaluated threat model.
