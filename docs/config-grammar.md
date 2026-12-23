# Configuration grammar

This is the exact configuration language accepted by `webserv` (phase 2). It
is a documented subset of nginx's syntax: enough for the mandatory part, small
enough to audit in one sitting.

## 1. Lexical rules

- Tokens are separated by spaces, tabs, `\r` or `\n`.
- `{`, `}` and `;` are single-character tokens.
- `#` starts a comment that ends at the next newline. A `#` inside a quoted
  word is literal.
- A word may be quoted with `"` or `'`, which allows spaces. Inside quotes a
  backslash escapes the next character literally (`\"`, `\\`, ...).
- Control characters (bytes below `0x20` and `0x7F`) are rejected, including
  inside quotes. Quoted words cannot span lines.
- Every token remembers its 1-based line and column. All errors are reported as
  `file:line:column: reason`.

## 2. Grammar

```
config            := server+
server            := "server" "{" server_directive* "}"
server_directive  := listen | server_name | root | index | autoindex
                   | allow_methods | client_max_body_size | upload_store
                   | error_page | cgi_ext | cgi_path | location
location          := "location" prefix "{" location_directive* "}"
location_directive := root | index | autoindex | allow_methods
                   | client_max_body_size | upload_store | error_page
                   | cgi_ext | cgi_path | return
prefix            := an absolute URI path ("/", "/api", "/upload/", ...)
return            := "return" redirect_code target ";"
```

`listen` and `server_name` are only valid at server level, `return` only inside
a location, and locations cannot nest.

## 3. Directives

| Directive | Arguments | Default | Notes |
|---|---|---|---|
| `listen` | `[host:]port` or `[v6]:port` | none | Required at least once. Port 1-65535. A bare port means `0.0.0.0`. Duplicate host:port anywhere in the file is fatal. |
| `server_name` | one or more names | empty | Lowercased. Letters, digits, `.`, `-`, `_`, `*`; duplicate names rejected. |
| `root` | path | `www` | Relative or absolute. No `..` segments. |
| `index` | one or more file names | `index.html` | Plain names, no `/`. The list replaces the inherited one. |
| `autoindex` | `on` or `off` | `off` | |
| `allow_methods` | one or more methods | `GET POST DELETE HEAD` | Uppercase only; unknown names and duplicates rejected. |
| `client_max_body_size` | size | `1m` | Same units as the subject: `k`, `m`, `g` (powers of 1024). `0` means "no body allowed". |
| `upload_store` | path | empty (uploads disabled) | No `..` segments. |
| `error_page` | status path | none | Status 400-599, path starts with `/`. Repeated statuses rejected. |
| `cgi_ext` | one or more `.ext` | none | Declares which extensions are executed as CGI in this block. Replaces the inherited list. |
| `cgi_path` | interpreter, or `.ext` interpreter | none | With one argument, the default interpreter for every declared extension; with two, a per-extension override. The interpreter must be an absolute path. |
| `return` | status target | none | Location only. Status 301/302/303/307/308. Target is an absolute path or an `http(s)://` URL. |

A scalar directive (`root`, `index`, `autoindex`, `allow_methods`,
`client_max_body_size`, `upload_store`) may appear at most once per block.
`error_page` may repeat with different statuses, `cgi_ext` and `cgi_path` may
repeat to build a map.

Every declared CGI extension must have an interpreter after inheritance is
resolved; `cgi_path` without any `cgi_ext` is an error too. This turns a
typo into a startup error instead of a 500 at request time.

## 4. Inheritance and matching

- A location inherits `root`, `index`, `autoindex`, `allow_methods`,
  `client_max_body_size`, `upload_store`, `error_page`, `cgi_ext` and
  `cgi_path` from its server. A directive in the location replaces the
  inherited value; `error_page` entries are merged by status (location wins).
- Locations inherit from the server, not from another location: `/api/v1` does
  not see directives declared in `/api`. This keeps the model flat and
  predictable.
- `ServerConfig::matchLocation()` returns the longest matching prefix, exactly
  like nginx: `/api` also matches `/apix`. When nothing matches, the server
  defaults are used (reported as a location with an empty prefix).
- Locations are resolved when the parser builds them, so `Location` is
  immutable and the router never walks a parent chain.

## 5. Validation and loading

`Config::loadFromFile()` refuses files larger than 1 MiB, then
`Config::loadFromString()` runs the lexer and the recursive-descent parser.
Both throw:

- `Error` when the file cannot be opened or read;
- `ConfigError` (`file:line:column: reason`) for every syntax or validation
  problem, so a malformed configuration never crashes the server.

Roots are syntax-validated here (non-empty, no control characters, no `..`
segments); existence and permissions are checked when the server starts, in
phase 3, because the unit suite uses synthetic roots.

`./webserv` with no argument loads `configs/default.conf`. A startup error is
printed as `webserv: <message>` and exits with status 1; a bad invocation exits
with status 2.

## 6. Example

```
server {
	listen 127.0.0.1:8080;
	server_name localhost;
	root www;
	index index.html;
	client_max_body_size 1m;
	error_page 404 /errors/404.html;

	location /upload {
		allow_methods GET POST DELETE;
		upload_store www/uploads;
		client_max_body_size 10m;
	}

	location /old {
		return 301 /new;
	}

	location /cgi-bin {
		cgi_ext .py .php .pl;
		cgi_path .py /usr/bin/python3;
		cgi_path .php /usr/bin/php-cgi;
		cgi_path .pl /usr/bin/perl;
		allow_methods GET POST;
	}
}
```

`configs/default.conf` is this example with a `location /` block;
`configs/invalid/` contains one fixture per rejection rule, all exercised by
the unit suite.
