#include "util/Error.hpp"

# include <cstring>

namespace webserv
{
namespace util
{

Error::Error(const std::string &message) : _message(message) {}

Error::Error(const Error &other) : std::exception(other), _message(other._message) {}

Error &Error::operator=(const Error &other)
{
	if (this != &other)
		_message = other._message;
	return *this;
}

Error::~Error() throw() {}

const char *Error::what() const throw()
{
	return _message.c_str();
}

SystemError::SystemError(const std::string &context, int errorNumber)
	: Error(context + ": " + std::strerror(errorNumber)), _errorNumber(errorNumber)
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
	return *this;
}

SystemError::~SystemError() throw() {}

int SystemError::errorNumber() const
{
	return _errorNumber;
}

} // namespace util
} // namespace webserv
