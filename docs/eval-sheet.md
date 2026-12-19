# webserv — Evaluation sheet (transcription)

- **Source:** <https://www.42evalhub.com/common/webserv>
- **Marked:** `Last update: 09.2026` (newer than the subject, v24.1)
- **Status:** transcription of the evaluator's checklist, kept in the repo so the
  team can self-review against the same criteria. The authoritative copy is the
  one attached to the defence; this file is a reading aid.
- **Attachments referenced by the sheet:** `subject.pdf`, `tester`, `cgi_tester`.

Where the sheet is stricter than the subject, the sheet wins (see
"Differences worth noting" at the end).

---

## Introduction (evaluation etiquette)

- Remain polite, courteous, respectful and constructive.
- Work *with* the evaluated students to find issues; discuss and debate them.
- Accept that peers may have understood the scope differently; grade honestly.

## Guidelines

- Grade only work present in the evaluated students' Git repository.
- Verify the repository belongs to the students and the project is the expected
  one; `git clone` must be used in an empty folder.
- Check for malicious aliases used to fake content.
- Review together any scripts used to automate grading.
- If you have not done the project yourself, read the whole subject first.
- Flags exist for: empty repository, non-functioning program, Norm error,
  cheating (final grade 0, or -42 for cheating).
- **No segfault or unexpected termination is allowed** — otherwise grade 0.
  The evaluator should never need to edit a file except the configuration.
- Verify **absence of memory leaks** (leaks, valgrind, e_fence ...).

---

## Mandatory part

### README.md compliance check

Does the repository contain a `README.md` at its root, including all of:

- [ ] The first line is italicized and formatted **exactly** as:
      `This project has been created as part of the 42 curriculum by <login1>[, <login2>[, <login3>[...]]].`
- [ ] A **Description** section explaining the project's purpose and a brief
      overview.
- [ ] An **Instructions** section with compilation/installation/execution
      details.
- [ ] A **Resources** section listing references (documentation, tutorials,
      etc.) **and explaining how AI was used**, for which tasks and which parts
      of the project.

> If any required element is missing, **the grade is 0**.

### Check the code and ask questions

- [ ] Install Siege (`sudo apt-get install siege`).
- [ ] Ask for an explanation of the basics of an HTTP server.
- [ ] Ask which event mechanism is used: `poll()` (or `select()`, `epoll`,
      `kqueue`).
- [ ] Ask for an explanation of how `poll()` works.
- [ ] Ask whether **only one** `poll()` is used, and how `accept()` and client
      read/write are handled.
- [ ] The `poll()` must be in the main loop and check descriptors for **both
      reading and writing simultaneously** — otherwise **grade 0**, evaluation
      ends immediately.
- [ ] After `poll()`, I/O on event-driven descriptors (listening/client sockets,
      CGI pipes/FIFOs) must happen **only when readiness is indicated**. Reading/
      writing until `EAGAIN`/`EWOULDBLOCK` and returning to the loop is
      acceptable. The group must show the code path from `poll()` to client I/O.
- [ ] Search all `read`/`recv`/`write`/`send` on sockets and check that an error
      removes the client.
- [ ] Search all `read`/`recv`/`write`/`send` and check the return value is fully
      handled (checking only `-1` or only `0` is not enough; both must be
      handled).
- [ ] If `errno` is checked after `read`/`recv`/`write`/`send` — **grade 0**,
      evaluation ends immediately (`errno` may be logged, not used to drive
      control flow).
- [ ] Writing/reading event-driven descriptors (sockets, pipes/FIFOs, TTY, ...)
      without going through `poll()` is **strictly forbidden**. Regular disk
      files are exempt.
- [ ] Confirm that synchronous I/O on regular disk files (e.g. reading the
      configuration or small static files) does not stall the event loop.
- [ ] The project must compile without relinking issues; otherwise the
      *Invalid compilation* flag.
- [ ] If any point is unclear or incorrect, evaluation stops.

### Configuration

In the configuration file, check that the following can be done and test the
result:

