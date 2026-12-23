#include "CgiHandler.hpp"
#include "HttpStatus.hpp"
#include "Str.hpp"
#include "Version.hpp"

# include <cctype>
# include <cstddef>
# include <map>
# include <string>
# include <vector>

const std::size_t	CgiHandler::MAX_HEADER_SIZE = 8192;

static const char *const	ENV_GATEWAY = "GATEWAY_INTERFACE=CGI/1.1";

static std::string	hostWithoutPort(const std::string &host)
{
	if (host.empty())
	{
		return (host);
	}
	if (host[0] == '[')
	{
		const std::size_t	close = host.find(']');

		if (close != std::string::npos)
		{
			return (host.substr(0, close + 1));
		}
		return (host);
	}
	const std::size_t	colon = host.find_last_of(':');

	if (colon != std::string::npos && colon != 0
		&& host.find(':') == colon)
	{
		return (host.substr(0, colon));
	}
	return (host);
}

static std::string	envName(const std::string &header)
{
	std::string	name("HTTP_");

	for (std::size_t index = 0; index < header.size(); ++index)
	{
		char	character = header[index];

		if (character == '-')
		{
			character = '_';
		}
		name.push_back(static_cast<char>(std::toupper(
				static_cast<unsigned char>(character))));
	}
	return (name);
}

static bool	isRequestSpecificHeader(const std::string &name)
{
	return (Str::equalsIgnoreCase(name, "content-type")
		|| Str::equalsIgnoreCase(name, "content-length")
		|| Str::equalsIgnoreCase(name, "connection")
		|| Str::equalsIgnoreCase(name, "transfer-encoding")
		|| Str::equalsIgnoreCase(name, "expect"));
}

CgiHandler::CgiHandler(void)
	: _process(), _headerBytes(), _headers(), _headersReady(false),
	_malformed(false), _status(HttpStatus::HTTP_OK),
	_hasContentLength(false), _contentLength(0), _remaining(0)
{
}

CgiHandler::~CgiHandler(void)
{
}

void	CgiHandler::buildEnvironment(const Request &request,
	const Location &location, const std::string &scriptPath,
	const std::string &scriptName, const std::string &peerHost,
	int peerPort, int localPort, std::vector<std::string> &environment) const
{
	std::string	protocol("HTTP/");

	protocol += Str::fromUnsigned(static_cast<unsigned long>(
			request.majorVersion()));
	protocol += ".";
	protocol += Str::fromUnsigned(static_cast<unsigned long>(
			request.minorVersion()));
	environment.clear();
	environment.push_back(ENV_GATEWAY);
	environment.push_back(std::string("SERVER_SOFTWARE=") + Version::STRING);
	environment.push_back("SERVER_PROTOCOL=" + protocol);
	environment.push_back("SERVER_NAME=" + hostWithoutPort(request.host()));
	environment.push_back("SERVER_PORT=" + Str::fromUnsigned(
			static_cast<unsigned long>(localPort)));
	environment.push_back("REQUEST_METHOD=" + request.method());
	environment.push_back("REQUEST_URI=" + request.target());
	environment.push_back("QUERY_STRING=" + request.uri().query());
	environment.push_back("DOCUMENT_ROOT=" + location.root());
	std::string	scriptFileName = scriptPath;

	// The child chdirs into the script directory; interpreters such as
	// php-cgi resolve SCRIPT_FILENAME against that working directory, so a
	// relative configured root needs the basename rather than the full
	// relative path.
	if (!scriptFileName.empty() && scriptFileName[0] != '/')
	{
		const std::size_t	slash = scriptFileName.find_last_of('/');

		if (slash != std::string::npos)
		{
			scriptFileName = scriptFileName.substr(slash + 1);
		}
	}
	environment.push_back("SCRIPT_NAME=" + scriptName);
	environment.push_back("SCRIPT_FILENAME=" + scriptFileName);
	environment.push_back("PATH_INFO=");
	environment.push_back("PATH_TRANSLATED=");
	environment.push_back("REMOTE_ADDR=" + peerHost);
	environment.push_back("REMOTE_PORT=" + Str::fromUnsigned(
			static_cast<unsigned long>(peerPort)));
	environment.push_back("CONTENT_LENGTH=" + Str::fromUnsigned(
			static_cast<unsigned long>(request.body().size())));
	environment.push_back("REDIRECT_STATUS=200");
	environment.push_back("PATH=/usr/local/bin:/usr/bin:/bin");

	std::string	contentType;

	if (request.headers().get("content-type", contentType))
	{
		environment.push_back("CONTENT_TYPE=" + contentType);
	}

	std::map<std::string, std::string>	httpHeaders;

	for (std::size_t index = 0; index < request.headers().size(); ++index)
	{
		const std::string	&name = request.headers().nameAt(index);
		const std::string	&value = request.headers().valueAt(index);

		if (isRequestSpecificHeader(name))
		{
			continue;
		}
		const std::string	key = envName(name);
		std::map<std::string, std::string>::iterator	found =
			httpHeaders.find(key);

		if (found == httpHeaders.end())
		{
			httpHeaders[key] = value;
		}
		else
		{
			found->second += ", ";
			found->second += value;
		}
	}
	for (std::map<std::string, std::string>::const_iterator it =
			httpHeaders.begin(); it != httpHeaders.end(); ++it)
	{
		environment.push_back(it->first + "=" + it->second);
	}
}

