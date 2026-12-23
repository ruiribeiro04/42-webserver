#include "Location.hpp"
#include "HttpMethod.hpp"
#include "Str.hpp"

# include <algorithm>

const char *const		Location::DEFAULT_ROOT = "www";
const char *const		Location::DEFAULT_INDEX = "index.html";
const unsigned long		Location::DEFAULT_MAX_BODY = 1024UL * 1024UL;

std::vector<std::string>	Location::defaultIndexes(void)
{
	std::vector<std::string>	indexes;

	indexes.push_back(DEFAULT_INDEX);
	return (indexes);
}

Location::Location(void)
	: _prefix(), _root(DEFAULT_ROOT), _indexes(), _autoindex(false),
	_methods(HttpMethod::DEFAULT_METHODS), _uploadStore(),
	_clientMaxBodySize(DEFAULT_MAX_BODY), _errorPages(), _redirectCode(0),
	_redirectTarget(), _cgiExtensions(), _cgiInterpreters(),
	_defaultCgiInterpreter()
{
	_indexes.push_back(DEFAULT_INDEX);
}

Location::Location(const std::string &prefix, const std::string &root,
	const std::vector<std::string> &indexes, bool autoindex, int methods,
	const std::string &uploadStore, unsigned long clientMaxBodySize,
	const std::vector<ErrorPage> &errorPages, int redirectCode,
	const std::string &redirectTarget,
	const std::vector<std::string> &cgiExtensions,
	const std::map<std::string, std::string> &cgiInterpreters,
	const std::string &defaultCgiInterpreter)
	: _prefix(prefix), _root(root), _indexes(indexes), _autoindex(autoindex),
	_methods(methods), _uploadStore(uploadStore),
	_clientMaxBodySize(clientMaxBodySize), _errorPages(errorPages),
	_redirectCode(redirectCode), _redirectTarget(redirectTarget),
	_cgiExtensions(cgiExtensions), _cgiInterpreters(cgiInterpreters),
	_defaultCgiInterpreter(defaultCgiInterpreter)
{
}

Location::Location(const Location &other)
	: _prefix(other._prefix), _root(other._root), _indexes(other._indexes),
	_autoindex(other._autoindex), _methods(other._methods),
	_uploadStore(other._uploadStore),
	_clientMaxBodySize(other._clientMaxBodySize),
	_errorPages(other._errorPages), _redirectCode(other._redirectCode),
	_redirectTarget(other._redirectTarget),
	_cgiExtensions(other._cgiExtensions),
	_cgiInterpreters(other._cgiInterpreters),
	_defaultCgiInterpreter(other._defaultCgiInterpreter)
{
}

Location &Location::operator=(const Location &other)
{
	if (this != &other)
	{
		_prefix = other._prefix;
		_root = other._root;
		_indexes = other._indexes;
		_autoindex = other._autoindex;
		_methods = other._methods;
		_uploadStore = other._uploadStore;
		_clientMaxBodySize = other._clientMaxBodySize;
		_errorPages = other._errorPages;
		_redirectCode = other._redirectCode;
		_redirectTarget = other._redirectTarget;
		_cgiExtensions = other._cgiExtensions;
		_cgiInterpreters = other._cgiInterpreters;
		_defaultCgiInterpreter = other._defaultCgiInterpreter;
	}
	return (*this);
}

Location::~Location(void)
{
}

const std::string	&Location::prefix(void) const
{
	return (_prefix);
}

const std::string	&Location::root(void) const
{
	return (_root);
}

const std::vector<std::string>	&Location::indexes(void) const
{
	return (_indexes);
}

bool	Location::autoindex(void) const
{
	return (_autoindex);
}

int	Location::methods(void) const
{
	return (_methods);
}

bool	Location::allowsMethod(int method) const
{
	return (matches(_methods, method));
}

const std::string	&Location::uploadStore(void) const
{
	return (_uploadStore);
}

bool	Location::hasUploadStore(void) const
{
	return (!_uploadStore.empty());
}

unsigned long	Location::clientMaxBodySize(void) const
{
	return (_clientMaxBodySize);
}

const std::vector<ErrorPage>	&Location::errorPages(void) const
{
	return (_errorPages);
}

bool	Location::errorPage(int code, std::string &path) const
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

bool	Location::hasRedirect(void) const
{
	return (_redirectCode != 0);
}

int	Location::redirectCode(void) const
{
	return (_redirectCode);
}

const std::string	&Location::redirectTarget(void) const
{
	return (_redirectTarget);
}

const std::vector<std::string>	&Location::cgiExtensions(void) const
{
	return (_cgiExtensions);
}

bool	Location::cgiInterpreterForExtension(const std::string &extension,
	std::string &interpreter) const
{
	const std::string	normalised = Str::toLowerAscii(extension);
	const std::map<std::string, std::string>::const_iterator	found =
		_cgiInterpreters.find(normalised);

	if (found != _cgiInterpreters.end())
	{
		interpreter = found->second;
		return (true);
	}
	if (!_defaultCgiInterpreter.empty())
	{
		interpreter = _defaultCgiInterpreter;
		return (true);
	}
	return (false);
}

bool	Location::cgiInterpreterForPath(const std::string &path,
	std::string &interpreter) const
{
	std::string	extension;

	if (!extensionOfPath(path, extension))
	{
		return (false);
	}
	if (std::find(_cgiExtensions.begin(), _cgiExtensions.end(), extension)
		== _cgiExtensions.end())
	{
		return (false);
	}
	return (cgiInterpreterForExtension(extension, interpreter));
}

bool	Location::matches(int methods, int method) const
{
	return (HttpMethod::allows(methods, method));
}

bool	Location::extensionOfPath(const std::string &path,
	std::string &extension) const
{
	const std::size_t	dot = path.find_last_of('.');
	const std::size_t	slash = path.find_last_of('/');

	if (dot == std::string::npos || dot + 1 >= path.size())
	{
		return (false);
	}
	if (slash != std::string::npos && dot < slash)
	{
		return (false);
	}
	extension = Str::toLowerAscii(path.substr(dot));
	return (true);
}
