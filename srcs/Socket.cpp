#include "Socket.hpp"
#include "Error.hpp"

# include <cerrno>

# include <fcntl.h>
# include <unistd.h>

Socket::Socket(void) : _fd(-1)
{
}

Socket::Socket(int fd) : _fd(fd)
{
}

Socket::~Socket(void)
{
	close();
}

void	Socket::swap(Socket &other)
{
	const int	temporary = _fd;

	_fd = other._fd;
	other._fd = temporary;
}

int	Socket::get(void) const
{
	return (_fd);
}

bool	Socket::valid(void) const
{
	return (_fd >= 0);
}

int	Socket::release(void)
{
	const int	fd = _fd;

	_fd = -1;
	return (fd);
}

void	Socket::reset(int fd)
{
	if (_fd == fd)
	{
		return;
	}
	close();
	_fd = fd;
}

// close() may report spurious errors (EINTR in particular); retrying it is
// unsafe because the descriptor may already have been reused. Ignore the
// result, as POSIX recommends.
void	Socket::close(void)
{
	if (_fd >= 0)
	{
		::close(_fd);
		_fd = -1;
	}
}

void	Socket::setNonBlocking(void)
{
	if (!valid())
	{
		throw Error("Socket::setNonBlocking: invalid descriptor");
	}
	const int	flags = ::fcntl(_fd, F_GETFL, 0);

	if (flags < 0)
	{
		throw SystemError("fcntl(F_GETFL)", errno);
	}
	if (::fcntl(_fd, F_SETFL, flags | O_NONBLOCK) < 0)
	{
		throw SystemError("fcntl(F_SETFL)", errno);
	}
}

void	Socket::setCloseOnExec(void)
{
	if (!valid())
	{
		throw Error("Socket::setCloseOnExec: invalid descriptor");
	}
	const int	flags = ::fcntl(_fd, F_GETFD, 0);

	if (flags < 0)
	{
		throw SystemError("fcntl(F_GETFD)", errno);
	}
	if (::fcntl(_fd, F_SETFD, flags | FD_CLOEXEC) < 0)
	{
		throw SystemError("fcntl(F_SETFD)", errno);
	}
}
