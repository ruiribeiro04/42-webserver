#include "RequestParser.hpp"
#include "Error.hpp"
#include "HttpError.hpp"
#include "HttpMethod.hpp"
#include "HttpStatus.hpp"
#include "Str.hpp"
#include "UriError.hpp"

# include <climits>
# include <cstddef>
# include <string>

const std::size_t	RequestParser::MAX_HEAD_SIZE = 8UL * 1024UL;
const std::size_t	RequestParser::MAX_HEADER_COUNT = 100;
const std::size_t	RequestParser::MAX_CHUNK_LINE = 1024;
const std::size_t	RequestParser::MAX_TRAILER_COUNT = 100;
const unsigned long	RequestParser::DEFAULT_BODY_LIMIT = 1024UL * 1024UL;

static bool	isDigit(char character)
{
	return (character >= '0' && character <= '9');
}

static bool	allDigits(const std::string &value)
{
	if (value.empty())
	{
		return (false);
	}
	for (std::size_t index = 0; index < value.size(); ++index)
	{
		if (!isDigit(value[index]))
		{
			return (false);
		}
	}
	return (true);
}

static int	hexValue(char character)
{
	if (character >= '0' && character <= '9')
	{
		return (character - '0');
	}
	if (character >= 'a' && character <= 'f')
	{
		return (character - 'a' + 10);
	}
	if (character >= 'A' && character <= 'F')
	{
		return (character - 'A' + 10);
	}
	return (-1);
}

static bool	isAlphaNumeric(unsigned char byte)
{
	return ((byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z')
		|| (byte >= '0' && byte <= '9'));
}

// tchar from RFC 9110: the characters allowed in a token (method names,
// header field names).
static bool	isTokenCharacter(unsigned char byte)
{
	if (isAlphaNumeric(byte))
	{
		return (true);
	}
	switch (byte)
	{
	case '!':
	case '#':
	case '$':
	case '%':
	case '&':
	case '\'':
	case '*':
	case '+':
	case '-':
	case '.':
	case '^':
	case '_':
	case '`':
	case '|':
	case '~':
		return (true);
	}
	return (false);
}

static bool	isToken(const std::string &value)
{
	if (value.empty())
	{
		return (false);
	}
	for (std::size_t index = 0; index < value.size(); ++index)
	{
		if (!isTokenCharacter(static_cast<unsigned char>(value[index])))
		{
			return (false);
		}
	}
	return (true);
}

// Bytes below 0x20 (except the horizontal tab) and 0x7F are never valid in a
// field value or a request target.
static bool	hasControlCharacter(const std::string &value)
{
	for (std::size_t index = 0; index < value.size(); ++index)
	{
		const unsigned char	byte = static_cast<unsigned char>(value[index]);

		if ((byte < 0x20U && byte != '\t') || byte == 0x7FU)
		{
			return (true);
		}
	}
	return (false);
}

static bool	isHostCharacter(unsigned char byte)
{
	if (isAlphaNumeric(byte))
	{
		return (true);
	}
	return (byte == '.' || byte == '-' || byte == '_' || byte == ':'
		|| byte == '[' || byte == ']');
}

static bool	isValidHost(const std::string &value)
{
	if (value.empty())
	{
		return (false);
	}
	for (std::size_t index = 0; index < value.size(); ++index)
	{
		if (!isHostCharacter(static_cast<unsigned char>(value[index])))
		{
			return (false);
		}
	}
	return (true);
}

static bool	nextLine(Buffer &input, std::string &line, std::size_t limit,
	unsigned overflowStatus, const char *what)
{
	std::size_t	position = 0;

	if (!input.find("\r\n", 0, position))
	{
		if (input.size() > limit)
		{
			throw HttpError(overflowStatus, std::string(what) + " is too long");
		}
		return (false);
	}
	if (position > limit)
	{
		throw HttpError(overflowStatus, std::string(what) + " is too long");
	}
	line.assign(input.data(), position);
	input.consume(position + 2);
	return (true);
}

static Uri	decodeTarget(const std::string &target)
{
	try
	{
		return (Uri(target));
	}
	catch (const UriError &)
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST, "invalid request target");
	}
}

