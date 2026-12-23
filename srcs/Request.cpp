#include "Request.hpp"

Request::Request(void)
	: _method(), _methodMask(0), _target(), _uri("/"), _host(),
	_majorVersion(0), _minorVersion(0), _headers(), _body(),
	_keepAlive(false), _expectsContinue(false)
{
}

Request::Request(const std::string &method, int methodMask,
	const std::string &target, const Uri &uri, const std::string &host,
	int majorVersion, int minorVersion, const Headers &headers,
	const std::string &body, bool keepAlive, bool expectsContinue)
	: _method(method), _methodMask(methodMask), _target(target), _uri(uri),
	_host(host), _majorVersion(majorVersion), _minorVersion(minorVersion),
	_headers(headers), _body(body), _keepAlive(keepAlive),
	_expectsContinue(expectsContinue)
{
}

Request::Request(const Request &other)
	: _method(other._method), _methodMask(other._methodMask),
	_target(other._target), _uri(other._uri), _host(other._host),
	_majorVersion(other._majorVersion), _minorVersion(other._minorVersion),
	_headers(other._headers), _body(other._body),
	_keepAlive(other._keepAlive), _expectsContinue(other._expectsContinue)
{
}

Request &Request::operator=(const Request &other)
{
	if (this != &other)
	{
		_method = other._method;
		_methodMask = other._methodMask;
		_target = other._target;
		_uri = other._uri;
		_host = other._host;
		_majorVersion = other._majorVersion;
		_minorVersion = other._minorVersion;
		_headers = other._headers;
		_body = other._body;
		_keepAlive = other._keepAlive;
		_expectsContinue = other._expectsContinue;
	}
	return (*this);
}

Request::~Request(void)
{
}

const std::string	&Request::method(void) const
{
	return (_method);
}

int	Request::methodMask(void) const
{
	return (_methodMask);
}

const std::string	&Request::target(void) const
{
	return (_target);
}

const Uri	&Request::uri(void) const
{
	return (_uri);
}

const std::string	&Request::host(void) const
{
	return (_host);
}

int	Request::majorVersion(void) const
{
	return (_majorVersion);
}

int	Request::minorVersion(void) const
{
	return (_minorVersion);
}

const Headers	&Request::headers(void) const
{
	return (_headers);
}

const std::string	&Request::body(void) const
{
	return (_body);
}

bool	Request::hasBody(void) const
{
	return (!_body.empty());
}

bool	Request::keepAlive(void) const
{
	return (_keepAlive);
}

bool	Request::expectsContinue(void) const
{
	return (_expectsContinue);
}
