#define _POSIX_C_SOURCE 200809L

#include "File.hpp"
#include "Error.hpp"

# include <cerrno>
# include <cstdio>
# include <ctime>

# include <fcntl.h>
# include <sys/stat.h>
# include <unistd.h>

File::File(void) : _fd(-1), _size(0), _modified(0)
{
}

File::~File(void)
{
	close();
}

File::OpenResult	File::openRead(const std::string &path)
{
	struct stat	info;
	int			fd;

	close();
	if (::lstat(path.c_str(), &info) != 0)
	{
		if (errno == ENOENT || errno == ENOTDIR)
		{
			return (MISSING);
		}
		if (errno == EACCES)
		{
			return (DENIED);
		}
		return (FAILED);
	}
	if (S_ISDIR(info.st_mode))
	{
		return (DIRECTORY);
	}
	if (!S_ISREG(info.st_mode))
	{
		// Symlinks, devices, sockets and FIFOs are never served.
		return (DENIED);
	}
	// O_NONBLOCK keeps a regular file from ever blocking the loop; O_NOFOLLOW
	// closes the lstat/open race for the final component.
	fd = ::open(path.c_str(), O_RDONLY | O_NONBLOCK | O_NOFOLLOW | O_CLOEXEC);
	if (fd < 0)
	{
		if (errno == ENOENT || errno == ENOTDIR)
		{
			return (MISSING);
		}
		if (errno == EACCES || errno == ELOOP)
		{
			return (DENIED);
		}
		return (FAILED);
	}
	if (::fstat(fd, &info) != 0 || !S_ISREG(info.st_mode)
		|| info.st_size < 0)
	{
		::close(fd);
		return (DENIED);
	}
	_fd = fd;
	_size = static_cast<std::size_t>(info.st_size);
	_modified = info.st_mtime;
	return (OPENED);
}

void	File::close(void)
{
	if (_fd >= 0)
	{
		::close(_fd);
		_fd = -1;
	}
	_size = 0;
	_modified = 0;
}

bool	File::isOpen(void) const
{
	return (_fd >= 0);
}

int	File::fd(void) const
{
	return (_fd);
}

std::size_t	File::size(void) const
{
	return (_size);
}

time_t	File::modified(void) const
{
	return (_modified);
}

std::size_t	File::read(char *buffer, std::size_t capacity)
{
	if (_fd < 0 || capacity == 0)
	{
		return (0);
	}
	const ssize_t	count = ::read(_fd, buffer, capacity);

	if (count < 0)
	{
		throw SystemError("read", errno);
	}
	return (static_cast<std::size_t>(count));
}

void	File::swap(File &other)
{
	const int			fd = _fd;
	const std::size_t	size = _size;
	const time_t		modified = _modified;

	_fd = other._fd;
	_size = other._size;
	_modified = other._modified;
	other._fd = fd;
	other._size = size;
	other._modified = modified;
}

File::OpenResult	File::create(const std::string &path)
{
	int	fd;

	close();
	fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NONBLOCK
			| O_NOFOLLOW | O_CLOEXEC, 0644);
	if (fd < 0)
	{
		if (errno == EEXIST)
		{
			return (EXISTS);
		}
		if (errno == ENOENT || errno == ENOTDIR)
		{
			return (MISSING);
		}
		if (errno == EACCES || errno == EPERM || errno == ELOOP
			|| errno == EISDIR)
		{
			return (DENIED);
		}
		return (FAILED);
	}
	_fd = fd;
	_size = 0;
	_modified = std::time(NULL);
	return (OPENED);
}

void	File::write(const char *data, std::size_t length)
{
	std::size_t	written = 0;

	if (_fd < 0)
	{
		throw SystemError("write", EBADF);
	}
	while (written < length)
	{
		const ssize_t	count = ::write(_fd, data + written,
				length - written);

		if (count <= 0)
		{
			throw SystemError("write", errno);
		}
		written += static_cast<std::size_t>(count);
	}
	_size += length;
}

void	File::write(const std::string &data)
{
	write(data.data(), data.size());
}

bool	File::erase(const std::string &path)
{
	struct stat	info;

	if (::lstat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode))
	{
		return (false);
	}
	return (std::remove(path.c_str()) == 0);
}
