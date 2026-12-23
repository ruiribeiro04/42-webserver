#include "Response.hpp"
#include "HttpDate.hpp"
#include "HttpStatus.hpp"
#include "Str.hpp"
#include "Version.hpp"

# include <ctime>

Response::Response(void)
	: _status(HttpStatus::HTTP_OK), _headers(), _body(), _keepAlive(false),
	_headOnly(false), _frameless(false)
{
}

Response::Response(unsigned status)
	: _status(status), _headers(), _body(), _keepAlive(false),
	_headOnly(false), _frameless(false)
{
}

Response::Response(const Response &other)
	: _status(other._status), _headers(other._headers), _body(other._body),
	_keepAlive(other._keepAlive), _headOnly(other._headOnly),
	_frameless(other._frameless)
{
}

Response &Response::operator=(const Response &other)
{
	if (this != &other)
	{
		_status = other._status;
		_headers = other._headers;
		_body = other._body;
		_keepAlive = other._keepAlive;
		_headOnly = other._headOnly;
		_frameless = other._frameless;
	}
	return (*this);
}

Response::~Response(void)
{
}

void	Response::setStatus(unsigned status)
{
	_status = status;
}

unsigned	Response::status(void) const
{
	return (_status);
}

void	Response::setHeader(const std::string &name, const std::string &value)
{
	_headers.set(name, value);
}

void	Response::addHeader(const std::string &name, const std::string &value)
{
	_headers.add(name, value);
}

bool	Response::hasHeader(const std::string &name) const
{
	return (_headers.has(name));
}

bool	Response::getHeader(const std::string &name, std::string &value) const
{
	return (_headers.get(name, value));
}

void	Response::setBody(const std::string &body)
{
	_body = body;
}

const std::string	&Response::body(void) const
{
	return (_body);
}

void	Response::setKeepAlive(bool keepAlive)
{
	_keepAlive = keepAlive;
}

bool	Response::keepAlive(void) const
{
	return (_keepAlive);
}

void	Response::setHeadOnly(bool headOnly)
{
	_headOnly = headOnly;
}

bool	Response::headOnly(void) const
{
	return (_headOnly);
}

void	Response::setFrameless(bool frameless)
{
	_frameless = frameless;
}

std::string	Response::head(void) const
{
	Headers	headers(_headers);

	if (!headers.has("Date"))
	{
		headers.set("Date", HttpDate::format(std::time(NULL)));
	}
	if (!headers.has("Server"))
	{
		headers.set("Server", Version::STRING);
	}
	if (!_frameless && !headers.has("Content-Length")
		&& !headers.has("Transfer-Encoding")
		&& HttpStatus::hasBody(_status))
	{
		headers.set("Content-Length",
			Str::fromUnsigned(static_cast<unsigned long>(_body.size())));
	}
	if (!headers.has("Connection"))
	{
		headers.set("Connection", _keepAlive ? "keep-alive" : "close");
	}

	std::string	result("HTTP/1.1 ");

	result += Str::fromUnsigned(static_cast<unsigned long>(_status));
	result += " ";
	result += HttpStatus::reason(_status);
	result += "\r\n";
	for (std::size_t index = 0; index < headers.size(); ++index)
	{
		result += headers.nameAt(index);
		result += ": ";
		result += headers.valueAt(index);
		result += "\r\n";
	}
	result += "\r\n";
	return (result);
}

std::string	Response::serialize(void) const
{
	std::string	result = head();

	if (!_headOnly && HttpStatus::hasBody(_status))
	{
		result += _body;
	}
	return (result);
}
