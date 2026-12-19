#include "Buffer.hpp"
#include "Error.hpp"

const std::size_t	Buffer::DEFAULT_COMPACT_THRESHOLD;

Buffer::Buffer(void)
	: _storage(), _consumed(0), _compactThreshold(DEFAULT_COMPACT_THRESHOLD)
{
}

Buffer::Buffer(std::size_t compactThreshold)
	: _storage(), _consumed(0), _compactThreshold(compactThreshold)
{
}

Buffer::Buffer(const Buffer &other)
	: _storage(other._storage), _consumed(other._consumed),
	_compactThreshold(other._compactThreshold)
{
}

Buffer &Buffer::operator=(const Buffer &other)
{
	if (this != &other)
	{
		_storage = other._storage;
		_consumed = other._consumed;
		_compactThreshold = other._compactThreshold;
	}
	return (*this);
}

Buffer::~Buffer(void)
{
}

void	Buffer::append(const char *data, std::size_t length)
{
	if (length == 0)
	{
		return;
	}
	if (data == NULL)
	{
		throw Error("Buffer::append: null data pointer");
	}
	_storage.append(data, length);
}

void	Buffer::append(const std::string &data)
{
	_storage.append(data);
}

void	Buffer::append(char byte)
{
	_storage.push_back(byte);
}

bool	Buffer::consume(std::size_t length)
{
	if (length > size())
	{
		return (false);
	}
	_consumed += length;
	if (_consumed == _storage.size())
	{
		_storage.clear();
		_consumed = 0;
	}
	else
	{
		compact();
	}
	return (true);
}

void	Buffer::clear(void)
{
	_storage.clear();
	_consumed = 0;
}

std::size_t	Buffer::size(void) const
{
	return (_storage.size() - _consumed);
}

bool	Buffer::empty(void) const
{
	return (_consumed == _storage.size());
}

const char	*Buffer::data(void) const
{
	if (empty())
	{
		return (NULL);
	}
	return (_storage.data() + _consumed);
}

std::string	Buffer::toString(void) const
{
	return (_storage.substr(_consumed));
}

bool	Buffer::find(const std::string &needle, std::size_t from,
	std::size_t &position) const
{
	if (needle.empty() || from > size())
	{
		return (false);
	}
	const std::size_t	found = _storage.find(needle, _consumed + from);

	if (found == std::string::npos)
	{
		return (false);
	}
	position = found - _consumed;
	return (true);
}

void	Buffer::compact(void)
{
	if (_consumed < _compactThreshold)
	{
		return;
	}
	// Equivalent to `_consumed * 2 >= _storage.size()` without overflow.
	if (_consumed < _storage.size() - _consumed)
	{
		return;
	}
	_storage.erase(0, _consumed);
	_consumed = 0;
}
