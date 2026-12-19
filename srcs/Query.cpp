#include "Query.hpp"
#include "PercentCodec.hpp"
#include "Str.hpp"

Query::Query(const std::string &raw) : _params()
{
	const std::vector<std::string>	fields = Str::split(raw, '&');

	for (std::size_t index = 0; index < fields.size(); ++index)
	{
		const std::string	&field = fields[index];

		if (field.empty())
		{
			continue;
		}
		const std::size_t	equals = field.find('=');
		const std::string	rawName = equals == std::string::npos
			? field : field.substr(0, equals);
		const std::string	rawValue = equals == std::string::npos
			? std::string() : field.substr(equals + 1);
		const std::string	name = PercentCodec::decodeQueryComponent(rawName);
		const std::string	value = PercentCodec::decodeQueryComponent(rawValue);

		PercentCodec::ensureNoControlCharacters(name);
		PercentCodec::ensureNoControlCharacters(value);
		_params.push_back(Param(name, value));
	}
}

Query::Query(const Query &other) : _params(other._params)
{
}

Query &Query::operator=(const Query &other)
{
	if (this != &other)
	{
		_params = other._params;
	}
	return (*this);
}

Query::~Query(void)
{
}

bool	Query::has(const std::string &name) const
{
	for (Params::const_iterator it = _params.begin(); it != _params.end(); ++it)
	{
		if (it->first == name)
		{
			return (true);
		}
	}
	return (false);
}

bool	Query::get(const std::string &name, std::string &value) const
{
	for (Params::const_iterator it = _params.begin(); it != _params.end(); ++it)
	{
		if (it->first == name)
		{
			value = it->second;
			return (true);
		}
	}
	return (false);
}

const Query::Params	&Query::params(void) const
{
	return (_params);
}