static void	parseVersion(const std::string &text, int &major, int &minor)
{
	if (!Str::startsWith(text, "HTTP/"))
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST, "malformed HTTP version");
	}
	const std::string	rest = text.substr(5);
	const std::size_t	dot = rest.find('.');

	if (dot == std::string::npos || dot == 0 || dot + 1 >= rest.size()
		|| rest.size() - dot - 1 > 2 || dot > 2)
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST, "malformed HTTP version");
	}
	const std::string	majorText = rest.substr(0, dot);
	const std::string	minorText = rest.substr(dot + 1);

	if (!allDigits(majorText) || !allDigits(minorText))
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST, "malformed HTTP version");
	}
	major = 0;
	for (std::size_t index = 0; index < majorText.size(); ++index)
	{
		major = major * 10 + (majorText[index] - '0');
	}
	minor = 0;
	for (std::size_t index = 0; index < minorText.size(); ++index)
	{
		minor = minor * 10 + (minorText[index] - '0');
	}
	if (!((major == 1 && minor == 0) || (major == 1 && minor == 1)))
	{
		throw HttpError(HttpStatus::HTTP_VERSION_NOT_SUPPORTED,
			"unsupported HTTP version");
	}
}

static void	collectConnectionTokens(const Headers &headers, bool &close,
	bool &keepAlive)
{
	for (std::size_t index = 0; index < headers.size(); ++index)
	{
		if (!Str::equalsIgnoreCase(headers.nameAt(index), "connection"))
		{
			continue;
		}
		const std::vector<std::string>	tokens = Str::split(
				Str::toLowerAscii(headers.valueAt(index)), ',');

		for (std::size_t position = 0; position < tokens.size(); ++position)
		{
			const std::string	token = Str::trim(tokens[position]);

			if (token == "close")
			{
				close = true;
			}
			else if (token == "keep-alive")
			{
				keepAlive = true;
			}
		}
	}
}

static unsigned long	parseChunkSizeValue(const std::string &text)
{
	if (text.empty() || text.size() > 16)
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST, "invalid chunk size");
	}
	unsigned long	size = 0;

	for (std::size_t index = 0; index < text.size(); ++index)
	{
		const int	digit = hexValue(text[index]);

		if (digit < 0)
		{
			throw HttpError(HttpStatus::HTTP_BAD_REQUEST, "invalid chunk size");
		}
		if (size > (ULONG_MAX - static_cast<unsigned long>(digit)) / 16UL)
		{
			throw HttpError(HttpStatus::HTTP_CONTENT_TOO_LARGE,
				"chunk size is too large");
		}
		size = size * 16UL + static_cast<unsigned long>(digit);
	}
	return (size);
}

RequestParser::RequestParser(void)
	: _stage(REQUEST_LINE), _headDone(false), _method(), _methodMask(0),
	_target(), _uri("/"), _host(), _authority(), _majorVersion(0),
	_minorVersion(0), _headers(), _keepAlive(false), _expectsContinue(false),
	_hasBody(false), _chunked(false), _contentLength(0),
	_bodyLimit(DEFAULT_BODY_LIMIT), _remaining(0), _headBytes(0),
	_trailerCount(0), _trailerBytes(0), _body(), _request()
{
}

RequestParser::RequestParser(const RequestParser &other)
	: _stage(other._stage), _headDone(other._headDone),
	_method(other._method), _methodMask(other._methodMask),
	_target(other._target), _uri(other._uri), _host(other._host),
	_authority(other._authority), _majorVersion(other._majorVersion),
	_minorVersion(other._minorVersion), _headers(other._headers),
	_keepAlive(other._keepAlive),
	_expectsContinue(other._expectsContinue), _hasBody(other._hasBody),
	_chunked(other._chunked), _contentLength(other._contentLength),
	_bodyLimit(other._bodyLimit), _remaining(other._remaining),
	_headBytes(other._headBytes), _trailerCount(other._trailerCount),
	_trailerBytes(other._trailerBytes), _body(other._body),
	_request(other._request)
{
}

RequestParser &RequestParser::operator=(const RequestParser &other)
{
	if (this != &other)
	{
		_stage = other._stage;
		_headDone = other._headDone;
		_method = other._method;
		_methodMask = other._methodMask;
		_target = other._target;
		_uri = other._uri;
		_host = other._host;
		_authority = other._authority;
		_majorVersion = other._majorVersion;
		_minorVersion = other._minorVersion;
		_headers = other._headers;
		_keepAlive = other._keepAlive;
		_expectsContinue = other._expectsContinue;
		_hasBody = other._hasBody;
		_chunked = other._chunked;
		_contentLength = other._contentLength;
		_bodyLimit = other._bodyLimit;
		_remaining = other._remaining;
		_headBytes = other._headBytes;
		_trailerCount = other._trailerCount;
		_trailerBytes = other._trailerBytes;
		_body = other._body;
		_request = other._request;
	}
	return (*this);
}

RequestParser::~RequestParser(void)
{
}

