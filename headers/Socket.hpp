#ifndef WEBSERV_SOCKET_HPP
# define WEBSERV_SOCKET_HPP

// Owning, non-copyable descriptor wrapper. Everything above this layer deals
// with Socket, never with a raw int. The destructor closes the descriptor.
class Socket
{
public:
	Socket(void);
	explicit Socket(int fd);
	~Socket(void);

	void	swap(Socket &other);

	int		get(void) const;
	bool	valid(void) const;

	// Gives up ownership; the caller becomes responsible for closing it.
	int		release(void);

	void	reset(int fd = -1);
	void	close(void);

	// fcntl(F_SETFL, O_NONBLOCK) / fcntl(F_SETFD, FD_CLOEXEC), the only flags
	// the subject allows. Throws SystemError on failure.
	void	setNonBlocking(void);
	void	setCloseOnExec(void);

private:
	Socket(const Socket &other);
	Socket &operator=(const Socket &other);

	int	_fd;
};

#endif
