#define _POSIX_C_SOURCE 200809L

#include "Listener.hpp"
#include "Error.hpp"
#include "Str.hpp"

# include <cerrno>
# include <string>

# include <netdb.h>
# include <netinet/in.h>
# include <sys/socket.h>
# include <unistd.h>

static const int	LISTEN_BACKLOG = 128;

static std::string	formatIpv4(const struct in_addr &address)
{
	const unsigned long	value = ::ntohl(address.s_addr);
	std::string			host;

	host += Str::fromUnsigned((value >> 24) & 0xFFUL);
	host += ".";
	host += Str::fromUnsigned((value >> 16) & 0xFFUL);
	host += ".";
	host += Str::fromUnsigned((value >> 8) & 0xFFUL);
	host += ".";
	host += Str::fromUnsigned(value & 0xFFUL);
	return (host);
}

static std::string	formatIpv6(const struct in6_addr &address)
{
	static const char	HEX[] = "0123456789abcdef";
	std::string			host;

	for (std::size_t index = 0; index < 8; ++index)
	{
		const unsigned int	group = static_cast<unsigned int>(
				(static_cast<unsigned int>(address.s6_addr[index * 2]) << 8)
				| static_cast<unsigned int>(address.s6_addr[index * 2 + 1]));

		if (index != 0)
		{
			host += ":";
		}
		for (int shift = 12; shift >= 0; shift -= 4)
		{
			host.push_back(HEX[(group >> static_cast<unsigned int>(shift))
				& 0xFU]);
		}
	}
	return (host);
}

static int	portOf(const struct sockaddr_storage &address)
{
	if (address.ss_family == AF_INET)
	{
		const struct sockaddr_in	*ipv4 =
			reinterpret_cast<const struct sockaddr_in *>(&address);

		return (static_cast<int>(::ntohs(ipv4->sin_port)));
	}
	if (address.ss_family == AF_INET6)
	{
		const struct sockaddr_in6	*ipv6 =
			reinterpret_cast<const struct sockaddr_in6 *>(&address);

		return (static_cast<int>(::ntohs(ipv6->sin6_port)));
	}
	return (0);
}

static void	fillPeer(const struct sockaddr_storage &address,
	std::string &peerHost, int &peerPort)
{
	peerHost.clear();
	peerPort = 0;
	if (address.ss_family == AF_INET)
	{
		const struct sockaddr_in	*ipv4 =
			reinterpret_cast<const struct sockaddr_in *>(&address);

		peerHost = formatIpv4(ipv4->sin_addr);
	}
	else if (address.ss_family == AF_INET6)
	{
		const struct sockaddr_in6	*ipv6 =
			reinterpret_cast<const struct sockaddr_in6 *>(&address);

		peerHost = formatIpv6(ipv6->sin6_addr);
	}
	peerPort = portOf(address);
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

	struct addrinfo	hints = addrinfo();
	struct addrinfo	*results = NULL;
	const std::string	service = Str::fromUnsigned(
			static_cast<unsigned long>(address.port()));
	int				lastError = 0;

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
	fillPeer(address, peerHost, peerPort);
	result.swap(accepted);
}

int	Listener::resolvePort(void) const
{
	struct sockaddr_storage	address;
	socklen_t				length = static_cast<socklen_t>(sizeof(address));

	if (::getsockname(_socket.get(),
			reinterpret_cast<struct sockaddr *>(&address), &length) != 0)
	{
		throw SystemError("getsockname", errno);
	}
	const int	port = portOf(address);

	if (port == 0)
	{
		throw Error("cannot determine the bound port");
	}
	return (port);
}