void	RequestParser::reset(void)
{
	_stage = REQUEST_LINE;
	_headDone = false;
	_method.clear();
	_methodMask = 0;
	_target.clear();
	_uri = Uri("/");
	_host.clear();
	_authority.clear();
	_majorVersion = 0;
	_minorVersion = 0;
	_headers = Headers();
	_keepAlive = false;
	_expectsContinue = false;
	_hasBody = false;
	_chunked = false;
	_contentLength = 0;
	_bodyLimit = DEFAULT_BODY_LIMIT;
	_remaining = 0;
	_headBytes = 0;
	_trailerCount = 0;
	_trailerBytes = 0;
	_body.clear();
	_request = Request();
}

bool	RequestParser::headComplete(void) const
{
	return (_headDone);
}

bool	RequestParser::complete(void) const
{
	return (_stage == DONE);
}

bool	RequestParser::consumeHead(Buffer &input)
{
	while (_stage == REQUEST_LINE || _stage == HEADERS)
	{
		std::string	line;

		if (_stage == REQUEST_LINE)
		{
			if (!nextLine(input, line, MAX_HEAD_SIZE,
					HttpStatus::HTTP_URI_TOO_LONG, "request line"))
			{
				return (false);
			}
		}
		else if (!nextLine(input, line, MAX_HEAD_SIZE,
				HttpStatus::HTTP_REQUEST_HEADER_FIELDS_TOO_LARGE,
				"header line"))
		{
			return (false);
		}
		_headBytes += line.size() + 2;
		if (_headBytes > MAX_HEAD_SIZE)
		{
			throw HttpError(
				HttpStatus::HTTP_REQUEST_HEADER_FIELDS_TOO_LARGE,
				"request head is too large");
		}
		if (_stage == REQUEST_LINE)
		{
			parseRequestLine(line);
			_stage = HEADERS;
			continue;
		}
		if (line.empty())
		{
			finishHead();
			return (true);
		}
		parseHeader(line);
	}
	return (true);
}

void	RequestParser::parseRequestLine(const std::string &line)
{
	const std::size_t	first = line.find(' ');
	const std::size_t	second = first == std::string::npos
			? std::string::npos : line.find(' ', first + 1);

	if (first == std::string::npos || second == std::string::npos
		|| line.find(' ', second + 1) != std::string::npos)
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"malformed request line");
	}
	const std::string	method = line.substr(0, first);
	const std::string	target = line.substr(first + 1, second - first - 1);
	const std::string	version = line.substr(second + 1);

	if (!isToken(method) || method.size() > 32 || target.empty()
		|| version.empty())
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"malformed request line");
	}
	const int	mask = HttpMethod::fromName(method);

	if (mask == 0)
	{
		throw HttpError(HttpStatus::HTTP_NOT_IMPLEMENTED,
			"unsupported method '" + method + "'");
	}
	_method = method;
	_methodMask = mask;
	_target = target;
	parseVersion(version, _majorVersion, _minorVersion);
	parseTarget(target);
}

void	RequestParser::parseTarget(const std::string &target)
{
	if (target[0] == '/')
	{
		if (target.find('#') != std::string::npos)
		{
			throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
				"fragment in request target");
		}
		_authority.clear();
		_uri = decodeTarget(target);
		return;
	}

	const std::string	lower = Str::toLowerAscii(target);
	std::size_t			offset = 0;

	if (Str::startsWith(lower, "http://"))
	{
		offset = 7;
	}
	else if (Str::startsWith(lower, "https://"))
	{
		offset = 8;
	}
	else
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"unsupported request-target form");
	}
	if (target.find('#') != std::string::npos)
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"fragment in request target");
	}
	const std::size_t	slash = target.find('/', offset);

	if (slash == std::string::npos)
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"absolute request target has no path");
	}
	const std::string	authority = target.substr(offset, slash - offset);

	if (!isValidHost(authority))
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"invalid request-target authority");
	}
	_authority = authority;
	_uri = decodeTarget(target.substr(slash));
}

void	RequestParser::parseHeader(const std::string &line)
{
	if (line[0] == ' ' || line[0] == '\t')
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"obsolete header line folding");
	}
	const std::size_t	colon = line.find(':');

	if (colon == std::string::npos || colon == 0)
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"malformed header line");
	}
	const std::string	name = line.substr(0, colon);

	if (!isToken(name))
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"invalid header field name");
	}
	if (_headers.size() >= MAX_HEADER_COUNT)
	{
		throw HttpError(
			HttpStatus::HTTP_REQUEST_HEADER_FIELDS_TOO_LARGE,
			"too many header fields");
	}
	const std::string	value = Str::trim(line.substr(colon + 1));

	if (hasControlCharacter(value))
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"control character in a header value");
	}
	_headers.add(name, value);
}

