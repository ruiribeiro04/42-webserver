#ifndef WEBSERV_HTTPSTATUS_HPP
# define WEBSERV_HTTPSTATUS_HPP

// HTTP status codes used by the server, with RFC 9110 reason phrases.
class HttpStatus
{
public:
	enum Code
	{
		HTTP_OK = 200,
		HTTP_CREATED = 201,
		HTTP_NO_CONTENT = 204,
		HTTP_PARTIAL_CONTENT = 206,
		HTTP_MOVED_PERMANENTLY = 301,
		HTTP_FOUND = 302,
		HTTP_SEE_OTHER = 303,
		HTTP_NOT_MODIFIED = 304,
		HTTP_TEMPORARY_REDIRECT = 307,
		HTTP_PERMANENT_REDIRECT = 308,
		HTTP_BAD_REQUEST = 400,
		HTTP_FORBIDDEN = 403,
		HTTP_NOT_FOUND = 404,
		HTTP_METHOD_NOT_ALLOWED = 405,
		HTTP_REQUEST_TIMEOUT = 408,
		HTTP_CONFLICT = 409,
		HTTP_LENGTH_REQUIRED = 411,
		HTTP_CONTENT_TOO_LARGE = 413,
		HTTP_URI_TOO_LONG = 414,
		HTTP_REQUEST_HEADER_FIELDS_TOO_LARGE = 431,
		HTTP_INTERNAL_SERVER_ERROR = 500,
		HTTP_NOT_IMPLEMENTED = 501,
		HTTP_BAD_GATEWAY = 502,
		HTTP_SERVICE_UNAVAILABLE = 503,
		HTTP_GATEWAY_TIMEOUT = 504,
		HTTP_VERSION_NOT_SUPPORTED = 505
	};

	// "Unknown" for any code this server does not emit.
	static const char	*reason(unsigned code);

	static bool	hasBody(unsigned code);
	static bool	isSuccess(unsigned code);
	static bool	isRedirect(unsigned code);
	static bool	isError(unsigned code);

private:
	HttpStatus(void);
	HttpStatus(const HttpStatus &other);
	HttpStatus &operator=(const HttpStatus &other);
};

#endif
