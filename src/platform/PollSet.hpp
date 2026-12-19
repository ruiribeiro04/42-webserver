#ifndef WEBSERV_PLATFORM_POLLSET_HPP
# define WEBSERV_PLATFORM_POLLSET_HPP

# include <cstddef>
# include <map>
# include <vector>

# include <poll.h>

namespace webserv
{
namespace platform
{

// The single place in the project that calls poll().
//
// Registration is keyed by descriptor: add(), remove() and setEvents() are
// O(log n), and remove() is O(1) amortised (swap with the last entry). After
// wait(), the ready entries are kept as a snapshot of (fd, revents) pairs, so
// the caller may remove or add descriptors while processing them without
// invalidating the snapshot.
class PollSet
{
public:
	enum Event
	{
		Readable = POLLIN,
		Writable = POLLOUT
	};

	struct Ready
	{
		int		fd;
		short	events;
	};

	PollSet();
	~PollSet();

	// events is a bitwise OR of Event values. A negative descriptor and a
	// duplicate registration both throw util::Error.
	void		add(int fd, int events);

	// True when the descriptor was registered, false otherwise.
	bool		remove(int fd);

	// Throws util::Error when fd is not registered.
	void		setEvents(int fd, int events);

	bool		contains(int fd) const;
	std::size_t	size() const;

	// Blocks until an event or the timeout expires (negative = infinite),
	// discards the previous snapshot and returns the number of ready entries.
	// EINTR is retried transparently; any other poll() failure throws
	// util::SystemError. With an empty set this is a single poll(NULL, 0, ...),
	// so an idle loop never spins.
	std::size_t	wait(int timeoutMilliseconds);

	std::size_t	readyCount() const;

	// All accessors throw util::Error for an out-of-range snapshot index.
	int			readyFd(std::size_t index) const;
	short		readyEvents(std::size_t index) const;
	bool		isReadable(std::size_t index) const;
	bool		isWritable(std::size_t index) const;
	bool		isHangup(std::size_t index) const;
	bool		hasError(std::size_t index) const;
	bool		isInvalid(std::size_t index) const;

	void		clear();

private:
	PollSet(const PollSet &other);
	PollSet &operator=(const PollSet &other);

	std::size_t	positionOf(int fd) const;
	const Ready	&readyAt(std::size_t index) const;

	std::vector<struct pollfd>	_descriptors;
	std::map<int, std::size_t>	_positions;
	std::vector<Ready>			_ready;
};

} // namespace platform
} // namespace webserv

#endif
