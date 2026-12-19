#include "http/PathResolver.hpp"

namespace webserv
{
namespace http
{

const std::size_t PathResolver::kMaxPathLength;
const std::size_t PathResolver::kMaxSegmentLength;

namespace
{

bool	hasControlCharacter(const std::string &value)
{
	for (std::size_t index = 0; index < value.size(); ++index)
	{
		const unsigned char	byte = static_cast<unsigned char>(value[index]);

		if (byte < 0x20U || byte == 0x7FU)
			return true;
	}
	return false;
}

void	trimTrailingSlashes(std::string &path)
{
	while (path.size() > 1 && path[path.size() - 1] == '/')
		path.erase(path.size() - 1);
}

} // namespace

bool PathResolver::isSafeSegment(const std::string &segment)
{
	if (segment.empty() || segment == "." || segment == "..")
		return false;
	if (segment.size() > kMaxSegmentLength)
		return false;
	if (segment.find('/') != std::string::npos)
		return false;
	return !hasControlCharacter(segment);
}

bool PathResolver::join(const std::string &root,
	const std::vector<std::string> &segments, std::string &result)
{
	if (root.empty() || hasControlCharacter(root))
		return false;

	std::string	path(root);

	trimTrailingSlashes(path);
	if (path.size() > kMaxPathLength)
		return false;
	for (std::size_t index = 0; index < segments.size(); ++index)
	{
		if (!isSafeSegment(segments[index]))
			return false;
		if (path[path.size() - 1] != '/')
			path += "/";
		path += segments[index];
		if (path.size() > kMaxPathLength)
			return false;
	}
	result = path;
	return true;
}

} // namespace http
} // namespace webserv
