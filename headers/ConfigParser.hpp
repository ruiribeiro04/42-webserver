#ifndef WEBSERV_CONFIGPARSER_HPP
# define WEBSERV_CONFIGPARSER_HPP

# include <string>

# include "Config.hpp"

// Recursive-descent parser for the documented nginx subset. It validates
// while it parses, resolves inheritance, and returns a fully built Config:
// there is no partially valid state for the rest of the program to defend
// against.
class ConfigParser
{
public:
	static Config	parse(const std::string &text, const std::string &file);

private:
	ConfigParser(void);
	ConfigParser(const ConfigParser &other);
	ConfigParser &operator=(const ConfigParser &other);
};

#endif
