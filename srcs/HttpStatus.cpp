#include "HttpStatus.hpp"

const char	*HttpStatus::reason(unsigned code)
{
	switch (code)
	{
	case HTTP_OK:
		return ("OK");
	case HTTP_CREATED:
		return ("Created");
	case HTTP_NO_CONTENT:
		return ("No Content");
	case HTTP_PARTIAL_CONTENT:
		return ("Partial Content");
	case HTTP_MOVED_PERMANENTLY:
		return ("Moved Permanently");
	case HTTP_FOUND:
		return ("Found");
	case HTTP_SEE_OTHER:
		return ("See Other");
	case HTTP_NOT_MODIFIED:
		return ("Not Modified");
	case HTTP_TEMPORARY_REDIRECT:
		return ("Temporary Redirect");
	case HTTP_PERMANENT_REDIRECT:
		return ("Permanent Redirect");
	case HTTP_BAD_REQUEST:
		return ("Bad Request");
	case HTTP_FORBIDDEN:
		return ("Forbidden");
	case HTTP_NOT_FOUND:
		return ("Not Found");
	case HTTP_METHOD_NOT_ALLOWED:
		return ("Method Not Allowed");
	case HTTP_REQUEST_TIMEOUT:
		return ("Request Timeout");
	case HTTP_CONFLICT:
		return ("Conflict");
	case HTTP_LENGTH_REQUIRED:
		return ("Length Required");
	case HTTP_CONTENT_TOO_LARGE:
		return ("Content Too Large");
	case HTTP_URI_TOO_LONG:
		return ("URI Too Long");
	case HTTP_REQUEST_HEADER_FIELDS_TOO_LARGE:
		return ("Request Header Fields Too Large");
	case HTTP_INTERNAL_SERVER_ERROR:
		return ("Internal Server Error");
	case HTTP_NOT_IMPLEMENTED:
		return ("Not Implemented");
	case HTTP_BAD_GATEWAY:
		return ("Bad Gateway");
	case HTTP_SERVICE_UNAVAILABLE:
		return ("Service Unavailable");
	case HTTP_GATEWAY_TIMEOUT:
		return ("Gateway Timeout");
	case HTTP_VERSION_NOT_SUPPORTED:
		return ("HTTP Version Not Supported");
	default:
		return ("Unknown");
	}
}

bool	HttpStatus::hasBody(unsigned code)
{
	return (code != HTTP_NO_CONTENT && code != HTTP_NOT_MODIFIED);
}

bool	HttpStatus::isSuccess(unsigned code)
{
	return (code >= 200U && code <= 299U);
}

bool	HttpStatus::isRedirect(unsigned code)
{
	return (code == HTTP_MOVED_PERMANENTLY || code == HTTP_FOUND
		|| code == HTTP_SEE_OTHER || code == HTTP_TEMPORARY_REDIRECT
		|| code == HTTP_PERMANENT_REDIRECT);
}

bool	HttpStatus::isError(unsigned code)
{
	return (code >= 400U && code <= 599U);
}
