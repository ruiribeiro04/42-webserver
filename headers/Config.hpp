#ifndef WEBSERV_CONFIG_HPP
# define WEBSERV_CONFIG_HPP

# include <cstddef>
# include <string>
# include <vector>

# include "ServerConfig.hpp"

// The whole configuration: an ordered list of servers. Instances are
// immutable and cheap to copy, so the event loop can hold one by value.
class Config
{
public:
	Config(void);
	explicit Config(const std::vector<ServerConfig> &servers);
	Config(const Config &other);
	Config &operator=(const Config &other);
	~Config(void);

	const std::vector<ServerConfig>	&servers(void) const;
	std::size_t	size(void) const;
	const ServerConfig	&serverAt(std::size_t index) const;

	static const unsigned long	MAX_FILE_SIZE;

	// Both throw: Error when the file cannot be opened or exceeds
	// MAX_FILE_SIZE, ConfigError for a syntax or validation problem.
	static Config	loadFromString(const std::string &text,
			const std::string &name);
	static Config	loadFromFile(const std::string &path);

private:
	std::vector<ServerConfig>	_servers;
};

#endif
