#include "Listen.hpp"
#include "ConfigError.hpp"
#include "Str.hpp"

const std::size_t	Listen::MAX_HOST_LENGTH = 253;
const int			Listen::MIN_PORT = 1;
const int			Listen::MAX_PORT = 65535;

static bool	isHostCharacter(char character)
{
	const unsigned char	byte = static_cast<unsigned char>(character);

	if (byte >= 'a' && byte <= 'z')
	{
		return (true);
	}
	if (byte >= 'A' && byte <= 'Z')
	{
		return (true);
	}
	if (byte >= '0' && byte <= '9')
	{
		return (true);
	}
	return (character == '.' || character == '-' || character == '_'
		|| character == ':' || character == '*');
}

static bool	isValidHost(const std::string &host)
{
	if (host.empty() || host.size() > Listen::MAX_HOST_LENGTH)
	{
		return (false);
	}
	for (std::size_t index = 0; index < host.size(); ++index)
	{
		if (!isHostCharacter(host[index]))
		{
			return (false);
		}
	}
	return (true);
}

static int	parsePort(const std::string &value, const std::string &file,
	std::size_t line, std::size_t column)
{
	unsigned long	port = 0;

	if (!Str::parseUnsigned(value, port))
	{
		throw ConfigError(file, line, column, "invalid listen port");
	}
	if (port < static_cast<unsigned long>(Listen::MIN_PORT)
		|| port > static_cast<unsigned long>(Listen::MAX_PORT))
	{
		throw ConfigError(file, line, column, "listen port is out of range");
	}
	return (static_cast<int>(port));
}

Listen::Listen(void) : _host("0.0.0.0"), _port(0)
{
}

Listen::Listen(const std::string &host, int port) : _host(host), _port(port)
{
}

Listen::Listen(const Listen &other)
	: _host(other._host), _port(other._port)
{
}

Listen &Listen::operator=(const Listen &other)
{
	if (this != &other)
	{
		_host = other._host;
		_port = other._port;
	}
	return (*this);
}

Listen::~Listen(void)
{
}

const std::string	&Listen::host(void) const
{
	return (_host);
}

int	Listen::port(void) const
{
	return (_port);
}

std::string	Listen::toString(void) const
{
	std::string	result;

	if (_host.find(':') != std::string::npos)
	{
		result = "[" + _host + "]";
	}
	else
	{
		result = _host;
	}
	result += ":";
	result += Str::fromUnsigned(static_cast<unsigned long>(_port));
	return (result);
}

Listen	Listen::parse(const std::string &value, const std::string &file,
	std::size_t line, std::size_t column)
{
	if (value.empty())
	{
		throw ConfigError(file, line, column, "empty listen directive");
	}

	std::string	host;
	std::string	port;

	if (value[0] == '[')
	{
		const std::size_t	closing = value.find(']');

		if (closing == std::string::npos || closing == 1)
		{
			throw ConfigError(file, line, column,
				"malformed bracketed IPv6 listen address");
		}
		host = value.substr(1, closing - 1);
		if (closing + 1 >= value.size() || value[closing + 1] != ':')
		{
			throw ConfigError(file, line, column,
				"listen address is missing a port");
		}
		port = value.substr(closing + 2);
	}
	else
	{
		const std::size_t	colon = value.find(':');

		if (colon == std::string::npos)
		{
			host = "0.0.0.0";
			port = value;
		}
		else
		{
			if (value.find(':', colon + 1) != std::string::npos)
			{
				throw ConfigError(file, line, column,
					"IPv6 listen addresses must be bracketed");
			}
			host = value.substr(0, colon);
			port = value.substr(colon + 1);
		}
	}
	if (!isValidHost(host))
	{
		throw ConfigError(file, line, column, "invalid listen host");
	}
	return (Listen(host, parsePort(port, file, line, column)));
}
