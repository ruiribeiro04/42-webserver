#include "network/Socket.hpp"

#include "utils/Text.hpp"

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <string>

#include <fcntl.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>

bool setNonBlocking(int fd)
{
	return fcntl(fd, F_SETFL, O_NONBLOCK) != -1;
}

bool setCloseOnExec(int fd)
{
	return fcntl(fd, F_SETFD, FD_CLOEXEC) != -1;
}

static struct addrinfo *resolve(const ListenAddress &address)
{
	const std::string port = toString(static_cast<unsigned long>(address.port));
	struct addrinfo hints;
	struct addrinfo *result = NULL;

	std::memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;

	const int error = getaddrinfo(address.host.c_str(), port.c_str(), &hints, &result);

	if (error != 0)
		throw std::runtime_error("cannot resolve " + address.host + ": " + gai_strerror(error));
	return result;
}

static bool startListening(int fd, const struct addrinfo &info)
{
	const int enabled = 1;

	return setNonBlocking(fd) && setCloseOnExec(fd) &&
		setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled)) == 0 &&
		bind(fd, info.ai_addr, info.ai_addrlen) == 0 && listen(fd, SOMAXCONN) == 0;
}

int openListeningSocket(const ListenAddress &address)
{
	struct addrinfo *info = resolve(address);
	const int fd = socket(info->ai_family, info->ai_socktype, info->ai_protocol);
	const bool isListening = fd != -1 && startListening(fd, *info);
	const std::string reason = std::strerror(errno);

	freeaddrinfo(info);
	if (!isListening)
	{
		if (fd != -1)
			close(fd);
		throw std::runtime_error("cannot listen on " + address.toString() + ": " + reason);
	}
	return fd;
}
