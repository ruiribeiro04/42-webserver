#define _POSIX_C_SOURCE 200809L

#include "Listener.hpp"
#include "Error.hpp"
#include "Str.hpp"

# include <cerrno>
# include <cstring>
# include <string>

# include <netdb.h>
# include <netinet/in.h>
# include <sys/socket.h>
# include <unistd.h>

static const int	LISTEN_BACKLOG = 128;

static void	fillPeer(const struct sockaddr_storage &address,
	socklen_t length, std::string &peerHost, int &peerPort)
{
	char			host[NI_MAXHOST];
	char			service[NI_MAXSERV];
	unsigned long	port = 0;

	peerHost.clear();
	peerPort = 0;
	if (::getnameinfo(reinterpret_cast<const struct sockaddr *>(&address),
			length, host, sizeof(host), service, sizeof(service),
			NI_NUMERICHOST | NI_NUMERICSERV) != 0)
	{
		return;
	}
	peerHost = host;
	if (Str::parseUnsigned(service, port))
	{
		peerPort = static_cast<int>(port);
	}
}

Listener::Listener(void) : _socket(), _address(), _port(0)
{
}

Listener::Listener(const Listen &address)
	: _socket(), _address(), _port(0)
{
	open(address);
}

Listener::~Listener(void)
{
}

void	Listener::open(const Listen &address)
{
	close();

	struct addrinfo	hints;
	struct addrinfo	*results = NULL;
	const std::string	service = Str::fromUnsigned(
			static_cast<unsigned long>(address.port()));
	int				lastError = 0;

	std::memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_protocol = IPPROTO_TCP;
	const int	status = ::getaddrinfo(address.host().c_str(),
			service.c_str(), &hints, &results);

	if (status != 0)
	{
		throw Error("cannot resolve " + address.toString() + ": "
			+ ::gai_strerror(status));
	}
	for (struct addrinfo *entry = results; entry != NULL;
		entry = entry->ai_next)
	{
		const int	fd = ::socket(entry->ai_family, entry->ai_socktype,
				entry->ai_protocol);

		if (fd < 0)
		{
			lastError = errno;
			continue;
		}
		Socket	candidate(fd);
		int		reuse = 1;

		if (::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse,
				static_cast<socklen_t>(sizeof(reuse))) != 0)
		{
			lastError = errno;
			continue;
		}
		if (::bind(fd, entry->ai_addr, entry->ai_addrlen) != 0)
		{
			lastError = errno;
			continue;
		}
		if (::listen(fd, LISTEN_BACKLOG) != 0)
		{
			lastError = errno;
			continue;
		}
		_socket.swap(candidate);
		_address = address;
		try
		{
			_socket.setNonBlocking();
			_socket.setCloseOnExec();
			_port = resolvePort();
		}
		catch (...)
		{
			close();
			::freeaddrinfo(results);
			throw;
		}
		::freeaddrinfo(results);
		return;
	}
	::freeaddrinfo(results);
	throw SystemError("bind " + address.toString(),
		lastError == 0 ? EADDRNOTAVAIL : lastError);
}

void	Listener::close(void)
{
	_socket.close();
	_address = Listen();
	_port = 0;
}

bool	Listener::valid(void) const
{
	return (_socket.valid());
}

int	Listener::fd(void) const
{
	return (_socket.get());
}

const Listen	&Listener::address(void) const
{
	return (_address);
}

int	Listener::port(void) const
{
	return (_port);
}

void	Listener::accept(Socket &result, std::string &peerHost, int &peerPort)
{
	struct sockaddr_storage	address;
	socklen_t				length = static_cast<socklen_t>(sizeof(address));

	result.close();
	if (!_socket.valid())
	{
		return;
	}
	const int	fd = ::accept(_socket.get(),
			reinterpret_cast<struct sockaddr *>(&address), &length);

	if (fd < 0)
	{
		if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
		{
			return;
		}
		throw SystemError("accept", errno);
	}
	Socket	accepted(fd);

	accepted.setNonBlocking();
	accepted.setCloseOnExec();
	fillPeer(address, length, peerHost, peerPort);
	result.swap(accepted);
}

int	Listener::resolvePort(void) const
{
	struct sockaddr_storage	address;
	socklen_t				length = static_cast<socklen_t>(sizeof(address));
	char					service[NI_MAXSERV];
	unsigned long			port = 0;

	if (::getsockname(_socket.get(),
			reinterpret_cast<struct sockaddr *>(&address), &length) != 0)
	{
		throw SystemError("getsockname", errno);
	}
	if (::getnameinfo(reinterpret_cast<const struct sockaddr *>(&address),
			length, NULL, 0, service, sizeof(service), NI_NUMERICSERV) != 0
		|| !Str::parseUnsigned(service, port))
	{
		throw Error("cannot determine the bound port");
	}
	return (static_cast<int>(port));
}
