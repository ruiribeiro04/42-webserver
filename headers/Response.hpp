#ifndef WEBSERV_RESPONSE_HPP
# define WEBSERV_RESPONSE_HPP

# include <string>

# include "Headers.hpp"

// One HTTP response under construction, then serialised once.
//
// Date, Server, Content-Length and Connection are added by head() when the
// caller has not set them, so every response on the wire carries the same
// fields in the same way. head() alone is what the streamed-file path needs:
// the payload is sent by the event loop, not copied into memory.
class Response
{
public:
	Response(void);
	explicit Response(unsigned status);
	Response(const Response &other);
	Response &operator=(const Response &other);
	~Response(void);

	void		setStatus(unsigned status);
	unsigned	status(void) const;

	// Replaces an existing field with the same name (case-insensitive).
	void		setHeader(const std::string &name, const std::string &value);
	bool		hasHeader(const std::string &name) const;
	bool		getHeader(const std::string &name, std::string &value) const;

	void		setBody(const std::string &body);
	const std::string	&body(void) const;

	void		setKeepAlive(bool keepAlive);
	bool		keepAlive(void) const;

	// HEAD responses keep every header, including Content-Length, but drop
	// the payload when serialising.
	void		setHeadOnly(bool headOnly);
	bool		headOnly(void) const;

	std::string	head(void) const;
	std::string	serialize(void) const;

private:
	unsigned	_status;
	Headers		_headers;
	std::string	_body;
	bool		_keepAlive;
	bool		_headOnly;
};

#endif
