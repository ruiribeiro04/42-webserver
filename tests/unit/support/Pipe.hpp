#ifndef WEBSERV_TEST_PIPE_HPP
# define WEBSERV_TEST_PIPE_HPP

# include <cstddef>
# include <stdexcept>
# include <utility>
# include <vector>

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

// Owns `count` pipes, for tests that need many descriptors at once.
class PipeGroup
{
public:
	explicit PipeGroup(std::size_t count) : _fds()
	{
		try
		{
			for (std::size_t index = 0; index < count; ++index)
			{
				int	fds[2];

				if (::pipe(fds) != 0)
					throw std::runtime_error("pipe() failed");
				_fds.push_back(std::make_pair(fds[0], fds[1]));
			}
		}
		catch (...)
		{
			closeAll();
			throw;
		}
	}

	~PipeGroup()
	{
		closeAll();
	}

	std::size_t	size() const { return _fds.size(); }

	int	readEnd(std::size_t index) const { return _fds[index].first; }
	int	writeEnd(std::size_t index) const { return _fds[index].second; }

private:
	PipeGroup(const PipeGroup &other);
	PipeGroup &operator=(const PipeGroup &other);

	void	closeAll()
	{
		for (std::size_t index = 0; index < _fds.size(); ++index)
		{
			::close(_fds[index].first);
			::close(_fds[index].second);
		}
		_fds.clear();
	}

	std::vector<std::pair<int, int> >	_fds;
};

} // namespace testfw

#endif
