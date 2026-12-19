#ifndef WEBSERV_TEST_PIPE_HPP
# define WEBSERV_TEST_PIPE_HPP

# include <stdexcept>

# include <unistd.h>

// RAII pipe for descriptor tests. Ownership of an end can be handed over with
// releaseReadEnd()/releaseWriteEnd() so a SocketFd can take it.
namespace testfw
{

class Pipe
{
public:
	Pipe()
	{
		if (::pipe(_fds) != 0)
			throw std::runtime_error("pipe() failed");
	}

	~Pipe()
	{
		closeEnd(_fds[0]);
		closeEnd(_fds[1]);
	}

	int	readEnd() const { return _fds[0]; }
	int	writeEnd() const { return _fds[1]; }

	int	releaseReadEnd()
	{
		const int	fd = _fds[0];

		_fds[0] = -1;
		return fd;
	}

	int	releaseWriteEnd()
	{
		const int	fd = _fds[1];

		_fds[1] = -1;
		return fd;
	}

	void	closeWriteEnd()
	{
		closeEnd(_fds[1]);
		_fds[1] = -1;
	}

private:
	Pipe(const Pipe &other);
	Pipe &operator=(const Pipe &other);

	static void	closeEnd(int &fd)
	{
		if (fd >= 0)
		{
			::close(fd);
			fd = -1;
		}
	}

	int	_fds[2];
};

} // namespace testfw

#endif
