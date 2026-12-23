#ifndef WEBSERV_REQUEST_HPP
# define WEBSERV_REQUEST_HPP

# include <string>

# include "Headers.hpp"
# include "Uri.hpp"

// One parsed HTTP request. Immutable once the parser completes it; the router
// and the handlers only read it.
class Request
{
public:
	Request(void);
	Request(const std::string &method, int methodMask,
		const std::string &target, const Uri &uri, const std::string &host,
		int majorVersion, int minorVersion, const Headers &headers,
		const std::string &body, bool keepAlive, bool expectsContinue);
	Request(const Request &other);
	Request &operator=(const Request &other);
	~Request(void);

	const std::string	&method(void) const;
	int					methodMask(void) const;

	// Raw request-target as received ("/a?b=1", "http://host/a").
	const std::string	&target(void) const;

	// Decoded, normalised origin-form target.
	const Uri			&uri(void) const;

	// Effective host: the Host field, or the authority of an absolute-form
	// target. Lowercased.
	const std::string	&host(void) const;

	int					majorVersion(void) const;
	int					minorVersion(void) const;

	const Headers		&headers(void) const;
	const std::string	&body(void) const;

	bool	hasBody(void) const;
	bool	keepAlive(void) const;
	bool	expectsContinue(void) const;

private:
	std::string	_method;
	int			_methodMask;
	std::string	_target;
	Uri			_uri;
	std::string	_host;
	int			_majorVersion;
	int			_minorVersion;
	Headers		_headers;
	std::string	_body;
	bool		_keepAlive;
	bool		_expectsContinue;
};

#endif
