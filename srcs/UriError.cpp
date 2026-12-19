#include "UriError.hpp"

UriError::UriError(const std::string &message) : Error(message)
{
}

UriError::UriError(const UriError &other) : Error(other)
{
}

UriError &UriError::operator=(const UriError &other)
{
	if (this != &other)
	{
		Error::operator=(other);
	}
	return (*this);
}

UriError::~UriError(void) throw()
{
}
