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
		// Never inspect errno after a read: report a generic I/O failure.
		throw SystemError("read", EIO);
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
			// Same rule as read(): no errno inspection after the write.
			throw SystemError("write", EIO);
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

// Walk the components that follow `root` and reject a symlink (or a non
// directory) before the last one. This closes the escape through a symlinked
// intermediate directory that O_NOFOLLOW on the final component cannot see.
bool	File::isContained(const std::string &root, const std::string &path)
{
	if (root.empty() || path.empty())
	{
		return (false);
	}

	std::string	base(root);

	while (base.size() > 1 && base[base.size() - 1] == '/')
	{
		base.erase(base.size() - 1);
	}
	if (path == base)
	{
		return (true);
	}
	if (path.size() <= base.size()
		|| path.compare(0, base.size(), base) != 0)
	{
		return (false);
	}
	if (base != "/" && path[base.size()] != '/')
	{
		return (false);
	}

	std::size_t	start = base == "/" ? 0 : base.size();

	while (start < path.size())
	{
		while (start < path.size() && path[start] == '/')
		{
			++start;
		}
		if (start >= path.size())
		{
			break;
		}
		const std::size_t	slash = path.find('/', start);
		const std::size_t	end = slash == std::string::npos ? path.size() : slash;
		std::size_t			next = end;

		while (next < path.size() && path[next] == '/')
		{
			++next;
		}
		if (next >= path.size())
		{
			// Final component: openRead/create/erase checks it with
			// O_NOFOLLOW or lstat.
			break;
		}
		const std::string	component = path.substr(start, end - start);

		if (component == "." || component == "..")
		{
			return (false);
		}

		struct stat	info;
		const std::string	prefix(path, 0, end);

		if (::lstat(prefix.c_str(), &info) != 0)
		{
			// A missing path is not an escape; let the caller report
			// MISSING. Any other failure is refused.
			return (errno == ENOENT || errno == ENOTDIR);
		}
		if (S_ISLNK(info.st_mode) || !S_ISDIR(info.st_mode))
		{
			return (false);
		}
		start = next;
	}
	return (true);
}
