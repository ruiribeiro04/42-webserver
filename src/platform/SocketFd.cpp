#include "platform/SocketFd.hpp"
#include "util/Error.hpp"

# include <cerrno>

# include <fcntl.h>
# include <unistd.h>

namespace webserv
{
namespace platform
{

SocketFd::SocketFd() : _fd(-1) {}

SocketFd::SocketFd(int fd) : _fd(fd) {}

SocketFd::~SocketFd()
{
	close();
}

void SocketFd::swap(SocketFd &other)
{
	const int	temporary = _fd;

	_fd = other._fd;
	other._fd = temporary;
}

int SocketFd::get() const
{
	return _fd;
}

bool SocketFd::valid() const
{
	return _fd >= 0;
}

int SocketFd::release()
{
	const int	fd = _fd;

	_fd = -1;
	return fd;
}

void SocketFd::reset(int fd)
{
	if (_fd == fd)
		return;
	close();
	_fd = fd;
}

// close() may report spurious errors (EINTR in particular); retrying it is
// unsafe because the descriptor may already have been reused. Ignore the
// result, as POSIX recommends.
void SocketFd::close()
{
	if (_fd >= 0)
	{
		::close(_fd);
		_fd = -1;
	}
}

void SocketFd::setNonBlocking()
{
	if (!valid())
		throw util::Error("SocketFd::setNonBlocking: invalid descriptor");
	const int	flags = ::fcntl(_fd, F_GETFL, 0);

	if (flags < 0)
		throw util::SystemError("fcntl(F_GETFL)", errno);
	if (::fcntl(_fd, F_SETFL, flags | O_NONBLOCK) < 0)
		throw util::SystemError("fcntl(F_SETFL)", errno);
}

void SocketFd::setCloseOnExec()
{
	if (!valid())
		throw util::Error("SocketFd::setCloseOnExec: invalid descriptor");
	const int	flags = ::fcntl(_fd, F_GETFD, 0);

	if (flags < 0)
		throw util::SystemError("fcntl(F_GETFD)", errno);
	if (::fcntl(_fd, F_SETFD, flags | FD_CLOEXEC) < 0)
		throw util::SystemError("fcntl(F_SETFD)", errno);
}

} // namespace platform
} // namespace webserv
