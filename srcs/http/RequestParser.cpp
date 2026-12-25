#include "http/RequestParser.hpp"

#include "http/HttpError.hpp"
#include "http/Url.hpp"
#include "utils/Text.hpp"

#include <algorithm>
#include <vector>

static const std::size_t MAX_HEAD_SIZE = 16 * 1024;

static std::vector<std::string> splitLines(const std::string &text)
{
	std::vector<std::string> lines;
	std::size_t start = 0;
	std::size_t end = text.find("\r\n");

	while (end != std::string::npos)
	{
		lines.push_back(text.substr(start, end - start));
		start = end + 2;
		end = text.find("\r\n", start);
	}
	return lines;
}

static void skipEmptyLines(std::string &input)
{
	while (startsWith(input, "\r\n"))
		input.erase(0, 2);
}

RequestParser::RequestParser() : _headComplete(false)
{
}

void RequestParser::reset()
{
	_request = Request();
	_bodyReader = BodyReader();
	_headComplete = false;
}

bool RequestParser::isHeadComplete() const
{
	return _headComplete;
}

const Request &RequestParser::request() const
{
	return _request;
}

bool RequestParser::parseHead(std::string &input)
{
	skipEmptyLines(input);

	const std::size_t end = input.find("\r\n\r\n");

	if (std::min(end, input.size()) > MAX_HEAD_SIZE)
		throw HttpError(input.find("\r\n") > MAX_HEAD_SIZE ? 414 : 431);
	if (end == std::string::npos)
		return false;

	const std::vector<std::string> lines = splitLines(input.substr(0, end + 2));

	input.erase(0, end + 4);
	parseRequestLine(lines[0]);
	for (std::size_t i = 1; i < lines.size(); ++i)
		parseHeaderLine(lines[i]);
	prepareBody();
	_headComplete = true;
	return true;
}

void RequestParser::parseRequestLine(const std::string &line)
{
	const std::size_t first = line.find(' ');
	const std::size_t last = line.rfind(' ');

	if (first == std::string::npos || first == last || hasControlCharacter(line))
		throw HttpError(400);
	_request.method = line.substr(0, first);
	_request.target = line.substr(first + 1, last - first - 1);
	_request.version = line.substr(last + 1);

	if (_request.method.empty() || _request.target.find(' ') != std::string::npos)
		throw HttpError(400);
	if (!startsWith(_request.version, "HTTP/"))
		throw HttpError(400);
	if (_request.version != "HTTP/1.1" && _request.version != "HTTP/1.0")
		throw HttpError(505);
	if (!isImplementedMethod(_request.method))
		throw HttpError(501);
	parseTarget();
}

void RequestParser::parseTarget()
{
	const std::string scheme = "http://";
	std::string &target = _request.target;

	if (startsWith(target, scheme))
	{
		const std::size_t pathStart = target.find('/', scheme.size());

		target = (pathStart == std::string::npos) ? "/" : target.substr(pathStart);
	}
	if (!startsWith(target, "/"))
		throw HttpError(400);

	const std::size_t question = target.find('?');

	if (question != std::string::npos)
		_request.query = target.substr(question + 1);
	_request.path = normalizePath(percentDecode(target.substr(0, question)));
	if (hasControlCharacter(_request.path))
		throw HttpError(400);
}

void RequestParser::parseHeaderLine(const std::string &line)
{
	const std::size_t colon = line.find(':');
	const std::string name = toLower(line.substr(0, colon));

	if (colon == std::string::npos || name.empty() || hasControlCharacter(line) ||
		name.find_first_of(" \t") != std::string::npos)
		throw HttpError(400);

	const std::string value = trim(line.substr(colon + 1));

	if (!_request.hasHeader(name))
	{
		_request.headers[name] = value;
		return;
	}
	if (name == "host" || name == "content-length" || name == "transfer-encoding")
		throw HttpError(400);
	_request.headers[name] += (name == "cookie" ? "; " : ", ") + value;
}

void RequestParser::prepareBody()
{
	const bool hasLength = _request.hasHeader("content-length");
	const bool hasEncoding = _request.hasHeader("transfer-encoding");
	unsigned long length = 0;

	if (_request.version == "HTTP/1.1" && !_request.hasHeader("host"))
		throw HttpError(400);
	if (_request.header("host").find_first_of(" \t/") != std::string::npos)
		throw HttpError(400);
	if (hasLength && hasEncoding)
		throw HttpError(400);
	if (hasEncoding && toLower(_request.header("transfer-encoding")) != "chunked")
		throw HttpError(501);
	if (hasLength && !parseNumber(_request.header("content-length"), 10, length))
		throw HttpError(400);

	if (hasEncoding)
		_bodyReader.expectChunks();
	else
		_bodyReader.expectLength(length);
}

void RequestParser::applyBodyLimit(std::size_t maxBodySize)
{
	_bodyReader.setMaxSize(maxBodySize);
}

bool RequestParser::parseBody(std::string &input)
{
	return _bodyReader.read(input, _request.body);
}
