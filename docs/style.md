# Style and coding rules

Complements `rules.md` with the concrete decisions of this codebase. When in
doubt, readability wins: if a reviewer needs a comment to understand a
conversion, the conversion should be rewritten.

## Language level

Strict C++98. No `auto`, `nullptr`, range-for, `std::to_string`, `enum class`,
lambdas or `unordered_map`. Prefer standard containers and algorithms over
hand-rolled loops when it does not hurt clarity.

## Warnings

The build uses `-Wall -Wextra -Werror -Wshadow -Wconversion -Wsign-conversion
-Wold-style-cast -Wnon-virtual-dtor -Woverloaded-virtual -Wcast-align
-Wcast-qual -Wpointer-arith -Wfloat-equal -Wdouble-promotion -Wundef -Wpedantic`.

A warning is not silenced with a cast unless the cast is the correct
expression of intent. Never with a C-style cast, never with a pragma.

## Sizes, indices, counts

All of them are `std::size_t`.

```cpp
for (std::size_t index = 0; index < segments.size(); ++index)   // good
for (int index = 0; index < segments.size(); ++index)           // -Wconversion
```

Counts that leave the process (ports, timeouts, exit codes) use `int` at the
boundary and are converted once, with `static_cast`, where the system call is
made.

## Bytes and characters

- Read and write bytes as `unsigned char`; only convert to `char` when storing.
- Hex decoding returns `unsigned char`, never `char`.
- Case folding is manual ASCII (`A`-`Z`/`a`-`z`). `std::tolower` is
  locale-dependent and undefined for negative `char` values, so it is banned.

## System calls

All of them live in `src/platform/` (plus `handlers/Cgi.cpp` for the CGI
process). Nothing above that layer sees a raw descriptor.

Return values are interpreted once, at the boundary:

| Result | Meaning |
|---|---|
| `> 0` | progress (bytes transferred) |
| `0` | peer closed / nothing to do |
| `< 0` | fatal for that connection: drop it |

`errno` is **never** read after `read`/`recv`/`write`/`send`. It is allowed for
`socket`, `bind`, `poll` (`EINTR`), `fcntl`, `fork`, `execve`, `waitpid`.

## Ownership and OCF

- Classes that own a descriptor or a process: private copy constructor and
  private assignment, `swap` where it helps, release/reset accessors.
- Value classes: full Orthodox Canonical Form, self-assignment safe.
- No `new`/`delete` in application code; automatic storage and containers only.
- `const` on every method that does not mutate; parameters by `const &` when
  copying would be wasteful.

## Errors

`webserv::util::Error` is the base; `SystemError` carries `errno` and the
`strerror` text. Exceptions are thrown for programmer errors and for
per-request failures that a handler converts into an HTTP status; they never
escape `main`.

`what()` and destructors are declared `throw()` (the C++98 equivalent of
`noexcept`).

## Headers

- Self-contained: a header includes everything it uses.
- Include guards `WEBSERV_<AREA>_<NAME>_HPP`.
- No `using namespace` and no `using` declarations in headers.
- Include order: matching header, C++ standard, project.

## HTTP semantics

- Reason phrases follow RFC 9110.
- `204` and `304` never carry a body.
- Percent-decoding happens **per path segment**, after splitting on `/`, so an
  encoded slash can never become a separator.
- Any `..` segment is rejected.

## Tests

- Tests use only the public API.
- Support code (pipe helpers, deterministic PRNG) lives in `tests/unit/support/`.
- Deterministic: fixed seeds, no wall-clock assertions, no `sleep`.
- A failing test is never weakened; see `docs/test-policy.md`.

## Commits

Conventional Commits, one module per commit, only when `make check` is green.
