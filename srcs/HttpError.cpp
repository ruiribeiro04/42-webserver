#include "HttpError.hpp"

HttpError::HttpError(unsigned status, const std::string &reason)
	: Error(reason), _status(status)
{
}

HttpError::HttpError(const HttpError &other)
	: Error(other), _status(other._status)
{
}

HttpError &HttpError::operator=(const HttpError &other)
{
	if (this != &other)
	{
		Error::operator=(other);
		_status = other._status;
	}
	return (*this);
}

HttpError::~HttpError(void) throw()
{
}

unsigned	HttpError::status(void) const
{
	return (_status);
}