void	RequestParser::finishHead(void)
{
	_headDone = true;

	const std::size_t	hostCount = _headers.count("host");
	std::string			hostValue;

	if (hostCount > 1)
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST, "duplicate Host header");
	}
	if (hostCount == 1)
	{
		_headers.get("host", hostValue);
		hostValue = Str::toLowerAscii(Str::trim(hostValue));
		if (!isValidHost(hostValue))
		{
			throw HttpError(HttpStatus::HTTP_BAD_REQUEST, "invalid Host header");
		}
	}
	if (!_authority.empty())
	{
		const std::string	authority = Str::toLowerAscii(_authority);

		if (hostCount == 1 && !Str::equalsIgnoreCase(hostValue, authority))
		{
			throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
				"Host header does not match the request target");
		}
		if (hostCount == 0)
		{
			hostValue = authority;
		}
	}
	// RFC 9112 3.2: an absolute-form target carries the authority itself, so
	// only origin-form requests on HTTP/1.1 require a Host field.
	if (hostCount == 0 && _authority.empty() && _majorVersion == 1
		&& _minorVersion == 1)
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"HTTP/1.1 request without Host");
	}
	_host = hostValue;

	bool	close = false;
	bool	keepAlive = false;

	collectConnectionTokens(_headers, close, keepAlive);
	_keepAlive = (_majorVersion == 1 && _minorVersion == 1)
			? !close : keepAlive;

	const std::size_t	expectCount = _headers.count("expect");

	if (expectCount > 1)
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"duplicate Expect header");
	}
	if (expectCount == 1)
	{
		std::string	expectation;

		_headers.get("expect", expectation);
		expectation = Str::toLowerAscii(Str::trim(expectation));
		if (expectation != "100-continue")
		{
			throw HttpError(HttpStatus::HTTP_NOT_IMPLEMENTED,
				"unsupported expectation '" + expectation + "'");
		}
		_expectsContinue = true;
	}

	const std::size_t	lengthCount = _headers.count("content-length");
	const std::size_t	encodingCount = _headers.count(
			"transfer-encoding");

	if (lengthCount > 1 || encodingCount > 1)
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"duplicate framing header");
	}
	if (lengthCount != 0 && encodingCount != 0)
	{
		throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
			"Content-Length and Transfer-Encoding conflict");
	}
	if (encodingCount == 1)
	{
		std::string	encoding;

		_headers.get("transfer-encoding", encoding);
		if (!Str::equalsIgnoreCase(Str::trim(encoding), "chunked"))
		{
			throw HttpError(HttpStatus::HTTP_NOT_IMPLEMENTED,
				"unsupported transfer coding");
		}
		_chunked = true;
		_hasBody = true;
		_stage = CHUNK_SIZE;
		return;
	}
	if (lengthCount == 1)
	{
		std::string	length;

		_headers.get("content-length", length);
		if (!Str::parseUnsigned(Str::trim(length), _contentLength))
		{
			throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
				"invalid Content-Length");
		}
		_hasBody = _contentLength != 0;
		_remaining = _contentLength;
		_stage = _hasBody ? LENGTH_BODY : DONE;
	}
	else
	{
		_stage = DONE;
	}
	if (_stage == DONE)
	{
		completeRequest();
	}
}

void	RequestParser::setBodyLimit(unsigned long limit)
{
	_bodyLimit = limit;
}

unsigned long	RequestParser::bodyLimit(void) const
{
	return (_bodyLimit);
}

