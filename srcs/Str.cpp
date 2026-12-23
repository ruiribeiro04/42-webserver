#include "Str.hpp"

# include <limits>
# include <sstream>

static bool	isSpace(char character)
{
	return (character == ' ' || character == '\t'
		|| character == '\r' || character == '\n');
}

static bool	isDigit(char character)
{
	return (character >= '0' && character <= '9');
}

static char	lowerAscii(char character)
{
	if (character >= 'A' && character <= 'Z')
	{
		return (static_cast<char>(character - 'A' + 'a'));
	}
	return (character);
}

static char	upperAscii(char character)
{
	if (character >= 'a' && character <= 'z')
	{
		return (static_cast<char>(character - 'a' + 'A'));
	}
	return (character);
}

std::string	Str::trim(const std::string &value)
{
	std::size_t	begin = 0;
	std::size_t	end = value.size();

	while (begin < end && isSpace(value[begin]))
	{
		++begin;
	}
	while (end > begin && isSpace(value[end - 1]))
	{
		--end;
	}
	return (value.substr(begin, end - begin));
}

std::string	Str::toLowerAscii(const std::string &value)
{
	std::string	result(value);

	for (std::size_t index = 0; index < result.size(); ++index)
	{
		result[index] = lowerAscii(result[index]);
	}
	return (result);
}

std::string	Str::toUpperAscii(const std::string &value)
{
	std::string	result(value);

	for (std::size_t index = 0; index < result.size(); ++index)
	{
		result[index] = upperAscii(result[index]);
	}
	return (result);
}

bool	Str::containsControl(const std::string &value, bool allowTab)
{
	for (std::size_t index = 0; index < value.size(); ++index)
	{
		const unsigned char	byte = static_cast<unsigned char>(value[index]);

		if (byte == 0x7FU || (byte < 0x20U
				&& !(allowTab && byte == '\t')))
		{
			return (true);
		}
	}
	return (false);
}

int	Str::hexValue(char character)
{
	if (character >= '0' && character <= '9')
	{
		return (character - '0');
	}
	if (character >= 'a' && character <= 'f')
	{
		return (character - 'a' + 10);
	}
	if (character >= 'A' && character <= 'F')
	{
		return (character - 'A' + 10);
	}
	return (-1);
}

bool	Str::equalsIgnoreCase(const std::string &left,
	const std::string &right)
{
	if (left.size() != right.size())
	{
		return (false);
	}
	for (std::size_t index = 0; index < left.size(); ++index)
	{
		if (lowerAscii(left[index]) != lowerAscii(right[index]))
		{
			return (false);
		}
	}
	return (true);
}

bool	Str::startsWith(const std::string &value, const std::string &prefix)
{
	if (prefix.size() > value.size())
	{
		return (false);
	}
	return (value.compare(0, prefix.size(), prefix) == 0);
}

bool	Str::endsWith(const std::string &value, const std::string &suffix)
{
	if (suffix.size() > value.size())
	{
		return (false);
	}
	return (value.compare(value.size() - suffix.size(), suffix.size(),
		suffix) == 0);
}

std::vector<std::string>	Str::split(const std::string &value, char delimiter)
{
	std::vector<std::string>	parts;
	std::size_t					start = 0;

	for (;;)
	{
		const std::size_t	position = value.find(delimiter, start);

		if (position == std::string::npos)
		{
			parts.push_back(value.substr(start));
			return (parts);
		}
		parts.push_back(value.substr(start, position - start));
		start = position + 1;
	}
}

std::string	Str::baseName(const std::string &path)
{
	const std::size_t	slash = path.find_last_of('/');

	return (slash == std::string::npos ? path : path.substr(slash + 1));
}

std::string	Str::parentPath(const std::string &path)
{
	const std::size_t	slash = path.find_last_of('/');

	if (slash == std::string::npos)
	{
		return (".");
	}
	if (slash == 0)
	{
		return ("/");
	}
	return (path.substr(0, slash));
}

bool	Str::parseUnsigned(const std::string &value, unsigned long &result)
{
	const unsigned long	maximum = std::numeric_limits<unsigned long>::max();
	unsigned long		accumulator = 0;

	if (value.empty())
	{
		return (false);
	}
	for (std::size_t index = 0; index < value.size(); ++index)
	{
		const char	character = value[index];

		if (!isDigit(character))
		{
			return (false);
		}
		const unsigned long	digit = static_cast<unsigned long>(character - '0');

		if (accumulator > (maximum - digit) / 10UL)
		{
			return (false);
		}
		accumulator = accumulator * 10UL + digit;
	}
	result = accumulator;
	return (true);
}

bool	Str::parseSize(const std::string &value, unsigned long &result)
{
	const unsigned long	maximum = std::numeric_limits<unsigned long>::max();
	std::size_t			digits = 0;
	unsigned long		multiplier = 1UL;
	unsigned long		number = 0;

	while (digits < value.size() && isDigit(value[digits]))
	{
		++digits;
	}
	if (digits == 0)
	{
		return (false);
	}
	if (!parseUnsigned(value.substr(0, digits), number))
	{
		return (false);
	}
	if (digits < value.size())
	{
		if (digits + 1 != value.size())
		{
			return (false);
		}
		switch (lowerAscii(value[digits]))
		{
		case 'k':
			multiplier = 1024UL;
			break;
		case 'm':
			multiplier = 1024UL * 1024UL;
			break;
		case 'g':
			multiplier = 1024UL * 1024UL * 1024UL;
			break;
		default:
			return (false);
		}
	}
	if (number > maximum / multiplier)
	{
		return (false);
	}
	result = number * multiplier;
	return (true);
}

std::string	Str::fromUnsigned(unsigned long value)
{
	std::ostringstream	stream;

	stream << value;
	return (stream.str());
}