void	CgiHandler::start(const Request &request, const Location &location,
	const std::string &scriptPath, const std::string &scriptName,
	const std::string &interpreter, const std::string &peerHost,
	int peerPort, int localPort)
{
	_headerBytes.clear();
	_headers = Headers();
	_headersReady = false;
	_malformed = false;
	_status = HttpStatus::HTTP_OK;
	_hasContentLength = false;
	_contentLength = 0;
	_remaining = 0;
	if (interpreter.empty() || scriptPath.empty())
	{
		_malformed = true;
		return;
	}

	std::vector<std::string>	environment;

	buildEnvironment(request, location, scriptPath, scriptName, peerHost,
		peerPort, localPort, environment);
	_process.start(interpreter, scriptPath, environment, request.body());
}

int	CgiHandler::inputFd(void) const
{
	return (_process.inputFd());
}

int	CgiHandler::outputFd(void) const
{
	return (_process.outputFd());
}

bool	CgiHandler::pumpInput(void)
{
	return (_process.pumpInput());
}

bool	CgiHandler::readOutput(std::string &body)
{
	char		buffer[65536];
	std::size_t	count = 0;

	body.clear();
	if (_malformed)
	{
		return (false);
	}
	if (!_process.readOutput(buffer, sizeof(buffer), count))
	{
		// EOF and a read failure both return false; the flag distinguishes
		// them for the caller without inspecting errno.
		return (false);
	}
	if (_headersReady)
	{
		if (_hasContentLength)
		{
			const std::size_t	remaining =
				static_cast<std::size_t>(_remaining);
			const std::size_t	take = count < remaining ? count : remaining;

			body.assign(buffer, take);
			_remaining -= static_cast<unsigned long>(take);
		}
		else
		{
			body.assign(buffer, count);
		}
		return (true);
	}
	_headerBytes.append(buffer, count);
	const std::size_t	endCrlf = _headerBytes.find("\r\n\r\n");
	const std::size_t	endLf = _headerBytes.find("\n\n");

	if (endCrlf == std::string::npos && endLf == std::string::npos)
	{
		if (_headerBytes.size() > MAX_HEADER_SIZE)
		{
			_malformed = true;
		}
		return (true);
	}
	const bool			crlf = endCrlf != std::string::npos;
	const std::size_t	position = crlf ? endCrlf : endLf;

	if (position > MAX_HEADER_SIZE)
	{
		_malformed = true;
		return (true);
	}
	const std::string	block = _headerBytes.substr(0, position);
	const std::size_t	bodyStart = position + (crlf ? 4 : 2);

	if (bodyStart < _headerBytes.size())
	{
		body = _headerBytes.substr(bodyStart);
	}
	_headerBytes.clear();
	parseHeaders(block);
	if (_malformed || !_hasContentLength)
	{
		return (true);
	}
	const std::size_t	remaining =
		static_cast<std::size_t>(_remaining);
	const std::size_t	take = body.size() < remaining ? body.size() : remaining;

	body.resize(take);
	_remaining -= static_cast<unsigned long>(take);
	return (true);
}

void	CgiHandler::parseHeaders(const std::string &block)
{
	std::string	normalised = block;

	for (std::size_t index = 0; index < normalised.size(); ++index)
	{
		if (normalised[index] == '\r' && index + 1 < normalised.size()
			&& normalised[index + 1] == '\n')
		{
			normalised.erase(index, 1);
		}
	}
	std::size_t	lineStart = 0;

	while (lineStart <= normalised.size())
	{
		const std::size_t	lineEnd = normalised.find('\n', lineStart);
		const std::string	line = normalised.substr(lineStart,
				lineEnd == std::string::npos ? std::string::npos
				: lineEnd - lineStart);

		if (!line.empty())
		{
			const std::size_t	colon = line.find(':');

			if (colon == std::string::npos)
			{
				_malformed = true;
				return;
			}
			const std::string	name = Str::trim(line.substr(0, colon));
			const std::string	value = Str::trim(line.substr(colon + 1));

			if (Str::equalsIgnoreCase(name, "Status"))
			{
				unsigned long		code = 0;
				const std::size_t	space = value.find(' ');
				const std::string	digits = space == std::string::npos
					? value : value.substr(0, space);

				if (!Str::parseUnsigned(digits, code) || code < 100
					|| code > 599)
				{
					_malformed = true;
					return;
				}
				_status = static_cast<unsigned>(code);
			}
			else if (Str::equalsIgnoreCase(name, "Content-Length"))
			{
				unsigned long	length = 0;

				if (_hasContentLength
					|| !Str::parseUnsigned(value, length))
				{
					_malformed = true;
					return;
				}
				_hasContentLength = true;
				_contentLength = length;
				_remaining = length;
			}
			else if (Str::equalsIgnoreCase(name, "Transfer-Encoding")
				|| Str::equalsIgnoreCase(name, "Connection"))
			{
				// The server frames the response itself.
			}
			else
			{
				_headers.add(name, value);
			}
		}
		if (lineEnd == std::string::npos)
		{
			break;
		}
		lineStart = lineEnd + 1;
	}
	if (!_headers.has("Content-Type"))
	{
		_headers.add("Content-Type", "text/html; charset=utf-8");
	}
	_headersReady = true;
}

bool	CgiHandler::headersReady(void) const
{
	return (_headersReady);
}

bool	CgiHandler::malformed(void) const
{
	return (_malformed);
}

unsigned	CgiHandler::status(void) const
{
	return (_status);
}

const Headers	&CgiHandler::headers(void) const
{
	return (_headers);
}

bool	CgiHandler::hasContentLength(void) const
{
	return (_hasContentLength);
}

unsigned long	CgiHandler::contentLength(void) const
{
	return (_contentLength);
}

unsigned long	CgiHandler::contentRemaining(void) const
{
	return (_remaining);
}

bool	CgiHandler::inputError(void) const
{
	return (_process.inputError());
}

bool	CgiHandler::outputError(void) const
{
	return (_process.outputError());
}

void	CgiHandler::stop(void)
{
	_process.terminate();
}