bool	RequestParser::consumeBody(Buffer &input)
{
	if (!_headDone)
	{
		throw Error("RequestParser::consumeBody: head is not complete");
	}

	for (;;)
	{
		switch (_stage)
		{
		case DONE:
			return (true);
		case LENGTH_BODY:
		{
			ensureBodyRoom(_remaining);
			const std::size_t	take = input.size()
					< static_cast<std::size_t>(_remaining)
					? input.size()
					: static_cast<std::size_t>(_remaining);

			if (take != 0)
			{
				_body.append(input.data(), take);
				input.consume(take);
				_remaining -= static_cast<unsigned long>(take);
			}
			if (_remaining != 0)
			{
				return (false);
			}
			completeRequest();
			return (true);
		}
		case CHUNK_SIZE:
		{
			std::string	line;

			if (!nextLine(input, line, MAX_CHUNK_LINE,
					HttpStatus::HTTP_BAD_REQUEST, "chunk size line"))
			{
				return (false);
			}
			const std::size_t	semicolon = line.find(';');
			const std::string	sizeText = Str::trim(
					semicolon == std::string::npos
					? line : line.substr(0, semicolon));
			const unsigned long	size = parseChunkSizeValue(sizeText);

			if (size == 0)
			{
				_stage = TRAILERS;
				_trailerCount = 0;
				_trailerBytes = 0;
				continue;
			}
			ensureBodyRoom(size);
			_remaining = size;
			_stage = CHUNK_DATA;
			continue;
		}
		case CHUNK_DATA:
		{
			const std::size_t	take = input.size()
					< static_cast<std::size_t>(_remaining)
					? input.size()
					: static_cast<std::size_t>(_remaining);

			if (take != 0)
			{
				_body.append(input.data(), take);
				input.consume(take);
				_remaining -= static_cast<unsigned long>(take);
			}
			if (_remaining != 0)
			{
				return (false);
			}
			_stage = CHUNK_DATA_CRLF;
			continue;
		}
		case CHUNK_DATA_CRLF:
		{
			if (input.size() < 2)
			{
				return (false);
			}
			const char	*data = input.data();

			if (data[0] != '\r' || data[1] != '\n')
			{
				throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
					"missing CRLF after chunk data");
			}
			input.consume(2);
			_stage = CHUNK_SIZE;
			continue;
		}
		case TRAILERS:
		{
			std::string	line;

			if (!nextLine(input, line, MAX_HEAD_SIZE,
					HttpStatus::HTTP_REQUEST_HEADER_FIELDS_TOO_LARGE,
					"trailer line"))
			{
				return (false);
			}
			_trailerBytes += line.size() + 2;
			if (_trailerBytes > MAX_HEAD_SIZE)
			{
				throw HttpError(
					HttpStatus::HTTP_REQUEST_HEADER_FIELDS_TOO_LARGE,
					"trailers are too large");
			}
			if (line.empty())
			{
				completeRequest();
				return (true);
			}
			if (line[0] == ' ' || line[0] == '\t'
				|| line.find(':') == std::string::npos)
			{
				throw HttpError(HttpStatus::HTTP_BAD_REQUEST,
					"malformed trailer line");
			}
			++_trailerCount;
			if (_trailerCount > MAX_TRAILER_COUNT)
			{
				throw HttpError(
					HttpStatus::HTTP_REQUEST_HEADER_FIELDS_TOO_LARGE,
					"too many trailers");
			}
			continue;
		}
		case REQUEST_LINE:
		case HEADERS:
			throw Error("RequestParser::consumeBody: head is not complete");
		}
	}
}

const Request	&RequestParser::request(void) const
{
	if (_stage != DONE)
	{
		throw Error("RequestParser::request: request is not complete");
	}
	return (_request);
}

const std::string	&RequestParser::method(void) const
{
	return (_method);
}

int	RequestParser::methodMask(void) const
{
	return (_methodMask);
}

const std::string	&RequestParser::target(void) const
{
	return (_target);
}

const Uri	&RequestParser::uri(void) const
{
	return (_uri);
}

const std::string	&RequestParser::host(void) const
{
	return (_host);
}

int	RequestParser::majorVersion(void) const
{
	return (_majorVersion);
}

int	RequestParser::minorVersion(void) const
{
	return (_minorVersion);
}

const Headers	&RequestParser::headers(void) const
{
	return (_headers);
}

bool	RequestParser::keepAlive(void) const
{
	return (_keepAlive);
}

bool	RequestParser::expectsContinue(void) const
{
	return (_expectsContinue);
}

bool	RequestParser::hasBody(void) const
{
	return (_hasBody);
}

unsigned long	RequestParser::contentLength(void) const
{
	return (_contentLength);
}

bool	RequestParser::chunked(void) const
{
	return (_chunked);
}

void	RequestParser::ensureBodyRoom(unsigned long additional) const
{
	const unsigned long	have = static_cast<unsigned long>(_body.size());

	if (additional > _bodyLimit || have > _bodyLimit - additional)
	{
		throw HttpError(HttpStatus::HTTP_CONTENT_TOO_LARGE,
			"request body is larger than client_max_body_size");
	}
}

void	RequestParser::completeRequest(void)
{
	_stage = DONE;
	buildRequest();
}

void	RequestParser::buildRequest(void)
{
	_request = Request(_method, _methodMask, _target, _uri, _host,
			_majorVersion, _minorVersion, _headers, _body, _keepAlive,
			_expectsContinue);
}
