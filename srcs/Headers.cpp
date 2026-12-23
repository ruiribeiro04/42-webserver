#include "Headers.hpp"
#include "Error.hpp"
#include "Str.hpp"

Headers::Headers(void) : _fields()
{
}

Headers::Headers(const Headers &other) : _fields(other._fields)
{
}

Headers &Headers::operator=(const Headers &other)
{
	if (this != &other)
	{
		_fields = other._fields;
	}
	return (*this);
}

Headers::~Headers(void)
{
}

void	Headers::add(const std::string &name, const std::string &value)
{
	_fields.push_back(Field(name, value));
}

void	Headers::set(const std::string &name, const std::string &value)
{
	std::vector<Field>	kept;

	for (std::size_t index = 0; index < _fields.size(); ++index)
	{
		if (!Str::equalsIgnoreCase(_fields[index].first, name))
		{
			kept.push_back(_fields[index]);
		}
	}
	kept.push_back(Field(name, value));
	_fields.swap(kept);
}

std::size_t	Headers::size(void) const
{
	return (_fields.size());
}

bool	Headers::empty(void) const
{
	return (_fields.empty());
}

const std::string	&Headers::nameAt(std::size_t index) const
{
	return (fieldAt(index).first);
}

const std::string	&Headers::valueAt(std::size_t index) const
{
	return (fieldAt(index).second);
}

bool	Headers::has(const std::string &name) const
{
	return (count(name) != 0);
}

std::size_t	Headers::count(const std::string &name) const
{
	std::size_t	found = 0;

	for (std::size_t index = 0; index < _fields.size(); ++index)
	{
		if (Str::equalsIgnoreCase(_fields[index].first, name))
		{
			++found;
		}
	}
	return (found);
}

bool	Headers::get(const std::string &name, std::string &value) const
{
	for (std::size_t index = 0; index < _fields.size(); ++index)
	{
		if (Str::equalsIgnoreCase(_fields[index].first, name))
		{
			value = _fields[index].second;
			return (true);
		}
	}
	return (false);
}

const std::vector<Headers::Field>	&Headers::fields(void) const
{
	return (_fields);
}

const Headers::Field	&Headers::fieldAt(std::size_t index) const
{
	if (index >= _fields.size())
	{
		throw Error("Headers::fieldAt: index out of range");
	}
	return (_fields[index]);
}
