#include "ConfigError.hpp"

#include <sstream>

static std::string	buildMessage(const std::string &file, std::size_t line,
	std::size_t column, const std::string &reason)
{
	std::ostringstream	out;

	out << file << ":" << line << ":" << column << ": " << reason;
	return (out.str());
}

ConfigError::ConfigError(const std::string &file, std::size_t line,
	std::size_t column, const std::string &reason)
	: Error(buildMessage(file, line, column, reason)), _file(file),
	_line(line), _column(column)
{
}

ConfigError::ConfigError(const ConfigError &other)
	: Error(other), _file(other._file), _line(other._line),
	_column(other._column)
{
}

ConfigError &ConfigError::operator=(const ConfigError &other)
{
	if (this != &other)
	{
		Error::operator=(other);
		_file = other._file;
		_line = other._line;
		_column = other._column;
	}
	return (*this);
}

ConfigError::~ConfigError(void) throw()
{
}

const std::string	&ConfigError::file(void) const
{
	return (_file);
}

std::size_t	ConfigError::line(void) const
{
	return (_line);
}

std::size_t	ConfigError::column(void) const
{
	return (_column);
}
