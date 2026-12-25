#!/usr/bin/env bash

set -u
binary=${1:-./webserv}
failed=0

report()
{
	if [ -z "$1" ]; then
		echo "ok   $2"
	else
		echo "FAIL $2:" $1
		failed=1
	fi
}

allowed="execve pipe strerror gai_strerror errno dup dup2 fork socketpair
	htons htonl ntohs ntohl select poll epoll_create epoll_ctl epoll_wait
	socket accept listen send recv shutdown chdir bind connect getaddrinfo
	freeaddrinfo setsockopt getsockname getprotobyname fcntl close read write
	waitpid kill signal access stat open opendir readdir closedir"
standard="exit memset memcpy memmove memcmp memchr strlen remove time gmtime
	strftime tolower toupper iscntrl"

used=$(nm -u "$binary" | awk '{print $2}' | grep '@GLIBC' | sed 's/@.*//' \
	| grep -v '^_' | sort -u)
report "$(comm -23 <(echo "$used") \
	<(printf '%s\n' $allowed $standard | sort -u))" "only allowed functions"

report "$(grep -rnE '\bpoll\(' srcs --include=*.cpp | tail -n +2)" "exactly one call to poll()"

report "$(grep -rnw errno srcs | grep -vE 'srcs/network/(Socket|Server).cpp')" \
	"errno is never used after read, write, recv or send"

report "$(grep -rnE '\b(recv|send|read|write)\(' srcs --include=*.cpp \
	| grep -vE '[.:](read|write)\(' \
	| grep -vE 'srcs/(network/(Client|ResponseSender)|cgi/CgiProcess|http/Upload).cpp')" \
	"read, write, recv and send are called in four files only"

report "$(grep -rnw 'fork' srcs --include=*.cpp \
	| grep -v 'srcs/cgi/CgiProcess.cpp')" "fork() only for CGI"

report "$(make -q >/dev/null 2>&1 || echo 'make has something to do')" \
	"no relinking"

exit $failed
