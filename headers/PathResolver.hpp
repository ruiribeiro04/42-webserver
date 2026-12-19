#ifndef WEBSERV_PATHRESOLVER_HPP
# define WEBSERV_PATHRESOLVER_HPP

# include <cstddef>
# include <string>
# include <vector>

// Maps decoded URI segments onto a filesystem path.
//
// Defence in depth: even though Uri already rejects unsafe segments, join()
// validates every segment again before touching the filesystem. Any segment
// ".", "..", empty, containing '/', a control character or longer than
// MAX_SEGMENT_LENGTH makes the whole join fail; the caller answers 404/403.
class PathResolver
{
public:
	static const std::size_t	MAX_PATH_LENGTH = 4096;
	static const std::size_t	MAX_SEGMENT_LENGTH = 255;

	// Joins root (config value, relative or absolute) with the decoded
	// segments. `result` is only assigned on success.
	static bool	join(const std::string &root,
			const std::vector<std::string> &segments, std::string &result);

	static bool	isSafeSegment(const std::string &segment);

private:
	PathResolver(void);
	PathResolver(const PathResolver &other);
	PathResolver &operator=(const PathResolver &other);
};

#endif
