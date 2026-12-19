#include "Uri.hpp"
#include "PercentCodec.hpp"
#include "Str.hpp"
#include "UriError.hpp"

static std::vector<std::string>	splitAndDecode(const std::string &rawPath)
{
	const std::vector<std::string>	rawSegments = Str::split(rawPath, '/');
	std::vector<std::string>		segments;

	for (std::size_t index = 0; index < rawSegments.size(); ++index)
	{
		const std::string	&raw = rawSegments[index];

		if (raw.empty())
		{
			continue;
		}
		const std::string	decoded = PercentCodec::decode(raw);

		if (decoded == ".")
		{
			continue;
		}
		if (decoded == "..")
		{
			throw UriError("parent directory segment is not allowed");
		}
		if (decoded.find('/') != std::string::npos)
		{
			throw UriError("encoded slash inside a path segment");
		}
		PercentCodec::ensureNoControlCharacters(decoded);
		segments.push_back(decoded);
	}
	return (segments);
}

static std::string	buildPath(const std::vector<std::string> &segments,
	bool trailingSlash)
{
	std::string	path;

	if (segments.empty())
	{
		return ("/");
	}
	for (std::size_t index = 0; index < segments.size(); ++index)
	{
		path += "/";
		path += segments[index];
	}
	if (trailingSlash)
	{
		path += "/";
	}
	return (path);
}

Uri::Uri(const std::string &target)
	: _path(), _query(), _hasQuery(false), _endsWithSlash(false), _segments()
{
	if (target.empty() || target[0] != '/')
	{
		throw UriError("request target must be an absolute path");
	}
	const std::size_t	question = target.find('?');
	const std::string	rawPath = question == std::string::npos
		? target : target.substr(0, question);

	_hasQuery = question != std::string::npos;
	if (_hasQuery)
	{
		_query = target.substr(question + 1);
	}
	_endsWithSlash = rawPath[rawPath.size() - 1] == '/';
	_segments = splitAndDecode(rawPath);
	_path = buildPath(_segments, _endsWithSlash);
}

Uri::Uri(const Uri &other)
	: _path(other._path), _query(other._query), _hasQuery(other._hasQuery),
	_endsWithSlash(other._endsWithSlash), _segments(other._segments)
{
}

Uri &Uri::operator=(const Uri &other)
{
	if (this != &other)
	{
		_path = other._path;
		_query = other._query;
		_hasQuery = other._hasQuery;
		_endsWithSlash = other._endsWithSlash;
		_segments = other._segments;
	}
	return (*this);
}

Uri::~Uri(void)
{
}

const std::string	&Uri::path(void) const
{
	return (_path);
}

const std::string	&Uri::query(void) const
{
	return (_query);
}

bool	Uri::hasQuery(void) const
{
	return (_hasQuery);
}

bool	Uri::endsWithSlash(void) const
{
	return (_endsWithSlash);
}

const std::vector<std::string>	&Uri::segments(void) const
{
	return (_segments);
}
