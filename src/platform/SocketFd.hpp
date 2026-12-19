#ifndef WEBSERV_PLATFORM_SOCKETFD_HPP
# define WEBSERV_PLATFORM_SOCKETFD_HPP

namespace webserv
{
namespace platform
{

// Owning, non-copyable descriptor wrapper. Everything above this layer deals
// with SocketFd, never with a raw int. The destructor closes the descriptor.
class SocketFd
{
public:
	SocketFd();
	explicit SocketFd(int fd);
	~SocketFd();

	void	swap(SocketFd &other);

	int		get() const;
	bool	valid() const;

	// Gives up ownership; the caller becomes responsible for closing it.
	int		release();

	void	reset(int fd = -1);
	void	close();

	// fcntl(F_SETFL, O_NONBLOCK) / fcntl(F_SETFD, FD_CLOEXEC), the only flags
	// the subject allows. Throws util::SystemError on failure.
	void	setNonBlocking();
	void	setCloseOnExec();

private:
	SocketFd(const SocketFd &other);
	SocketFd &operator=(const SocketFd &other);

	int	_fd;
};

} // namespace platform
} // namespace webserv

#endif
