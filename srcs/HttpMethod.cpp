#include "HttpMethod.hpp"

# include <cstddef>

const int	HttpMethod::GET = 1;
const int	HttpMethod::POST = 2;
const int	HttpMethod::DELETE = 4;
const int	HttpMethod::HEAD = 8;
const int	HttpMethod::PUT = 16;
const int	HttpMethod::PATCH = 32;
const int	HttpMethod::OPTIONS = 64;

const int	HttpMethod::DEFAULT_METHODS = HttpMethod::GET | HttpMethod::POST
	| HttpMethod::DELETE | HttpMethod::HEAD;

struct MethodName
{
	int			mask;
	const char	*name;
};

static const MethodName	METHODS[7] = {
	{ HttpMethod::GET, "GET" },
	{ HttpMethod::POST, "POST" },
	{ HttpMethod::DELETE, "DELETE" },
	{ HttpMethod::HEAD, "HEAD" },
	{ HttpMethod::PUT, "PUT" },
	{ HttpMethod::PATCH, "PATCH" },
	{ HttpMethod::OPTIONS, "OPTIONS" }
};

int	HttpMethod::fromName(const std::string &name)
{
	for (std::size_t index = 0; index < 7; ++index)
	{
		if (name == METHODS[index].name)
		{
			return (METHODS[index].mask);
		}
	}
	return (0);
}

std::string	HttpMethod::name(int method)
{
	for (std::size_t index = 0; index < 7; ++index)
	{
		if (method == METHODS[index].mask)
		{
			return (METHODS[index].name);
		}
	}
	return ("");
}

std::string	HttpMethod::join(int methods)
{
	std::string	result;

	for (std::size_t index = 0; index < 7; ++index)
	{
		if ((methods & METHODS[index].mask) == 0)
		{
			continue;
		}
		if (!result.empty())
		{
			result += ", ";
		}
		result += METHODS[index].name;
	}
	return (result);
}

bool	HttpMethod::allows(int methods, int method)
{
	return ((methods & method) != 0);
}
