#ifndef WEBSERV_CONFIGERROR_HPP
# define WEBSERV_CONFIGERROR_HPP

# include <cstddef>
# include <string>

# include "Error.hpp"

// Raised by the lexer and the parser. what() is always
// "file:line:column: reason", so a bad configuration never crashes silently
// and the author can jump straight to the offending token.
class ConfigError : public Error
{
public:
	ConfigError(const std::string &file, std::size_t line,
		std::size_t column, const std::string &reason);
	ConfigError(const ConfigError &other);
	ConfigError &operator=(const ConfigError &other);
	virtual ~ConfigError(void) throw();

	const std::string	&file(void) const;
	std::size_t			line(void) const;
	std::size_t			column(void) const;

private:
	ConfigError(void);

	std::string	_file;
	std::size_t	_line;
	std::size_t	_column;
};

#endif
