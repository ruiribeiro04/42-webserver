#ifndef WEBSERV_HTTP_STATUS_HPP
# define WEBSERV_HTTP_STATUS_HPP

namespace webserv
{
namespace http
{

// HTTP status codes used by the server, with RFC 9110 reason phrases.
class Status
{
public:
	enum Code
	{
		Ok = 200,
		Created = 201,
		NoContent = 204,
		PartialContent = 206,
		MovedPermanently = 301,
		Found = 302,
		NotModified = 304,
		BadRequest = 400,
		Forbidden = 403,
		NotFound = 404,
		MethodNotAllowed = 405,
		RequestTimeout = 408,
		Conflict = 409,
		LengthRequired = 411,
		ContentTooLarge = 413,
		UriTooLong = 414,
		RequestHeaderFieldsTooLarge = 431,
		InternalServerError = 500,
		NotImplemented = 501,
		BadGateway = 502,
		ServiceUnavailable = 503,
		GatewayTimeout = 504,
		HttpVersionNotSupported = 505
	};

	// "Unknown" for any code this server does not emit.
	static const char	*reason(unsigned code);

	static bool	hasBody(unsigned code);
	static bool	isSuccess(unsigned code);
	static bool	isRedirect(unsigned code);
	static bool	isError(unsigned code);

private:
	Status();
};

} // namespace http
} // namespace webserv

#endif
