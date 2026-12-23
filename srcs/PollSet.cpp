#include "PollSet.hpp"
#include "Error.hpp"

# include <cerrno>
# include <utility>

PollSet::PollSet(void)
	: _descriptors(), _generations(), _positions(), _ready(),
	_nextGeneration(1)
{
}

PollSet::~PollSet(void)
{
}

void	PollSet::add(int fd, int events)
{
	if (fd < 0)
	{
		throw Error("PollSet::add: negative descriptor");
	}
	if (_positions.find(fd) != _positions.end())
	{
		throw Error("PollSet::add: descriptor already registered");
	}

	struct pollfd	entry;

	entry.fd = fd;
	entry.events = static_cast<short>(events);
	entry.revents = 0;
	_positions.insert(std::make_pair(fd, _descriptors.size()));
	try
	{
		_generations.push_back(_nextGeneration);
	}
	catch (...)
	{
		_positions.erase(fd);
		throw;
	}
	try
	{
		_descriptors.push_back(entry);
	}
	catch (...)
	{
		_generations.pop_back();
		_positions.erase(fd);
		throw;
	}
	++_nextGeneration;
}

bool	PollSet::remove(int fd)
{
	const std::map<int, std::size_t>::iterator	found = _positions.find(fd);

	if (found == _positions.end())
	{
		return (false);
	}
	const std::size_t	position = found->second;
	const std::size_t	last = _descriptors.size() - 1;

	if (position != last)
	{
		_descriptors[position] = _descriptors[last];
		_generations[position] = _generations[last];
		_positions[_descriptors[position].fd] = position;
	}
	_descriptors.pop_back();
	_generations.pop_back();
	_positions.erase(found);
	return (true);
}

void	PollSet::setEvents(int fd, int events)
{
	_descriptors[positionOf(fd)].events = static_cast<short>(events);
}

bool	PollSet::contains(int fd) const
{
	return (_positions.find(fd) != _positions.end());
}

std::size_t	PollSet::size(void) const
{
	return (_descriptors.size());
}

std::size_t	PollSet::wait(int timeoutMilliseconds)
{
	_ready.clear();
	for (;;)
	{
		int	ready = 0;

		if (_descriptors.empty())
		{
			ready = ::poll(NULL, 0, timeoutMilliseconds);
		}
		else
		{
			ready = ::poll(&_descriptors[0],
				static_cast<nfds_t>(_descriptors.size()), timeoutMilliseconds);
		}
		if (ready < 0)
		{
			if (errno == EINTR)
			{
				continue;
			}
			throw SystemError("poll", errno);
		}
		for (std::size_t index = 0; index < _descriptors.size(); ++index)
		{
			if (_descriptors[index].revents == 0)
			{
				continue;
			}
			Ready	entry;

			entry.fd = _descriptors[index].fd;
			entry.events = _descriptors[index].revents;
			entry.generation = _generations[index];
			_ready.push_back(entry);
		}
		return (_ready.size());
	}
}

std::size_t	PollSet::readyCount(void) const
{
	return (_ready.size());
}

bool	PollSet::isCurrent(std::size_t index) const
{
	if (index >= _ready.size())
	{
		throw Error("PollSet: ready index out of range");
	}
	const std::map<int, std::size_t>::const_iterator	found =
		_positions.find(_ready[index].fd);

	if (found == _positions.end())
	{
		return (false);
	}
	return (_generations[found->second] == _ready[index].generation);
}

int	PollSet::readyFd(std::size_t index) const
{
	return (readyAt(index).fd);
}

short	PollSet::readyEvents(std::size_t index) const
{
	return (readyAt(index).events);
}

bool	PollSet::isReadable(std::size_t index) const
{
	return ((readyAt(index).events & POLLIN) != 0);
}

bool	PollSet::isWritable(std::size_t index) const
{
	return ((readyAt(index).events & POLLOUT) != 0);
}

bool	PollSet::isHangup(std::size_t index) const
{
	return ((readyAt(index).events & POLLHUP) != 0);
}

bool	PollSet::hasError(std::size_t index) const
{
	return ((readyAt(index).events & POLLERR) != 0);
}

bool	PollSet::isInvalid(std::size_t index) const
{
	return ((readyAt(index).events & POLLNVAL) != 0);
}

void	PollSet::clear(void)
{
	_descriptors.clear();
	_generations.clear();
	_positions.clear();
	_ready.clear();
}

std::size_t	PollSet::positionOf(int fd) const
{
	const std::map<int, std::size_t>::const_iterator	found = _positions.find(fd);

	if (found == _positions.end())
	{
		throw Error("PollSet: descriptor is not registered");
	}
	return (found->second);
}

const PollSet::Ready	&PollSet::readyAt(std::size_t index) const
{
	if (index >= _ready.size())
	{
		throw Error("PollSet: ready index out of range");
	}
	return (_ready[index]);
}
