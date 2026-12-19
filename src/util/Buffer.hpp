#ifndef WEBSERV_UTIL_BUFFER_HPP
# define WEBSERV_UTIL_BUFFER_HPP

# include <cstddef>
# include <string>

namespace webserv
{
namespace util
{

// Byte buffer with a consumed prefix. Appends are always O(1) amortised;
// consume() is O(1) except for the periodic compaction, which is amortised
// O(1) per byte as well. This is what keeps a 10 MB upload from degrading into
// O(n^2) behaviour when the parser consumes chunk by chunk.
class Buffer
{
public:
	static const std::size_t	kDefaultCompactThreshold = 4096;

	Buffer();
	explicit Buffer(std::size_t compactThreshold);
	Buffer(const Buffer &other);
	Buffer &operator=(const Buffer &other);
	~Buffer();

	// Throws util::Error when data is NULL and length is not zero.
	void	append(const char *data, std::size_t length);
	void	append(const std::string &data);
	void	append(char byte);

	// Removes up to length bytes from the front. Returns false (and changes
	// nothing) when length is greater than size().
	bool	consume(std::size_t length);
	void	clear();

	std::size_t	size() const;
	bool		empty() const;

	// Pointer to the first unconsumed byte; NULL when the buffer is empty.
	const char	*data() const;

	std::string	toString() const;

	// Searches the unconsumed region starting at `from` (relative to the first
	// unconsumed byte). An empty needle never matches.
	bool	find(const std::string &needle, std::size_t from,
			std::size_t &position) const;

private:
	std::string	_storage;
	std::size_t	_consumed;
	std::size_t	_compactThreshold;

	void	compact();
};

} // namespace util
} // namespace webserv

#endif
