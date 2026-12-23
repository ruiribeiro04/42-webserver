#include "ServerConfig.hpp"
#include "HttpMethod.hpp"
#include "Str.hpp"

static std::vector<std::string>	defaultIndexes(void)
{
	std::vector<std::string>	indexes;

	indexes.push_back("index.html");
	return (indexes);
}

ServerConfig::ServerConfig(void)
	: _listens(), _serverNames(), _root("www"), _indexes(defaultIndexes()),
	_autoindex(false), _methods(HttpMethod::DEFAULT_METHODS), _uploadStore(),
	_clientMaxBodySize(1024UL * 1024UL), _errorPages(), _cgiExtensions(),
	_cgiInterpreters(), _defaultCgiInterpreter(), _locations(),
	_defaultLocation(buildDefaultLocation())
{
}

ServerConfig::ServerConfig(const std::vector<Listen> &listens,
	const std::vector<std::string> &serverNames, const std::string &root,
	const std::vector<std::string> &indexes, bool autoindex, int methods,
	const std::string &uploadStore, unsigned long clientMaxBodySize,
	const std::vector<ErrorPage> &errorPages,
	const std::vector<std::string> &cgiExtensions,
	const std::map<std::string, std::string> &cgiInterpreters,
	const std::string &defaultCgiInterpreter,
	const std::vector<Location> &locations)
	: _listens(listens), _serverNames(serverNames), _root(root),
	_indexes(indexes), _autoindex(autoindex), _methods(methods),
	_uploadStore(uploadStore), _clientMaxBodySize(clientMaxBodySize),
	_errorPages(errorPages), _cgiExtensions(cgiExtensions),
	_cgiInterpreters(cgiInterpreters),
	_defaultCgiInterpreter(defaultCgiInterpreter), _locations(locations),
	_defaultLocation(buildDefaultLocation())
{
}

ServerConfig::ServerConfig(const ServerConfig &other)
	: _listens(other._listens), _serverNames(other._serverNames),
	_root(other._root), _indexes(other._indexes),
	_autoindex(other._autoindex), _methods(other._methods),
	_uploadStore(other._uploadStore),
	_clientMaxBodySize(other._clientMaxBodySize),
	_errorPages(other._errorPages),
	_cgiExtensions(other._cgiExtensions),
	_cgiInterpreters(other._cgiInterpreters),
	_defaultCgiInterpreter(other._defaultCgiInterpreter),
	_locations(other._locations), _defaultLocation(other._defaultLocation)
{
}

ServerConfig &ServerConfig::operator=(const ServerConfig &other)
{
	if (this != &other)
	{
		_listens = other._listens;
		_serverNames = other._serverNames;
		_root = other._root;
		_indexes = other._indexes;
		_autoindex = other._autoindex;
		_methods = other._methods;
		_uploadStore = other._uploadStore;
		_clientMaxBodySize = other._clientMaxBodySize;
		_errorPages = other._errorPages;
		_cgiExtensions = other._cgiExtensions;
		_cgiInterpreters = other._cgiInterpreters;
		_defaultCgiInterpreter = other._defaultCgiInterpreter;
		_locations = other._locations;
		_defaultLocation = other._defaultLocation;
	}
	return (*this);
}

ServerConfig::~ServerConfig(void)
{
}

const std::vector<Listen>	&ServerConfig::listens(void) const
{
	return (_listens);
}

const std::vector<std::string>	&ServerConfig::serverNames(void) const
{
	return (_serverNames);
}

bool	ServerConfig::hasServerName(const std::string &name) const
{
	for (std::size_t index = 0; index < _serverNames.size(); ++index)
	{
		if (Str::equalsIgnoreCase(_serverNames[index], name))
		{
			return (true);
		}
	}
	return (false);
}

const std::string	&ServerConfig::root(void) const
{
	return (_root);
}

const std::vector<std::string>	&ServerConfig::indexes(void) const
{
	return (_indexes);
}

bool	ServerConfig::autoindex(void) const
{
	return (_autoindex);
}

int	ServerConfig::methods(void) const
{
	return (_methods);
}

bool	ServerConfig::allowsMethod(int method) const
{
	return (HttpMethod::allows(_methods, method));
}

const std::string	&ServerConfig::uploadStore(void) const
{
	return (_uploadStore);
}

bool	ServerConfig::hasUploadStore(void) const
{
	return (!_uploadStore.empty());
}

unsigned long	ServerConfig::clientMaxBodySize(void) const
{
	return (_clientMaxBodySize);
}

const std::vector<ErrorPage>	&ServerConfig::errorPages(void) const
{
	return (_errorPages);
}

bool	ServerConfig::errorPage(int code, std::string &path) const
{
	for (std::size_t index = 0; index < _errorPages.size(); ++index)
	{
		if (_errorPages[index].code() == code)
		{
			path = _errorPages[index].path();
			return (true);
		}
	}
	return (false);
}

const std::vector<std::string>	&ServerConfig::cgiExtensions(void) const
{
	return (_cgiExtensions);
}

bool	ServerConfig::cgiInterpreterForExtension(const std::string &extension,
	std::string &interpreter) const
{
	return (_defaultLocation.cgiInterpreterForExtension(extension,
			interpreter));
}

bool	ServerConfig::cgiInterpreterForPath(const std::string &path,
	std::string &interpreter) const
{
	return (_defaultLocation.cgiInterpreterForPath(path, interpreter));
}

const std::vector<Location>	&ServerConfig::locations(void) const
{
	return (_locations);
}

const Location	&ServerConfig::matchLocation(const std::string &path) const
{
	std::size_t	match = _locations.size();

	for (std::size_t index = 0; index < _locations.size(); ++index)
	{
		const std::string	&prefix = _locations[index].prefix();

		if (!Str::startsWith(path, prefix))
		{
			continue;
		}
		if (match == _locations.size()
			|| prefix.size() > _locations[match].prefix().size())
		{
			match = index;
		}
	}
	if (match == _locations.size())
	{
		return (_defaultLocation);
	}
	return (_locations[match]);
}

Location	ServerConfig::buildDefaultLocation(void) const
{
	return (Location("", _root, _indexes, _autoindex, _methods, _uploadStore,
			_clientMaxBodySize, _errorPages, 0, "", _cgiExtensions,
			_cgiInterpreters, _defaultCgiInterpreter));
}