- [ ] Look up the HTTP status code list. If any status codes are incorrect, no
      points are awarded for them.
- [ ] Set up **multiple websites on different interfaces and ports**.
- [ ] Set up a **default error page** (try modifying the 404 page).
- [ ] **Limit the client request body size**, e.g.
      `curl -X POST -H "Content-Type: plain/text" --data "BODY IS HERE ..."`
      with a body shorter/longer than the limit.
- [ ] Set up **routes on a server to different directories**.
- [ ] Set up a **default file** served when requesting a directory.
- [ ] Set up a **list of accepted methods** for a route (e.g. try DELETE with
      and without permission).

### Basic checks

Using telnet, curl and pre-prepared files, demonstrate:

- [ ] `GET`, `POST` and `DELETE` work.
- [ ] `UNKNOWN` requests do not crash the server.
- [ ] Every test returns the appropriate status code.
- [ ] Upload files to the server and retrieve them.

### Check CGI

- [ ] The server works correctly with CGI.
- [ ] CGI runs in the correct directory for relative-path file access.
- [ ] CGI is tested with **GET** and **POST** (with the students' help).
- [ ] CGI files **containing errors** are tested (e.g. infinite loop, syntax
      error) to confirm error handling. The server must never crash and an error
      must be displayed.

### Check with a browser

- [ ] Use the team's browser, open the network tab, connect to the server.
- [ ] Inspect request and response headers.
- [ ] It serves a **fully static website**.
- [ ] Try an incorrect URL.
- [ ] Try to **list a directory**.
- [ ] Try a **redirected URL**.
- [ ] Try anything else.

### Port issues

- [ ] Configure multiple interfaces/ports providing different websites and check
      in the browser.
- [ ] Configure multiple websites on the **same `interface:port`** — this must be
      an **error**, unless virtual hosts are implemented. Both approaches are
      valid if consistent.
- [ ] Launch **several `webserv` processes at the same time** with different
      configs sharing `interface:port`. Does it work? If so, ask why. Behaviour
      must be coherent and must not crash.

### Siege & stress test

- [ ] Run stress tests with Siege.
- [ ] **Availability above 99.5%** for a simple GET on an empty page with
      `siege -b`.
- [ ] No memory leaks (process memory must not grow indefinitely).
- [ ] No hanging connections.
- [ ] Siege can run **indefinitely** without restarting the server.
- [ ] Limit connections per second sensibly with `-c`, `-d`, `-r`; agree the
      parameters with the students for a fair assessment.

---

## Bonus part

> Evaluated **only** if the mandatory part is fully completed and all error
> handling correctly manages unexpected or improper usage. If any mandatory
> point failed, bonus points are ignored entirely.

- [ ] **Cookies and sessions** — there is a functional session and cookie system
      on the web server.
- [ ] **CGI** — the web server supports **multiple CGI systems**.

---

## Differences worth noting (sheet vs subject v24.1)

| Topic | Subject | Eval sheet (09.2026) | What we do |
|---|---|---|---|
| `errno` after I/O | "strictly forbidden to *adjust behaviour*" | "may be logged, not used to drive control flow"; reading until `EAGAIN` explicitly acceptable | One syscall per event, zero `errno` after I/O (stricter, unambiguous) |
| Duplicate `interface:port` | not stated | must be a config error unless virtual hosts exist | validator rejects duplicates at startup |
| Second instance on a taken port | not stated | behaviour must be coherent, no crash | clean bind error, message, exit 1 |
| Synchronous file I/O | not stated | config/small static files must not stall the loop | bounded per-cycle reads, 50 MB concurrency test |
| Return values of I/O | not stated | `-1` **and** `0` must both be handled | explicit `>0` / `0` / `<0` handling per call |
| Memory leaks | not stated | leaks = flag | valgrind + ASan on every gate |
| Siege | "stress test your server" | availability ≥ 99.5%, indefinite runs | `make siege` with RSS/fd monitoring |

Also relevant from the sheet's attachments list: the school provides `tester`
and `cgi_tester`, so they are **not** part of the repository.
