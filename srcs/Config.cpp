#include "Config.hpp"
#include "ConfigParser.hpp"
#include "Error.hpp"

# include <fstream>

const unsigned long	Config::MAX_FILE_SIZE = 1024UL * 1024UL;

Config::Config(void) : _servers()
{
}

Config::Config(const std::vector<ServerConfig> &servers) : _servers(servers)
{
}

Config::Config(const Config &other) : _servers(other._servers)
{
}

Config &Config::operator=(const Config &other)
{
	if (this != &other)
	{
		_servers = other._servers;
	}
	return (*this);
}

Config::~Config(void)
{
}

const std::vector<ServerConfig>	&Config::servers(void) const
{
	return (_servers);
}

std::size_t	Config::size(void) const
{
	return (_servers.size());
}

const ServerConfig	&Config::serverAt(std::size_t index) const
{
	if (index >= _servers.size())
	{
		throw Error("Config::serverAt: index out of range");
	}
	return (_servers[index]);
}

Config	Config::loadFromString(const std::string &text, const std::string &name)
{
	return (ConfigParser::parse(text, name));
}

Config	Config::loadFromFile(const std::string &path)
{
	std::ifstream	input(path.c_str(), std::ios::in | std::ios::binary);

	if (!input)
	{
		throw Error("cannot open configuration file: " + path);
	}

	std::string	text;
	char		buffer[4096];

	while (input.read(buffer, static_cast<std::streamsize>(sizeof(buffer)))
		|| input.gcount() > 0)
	{
		text.append(buffer, static_cast<std::size_t>(input.gcount()));
		if (static_cast<unsigned long>(text.size()) > MAX_FILE_SIZE)
		{
			throw Error("configuration file is too large: " + path);
		}
		if (input.eof())
		{
			break;
		}
	}
	if (input.bad())
	{
		throw Error("cannot read configuration file: " + path);
	}
	return (loadFromString(text, path));
}
