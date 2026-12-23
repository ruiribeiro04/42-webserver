#ifndef WEBSERV_TEST_SOCKET_HPP
# define WEBSERV_TEST_SOCKET_HPP

# include <cstring>
# include <stdexcept>
# include <string>

# include <stdint.h>

# include <arpa/inet.h>
# include <netinet/in.h>
# include <poll.h>
# include <sys/socket.h>
# include <unistd.h>

# include "Socket.hpp"

// One connected socketpair: first() is non-blocking (like an accepted socket),
// second() stays blocking so tests can write and read without retry loops.
class TestSocketPair
{
public:
	TestSocketPair(void) : _first(), _second()
	{
		int	fds[2];

		if (::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) != 0)
		{
			throw std::runtime_error("socketpair() failed");
		}
		_first.reset(fds[0]);
		_second.reset(fds[1]);
		_first.setNonBlocking();
	}

	~TestSocketPair(void)
	{
	}

	Socket	&first(void)
	{
		return (_first);
	}

	Socket	&second(void)
	{
		return (_second);
	}

private:
	TestSocketPair(const TestSocketPair &other);
	TestSocketPair &operator=(const TestSocketPair &other);

	Socket	_first;
	Socket	_second;
};

// Blocking TCP connection to 127.0.0.1:port.
inline void	connectToLoopback(int port, Socket &result)
{
	const int	fd = ::socket(AF_INET, SOCK_STREAM, 0);

	if (fd < 0)
	{
		throw std::runtime_error("socket() failed");
	}
	Socket				candidate(fd);
	struct sockaddr_in	address;

	std::memset(&address, 0, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_port = htons(static_cast<uint16_t>(port));
	address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if (::connect(fd, reinterpret_cast<const struct sockaddr *>(&address),
			static_cast<socklen_t>(sizeof(address))) != 0)
	{
		throw std::runtime_error("connect() failed");
	}
	result.swap(candidate);
}

// Blocking send of a whole string.
inline void	sendAll(int fd, const std::string &data)
{
	std::size_t	sent = 0;

	while (sent < data.size())
	{
		const ssize_t	count = ::send(fd, data.data() + sent,
				data.size() - sent, 0);

		if (count <= 0)
		{
			throw std::runtime_error("send() failed");
		}
		sent += static_cast<std::size_t>(count);
	}
}

// Reads until EOF and returns everything that arrived. Polls first so a bug
// fails the test instead of blocking it forever.
inline std::string	readUntilEof(int fd)
{
	std::string	received;
	char		buffer[4096];

	for (;;)
	{
		struct pollfd	entry;

		entry.fd = fd;
		entry.events = POLLIN;
		entry.revents = 0;
		const int	ready = ::poll(&entry, 1, 5000);

		if (ready == 0)
		{
			throw std::runtime_error("readUntilEof() timed out");
		}
		if (ready < 0)
		{
			throw std::runtime_error("poll() failed");
		}
		const ssize_t	count = ::read(fd, buffer, sizeof(buffer));

		if (count < 0)
		{
			throw std::runtime_error("read() failed");
		}
		if (count == 0)
		{
			return (received);
		}
		received.append(buffer, static_cast<std::size_t>(count));
	}
}

// Reads at least `wanted` bytes, polling with a hard timeout so a bug fails
// the test instead of blocking it forever. Returns everything read so far.
inline std::string	readAtLeast(int fd, std::size_t wanted)
{
	std::string	received;
	char		buffer[4096];

	while (received.size() < wanted)
	{
		struct pollfd	entry;

		entry.fd = fd;
		entry.events = POLLIN;
		entry.revents = 0;
		const int	ready = ::poll(&entry, 1, 5000);

		if (ready == 0)
		{
			throw std::runtime_error("readAtLeast() timed out");
		}
		if (ready < 0)
		{
			throw std::runtime_error("poll() failed");
		}
		const ssize_t	count = ::read(fd, buffer, sizeof(buffer));

		if (count <= 0)
		{
			throw std::runtime_error("connection closed too early");
		}
		received.append(buffer, static_cast<std::size_t>(count));
	}
	return (received);
}

#endif
