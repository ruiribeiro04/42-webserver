#include "http/Uri.hpp"
#include "http/PercentCodec.hpp"
#include "http/UriError.hpp"
#include "util/Str.hpp"

namespace webserv
{
namespace http
{

namespace
{

std::vector<std::string>	splitAndDecode(const std::string &rawPath)
{
	const std::vector<std::string>	rawSegments = util::str::split(rawPath, '/');
	std::vector<std::string>		segments;

	for (std::size_t index = 0; index < rawSegments.size(); ++index)
	{
		const std::string	&raw = rawSegments[index];

		if (raw.empty())
			continue;
		const std::string	decoded = PercentCodec::decode(raw);

		if (decoded == ".")
			continue;
		if (decoded == "..")
			throw UriError("parent directory segment is not allowed");
		if (decoded.find('/') != std::string::npos)
			throw UriError("encoded slash inside a path segment");
		PercentCodec::ensureNoControlCharacters(decoded);
		segments.push_back(decoded);
	}
	return segments;
}

std::string	buildPath(const std::vector<std::string> &segments, bool trailingSlash)
{
	std::string	path;

	if (segments.empty())
		return "/";
	for (std::size_t index = 0; index < segments.size(); ++index)
	{
		path += "/";
		path += segments[index];
	}
	if (trailingSlash)
		path += "/";
	return path;
}

} // namespace

Uri::Uri(const std::string &target)
	: _path(), _query(), _hasQuery(false), _endsWithSlash(false), _segments()
{
	if (target.empty() || target[0] != '/')
		throw UriError("request target must be an absolute path");
	const std::size_t	question = target.find('?');
	const std::string	rawPath = question == std::string::npos
		? target : target.substr(0, question);

	_hasQuery = question != std::string::npos;
	if (_hasQuery)
		_query = target.substr(question + 1);
	_endsWithSlash = rawPath[rawPath.size() - 1] == '/';
	_segments = splitAndDecode(rawPath);
	_path = buildPath(_segments, _endsWithSlash);
}

const std::string &Uri::path() const
{
	return _path;
}

const std::string &Uri::query() const
{
	return _query;
}

bool Uri::hasQuery() const
{
	return _hasQuery;
}

bool Uri::endsWithSlash() const
{
	return _endsWithSlash;
}

const std::vector<std::string> &Uri::segments() const
{
	return _segments;
}

} // namespace http
} // namespace webserv
