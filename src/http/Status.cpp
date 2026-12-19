#include "http/Status.hpp"

namespace webserv
{
namespace http
{

const char *Status::reason(unsigned code)
{
	switch (code)
	{
	case Ok: return "OK";
	case Created: return "Created";
	case NoContent: return "No Content";
	case PartialContent: return "Partial Content";
	case MovedPermanently: return "Moved Permanently";
	case Found: return "Found";
	case NotModified: return "Not Modified";
	case BadRequest: return "Bad Request";
	case Forbidden: return "Forbidden";
	case NotFound: return "Not Found";
	case MethodNotAllowed: return "Method Not Allowed";
	case RequestTimeout: return "Request Timeout";
	case Conflict: return "Conflict";
	case LengthRequired: return "Length Required";
	case ContentTooLarge: return "Content Too Large";
	case UriTooLong: return "URI Too Long";
	case RequestHeaderFieldsTooLarge: return "Request Header Fields Too Large";
	case InternalServerError: return "Internal Server Error";
	case NotImplemented: return "Not Implemented";
	case BadGateway: return "Bad Gateway";
	case ServiceUnavailable: return "Service Unavailable";
	case GatewayTimeout: return "Gateway Timeout";
	case HttpVersionNotSupported: return "HTTP Version Not Supported";
	default: return "Unknown";
	}
}

bool Status::hasBody(unsigned code)
{
	return code != NoContent && code != NotModified;
}

bool Status::isSuccess(unsigned code)
{
	return code >= 200U && code <= 299U;
}

bool Status::isRedirect(unsigned code)
{
	return code == MovedPermanently || code == Found;
}

bool Status::isError(unsigned code)
{
	return code >= 400U && code <= 599U;
}

} // namespace http
} // namespace webserv
