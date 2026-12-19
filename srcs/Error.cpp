#include "Error.hpp"

# include <cstring>

Error::Error(const std::string &message) : _message(message)
{
}

Error::Error(const Error &other)
	: std::exception(other), _message(other._message)
{
}

Error &Error::operator=(const Error &other)
{
	if (this != &other)
	{
		_message = other._message;
	}
	return (*this);
}

Error::~Error(void) throw()
{
}

const char *Error::what(void) const throw()
{
	return (_message.c_str());
}

SystemError::SystemError(const std::string &context, int errorNumber)
	: Error(context + ": " + std::strerror(errorNumber)),
	_errorNumber(errorNumber)
{
}

SystemError::SystemError(const SystemError &other)
	: Error(other), _errorNumber(other._errorNumber)
{
}

SystemError &SystemError::operator=(const SystemError &other)
{
	if (this != &other)
	{
		Error::operator=(other);
		_errorNumber = other._errorNumber;
	}
	return (*this);
}

SystemError::~SystemError(void) throw()
{
}

int	SystemError::errorNumber(void) const
{
	return (_errorNumber);
}
