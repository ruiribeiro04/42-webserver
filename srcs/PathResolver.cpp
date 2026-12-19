#include "PathResolver.hpp"

const std::size_t	PathResolver::MAX_PATH_LENGTH;
const std::size_t	PathResolver::MAX_SEGMENT_LENGTH;

static bool	hasControlCharacter(const std::string &value)
{
	for (std::size_t index = 0; index < value.size(); ++index)
	{
		const unsigned char	byte = static_cast<unsigned char>(value[index]);

		if (byte < 0x20U || byte == 0x7FU)
		{
			return (true);
		}
	}
	return (false);
}

static void	trimTrailingSlashes(std::string &path)
{
	while (path.size() > 1 && path[path.size() - 1] == '/')
	{
		path.erase(path.size() - 1);
	}
}

bool	PathResolver::isSafeSegment(const std::string &segment)
{
	if (segment.empty() || segment == "." || segment == "..")
	{
		return (false);
	}
	if (segment.size() > MAX_SEGMENT_LENGTH)
	{
		return (false);
	}
	if (segment.find('/') != std::string::npos)
	{
		return (false);
	}
	return (!hasControlCharacter(segment));
}

bool	PathResolver::join(const std::string &root,
	const std::vector<std::string> &segments, std::string &result)
{
	if (root.empty() || hasControlCharacter(root))
	{
		return (false);
	}

	std::string	path(root);

	trimTrailingSlashes(path);
	if (path.size() > MAX_PATH_LENGTH)
	{
		return (false);
	}
	for (std::size_t index = 0; index < segments.size(); ++index)
	{
		if (!isSafeSegment(segments[index]))
		{
			return (false);
		}
		if (path[path.size() - 1] != '/')
		{
			path += "/";
		}
		path += segments[index];
		if (path.size() > MAX_PATH_LENGTH)
		{
			return (false);
		}
	}
	result = path;
	return (true);
}
