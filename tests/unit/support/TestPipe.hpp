#ifndef WEBSERV_TEST_PIPE_HPP
# define WEBSERV_TEST_PIPE_HPP

# include <cstddef>
# include <stdexcept>
# include <utility>
# include <vector>

# include <unistd.h>

// RAII pipe for descriptor tests. Ownership of an end can be handed over with
// releaseReadEnd()/releaseWriteEnd() so a Socket can take it.
class TestPipe
{
public:
	TestPipe(void)
	{
		if (::pipe(_fds) != 0)
		{
			throw std::runtime_error("pipe() failed");
		}
	}

	~TestPipe(void)
	{
		closeEnd(_fds[0]);
		closeEnd(_fds[1]);
	}

	int	readEnd(void) const
	{
		return (_fds[0]);
	}

	int	writeEnd(void) const
	{
		return (_fds[1]);
	}

	int	releaseReadEnd(void)
	{
		const int	fd = _fds[0];

		_fds[0] = -1;
		return (fd);
	}

	int	releaseWriteEnd(void)
	{
		const int	fd = _fds[1];

		_fds[1] = -1;
		return (fd);
	}

	void	closeWriteEnd(void)
	{
		closeEnd(_fds[1]);
		_fds[1] = -1;
	}

private:
	TestPipe(const TestPipe &other);
	TestPipe &operator=(const TestPipe &other);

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
class TestPipeGroup
{
public:
	explicit TestPipeGroup(std::size_t count) : _fds()
	{
		try
		{
			for (std::size_t index = 0; index < count; ++index)
			{
				int	fds[2];

				if (::pipe(fds) != 0)
				{
					throw std::runtime_error("pipe() failed");
				}
				_fds.push_back(std::make_pair(fds[0], fds[1]));
			}
		}
		catch (...)
		{
			closeAll();
			throw;
		}
	}

	~TestPipeGroup(void)
	{
		closeAll();
	}

	std::size_t	size(void) const
	{
		return (_fds.size());
	}

	int	readEnd(std::size_t index) const
	{
		return (_fds[index].first);
	}

	int	writeEnd(std::size_t index) const
	{
		return (_fds[index].second);
	}

private:
	TestPipeGroup(const TestPipeGroup &other);
	TestPipeGroup &operator=(const TestPipeGroup &other);

	void	closeAll(void)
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

#endif
