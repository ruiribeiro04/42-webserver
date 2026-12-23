# Manual HTTP transcripts

Raw sessions captured against `./webserv configs/eval/full.conf` with
`nc` (netcat). They are here as an evaluation aid; the automated suites cover
the same paths.

## GET with headers and body

```
$ printf 'GET / HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n' | nc -N 127.0.0.1 8080
HTTP/1.1 200 OK
Content-Type: text/html
Content-Length: 436
Date: Wed, 23 Dec 2026 19:38:37 GMT
Server: webserv/0.8
Connection: close

<!DOCTYPE html>
<html lang="en">
...
```

## HEAD keeps the length, drops the body

```
$ printf 'HEAD /style.css HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n' | nc -N 127.0.0.1 8080
HTTP/1.1 200 OK
Content-Type: text/css
Content-Length: 248
Date: Wed, 23 Dec 2026 19:38:37 GMT
Server: webserv/0.8
Connection: close

```

## Configured 404

```
$ printf 'GET /missing HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n' | nc -N 127.0.0.1 8080
HTTP/1.1 404 Not Found
Content-Type: text/html
Date: Wed, 23 Dec 2026 19:38:37 GMT
Server: webserv/0.8
Content-Length: 275
Connection: close

<!DOCTYPE html>
...
```

## Redirect

```
$ printf 'GET /old HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n' | nc -N 127.0.0.1 8080
HTTP/1.1 301 Moved Permanently
Location: /new.html
Content-Type: text/html; charset=utf-8
Date: Wed, 23 Dec 2026 19:38:37 GMT
Server: webserv/0.8
...
```

## Keep-alive and pipelining

Two requests on one connection; the first keeps the connection open, the
second closes it.

```
$ printf 'GET / HTTP/1.1\r\nHost: localhost\r\n\r\nGET /style.css HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n' | nc -N 127.0.0.1 8080
HTTP/1.1 200 OK
Content-Type: text/html
Connection: keep-alive
...
HTTP/1.1 200 OK
Content-Type: text/css
Connection: close
...
```

## Upload, retrieve, delete

```
$ printf 'POST /uploads/demo.txt HTTP/1.1\r\nHost: localhost\r\nContent-Length: 5\r\nConnection: close\r\n\r\nhello' | nc -N 127.0.0.1 8080
HTTP/1.1 201 Created
Content-Type: text/plain
Date: Wed, 23 Dec 2026 19:38:38 GMT
Server: webserv/0.8
Content-Length: 19
Connection: close

stored:
- demo.txt

$ printf 'GET /uploads/demo.txt HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n' | nc -N 127.0.0.1 8080
HTTP/1.1 200 OK
Content-Type: text/plain
Content-Length: 5
Date: Wed, 23 Dec 2026 19:38:38 GMT
Server: webserv/0.8
Connection: close

hello

$ printf 'DELETE /uploads/demo.txt HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n' | nc -N 127.0.0.1 8080
HTTP/1.1 204 No Content
Date: Wed, 23 Dec 2026 19:38:38 GMT
Server: webserv/0.8
Connection: close
```

## Malformed request

```
$ printf 'BROKEN\r\n\r\n' | nc -N 127.0.0.1 8080
HTTP/1.1 400 Bad Request
Content-Type: text/plain
Content-Length: 16
Connection: close

400 Bad Request
```

## CGI

```
$ curl -i 'http://127.0.0.1:8080/cgi-bin/hello.py?name=webserv'
HTTP/1.1 200 OK
Content-Type: text/plain
Transfer-Encoding: chunked
Date: Wed, 23 Dec 2026 19:38:00 GMT
Server: webserv/0.8
Connection: keep-alive

hello from cgi
method=GET
query=name=webserv
body=
```
