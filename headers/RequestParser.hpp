#ifndef WEBSERV_REQUESTPARSER_HPP
# define WEBSERV_REQUESTPARSER_HPP

# include <cstddef>
# include <string>

# include "Buffer.hpp"
# include "Headers.hpp"
# include "Request.hpp"
# include "Uri.hpp"

// Incremental HTTP/1.x request parser.
//
// consumeHead() parses the request line and the header fields, stopping at the
// blank line; it never needs the whole body in memory. The server then resolves
// the matched location, calls setBodyLimit() and consumes the body with
// consumeBody(), which handles Content-Length and chunked framing and leaves
// pipelined bytes in the buffer.
//
// Every protocol error throws HttpError with the status to send. Gapless
// validation: control bytes, obs-fold, duplicate Host, conflicting framing,
// oversized head/line/field, unsupported methods and versions.
class RequestParser
{
public:
	static const std::size_t	MAX_HEAD_SIZE;
	static const std::size_t	MAX_HEADER_COUNT;
	static const std::size_t	MAX_CHUNK_LINE;
	static const std::size_t	MAX_TRAILER_COUNT;
	static const unsigned long	DEFAULT_BODY_LIMIT;

	RequestParser(void);
	RequestParser(const RequestParser &other);
	RequestParser &operator=(const RequestParser &other);
	~RequestParser(void);

	void	reset(void);

	bool	headComplete(void) const;
	bool	complete(void) const;

	// Parses as much of the head as possible. Returns true once the blank line
	// was consumed; false means "need more bytes".
	bool	consumeHead(Buffer &input);

	// Called once after the head, with the matched location's limit.
	void	setBodyLimit(unsigned long limit);
	unsigned long	bodyLimit(void) const;

	// Consumes body bytes; returns true when the request is complete.
	bool	consumeBody(Buffer &input);

	// Throws Error when the request is not complete yet.
	const Request	&request(void) const;

	const std::string	&method(void) const;
	int					methodMask(void) const;
	const std::string	&target(void) const;
	const Uri			&uri(void) const;
	const std::string	&host(void) const;
	int					majorVersion(void) const;
	int					minorVersion(void) const;
	const Headers		&headers(void) const;
	bool				keepAlive(void) const;
	bool				expectsContinue(void) const;
	bool				hasBody(void) const;
	unsigned long		contentLength(void) const;
	bool				chunked(void) const;

private:
	enum Stage
	{
		REQUEST_LINE = 0,
		HEADERS,
		LENGTH_BODY,
		CHUNK_SIZE,
		CHUNK_DATA,
		CHUNK_DATA_CRLF,
		TRAILERS,
		DONE
	};

	void	parseRequestLine(const std::string &line);
	void	parseTarget(const std::string &target);
	void	parseHeader(const std::string &line);
	void	finishHead(void);
	void	finishChunkSize(const std::string &line);
	void	completeRequest(void);
	void	buildRequest(void);
	void	ensureBodyRoom(unsigned long additional) const;

	Stage			_stage;
	bool			_headDone;
	std::string		_method;
	int				_methodMask;
	std::string		_target;
	Uri				_uri;
	std::string		_host;
	std::string		_authority;
	int				_majorVersion;
	int				_minorVersion;
	Headers			_headers;
	bool			_keepAlive;
	bool			_expectsContinue;
	bool			_hasBody;
	bool			_chunked;
	unsigned long	_contentLength;
	unsigned long	_bodyLimit;
	unsigned long	_remaining;
	std::size_t		_headBytes;
	std::size_t		_trailerCount;
	std::size_t		_trailerBytes;
	std::string		_body;
	Request			_request;
};

#endif
